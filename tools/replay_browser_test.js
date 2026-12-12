'use strict';

// The replay is generated HTML. This loads the real file in Chromium and
// presses its buttons, so a broken handler fails here and not in the silence
// of a string match.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { execFileSync } = require('node:child_process');
const { chromium } = require('playwright');

async function main() {
  const exe = process.argv[2];
  if (!exe) throw new Error('usage: node tools/replay_browser_test.js <replay-test.exe>');
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'combat-replay-'));
  const file = path.join(dir, 'replay.html');
  try {
    execFileSync(exe, ['--write-events-html', file]);
    const browser = await chromium.launch(process.env.CHROMIUM_PATH
      ? { executablePath: process.env.CHROMIUM_PATH } : {});
    const page = await browser.newPage();
    const errors = [];
    page.on('pageerror', (error) => errors.push(error.message));
    try {
      await page.goto(`file://${file}`);
      assert.equal(await page.locator('#frame').textContent(), 'Frame 1 / 4');
      assert.equal(await page.locator('#timeline button').count(), 2);
      await page.click('#next');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 2 / 4');
      assert.equal(await page.locator('#clock').textContent(), '1.0 s');
      await page.click('#prev');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 1 / 4');
      await page.click('#timeline button[data-event="down"]');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 4 / 4');
      assert.equal(await page.locator('#clock').textContent(), '3.0 s');
      await page.click('#marks button[data-frame="1"]');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 2 / 4');
      await page.setViewportSize({ width: 390, height: 844 });
      assert.equal(await page.locator('#timeline button').count(), 2);
      assert.equal(await page.evaluate(() => document.documentElement.scrollWidth > window.innerWidth), false,
        'the replay fits a 390 px screen');
      assert.deepEqual(errors, [], `page errors: ${errors.join('; ')}`);
    } finally {
      await browser.close();
    }
  } finally {
    fs.rmSync(dir, { recursive: true, force: true });
  }
}

main().catch((error) => {
  console.error(error.stack || error.message);
  process.exit(1);
});
