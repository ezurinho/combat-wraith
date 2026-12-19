'use strict';

// Full-page renders of the replay page for docs/renders: 1920x1080 and
// 1366x768. Built from the same portable replay test binary the browser test
// uses, headless Chromium, no window on screen. Fails when the page scrolls
// sideways or a card leaves the viewport.
//
//   node tools/render_pages.js
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { execFileSync } = require('node:child_process');
const { chromium } = require(process.env.PLAYWRIGHT_PATH || 'playwright');

const ROOT = path.resolve(__dirname, '..');
const OUT = path.join(ROOT, 'docs', 'renders');
const SIZES = [
  { width: 1920, height: 1080, file: 'replay-1920x1080.png' },
  { width: 1366, height: 768, file: 'replay-1366x768.png' },
  { width: 1280, height: 800, file: 'replay-1280x800.png' },
  { width: 1024, height: 768, file: 'replay-1024x768.png' },
  { width: 1440, height: 900, file: 'replay-1440x900.png' },
  { width: 390, height: 844, file: 'replay-390x844.png' },
];

function replayBinary() {
  if (process.argv[2]) return process.argv[2];
  if (process.env.REPLAY_TEST_EXE) return process.env.REPLAY_TEST_EXE;
  const candidates = [
    path.join(ROOT, 'build', 'Release', 'combat-wraith-replay-test.exe'),
    path.join(ROOT, 'build', 'Release', 'combat-wraith-replay-test'),
    path.join(ROOT, 'build', 'replay-test'),
  ];
  const found = candidates.find((file) => fs.existsSync(file));
  if (found) return found;
  throw new Error('replay test binary not found: build it first or pass its path');
}

async function main() {
  const exe = replayBinary();
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'combat-render-'));
  const file = path.join(dir, 'replay.html');
  fs.mkdirSync(OUT, { recursive: true });
  execFileSync(exe, ['--write-events-html', file], { windowsHide: true });

  const browser = await chromium.launch({
    headless: true,
    windowsHide: true,
    ...(process.env.CHROMIUM_PATH ? { executablePath: process.env.CHROMIUM_PATH } : {}),
  });
  try {
    for (const size of SIZES) {
      const page = await browser.newPage({ viewport: { width: size.width, height: size.height } });
      const errors = [];
      page.on('pageerror', (error) => errors.push(error.message));
      await page.goto(`file://${file}`);
      await page.waitForSelector('#frame');
      const layout = await page.evaluate(() => {
        const doc = document.documentElement;
        const over = [];
        for (const el of document.querySelectorAll('main, section, .card, header, .wrap')) {
          const r = el.getBoundingClientRect();
          if (r.right > window.innerWidth + 1) over.push(`${el.tagName}.${el.className}:${Math.round(r.right)}`);
        }
        return {
          scrollWidth: doc.scrollWidth,
          innerWidth: window.innerWidth,
          height: doc.scrollHeight,
          over,
          title: document.title,
        };
      });
      assert.equal(errors.length, 0, `${size.file}: page errors: ${errors.join('; ')}`);
      assert.ok(layout.scrollWidth <= size.width, `${size.file}: sideways scroll ${layout.scrollWidth} > ${size.width}`);
      assert.deepEqual(layout.over, [], `${size.file}: elements leave the viewport: ${layout.over.join(', ')}`);
      await page.screenshot({ path: path.join(OUT, size.file), fullPage: true });
      console.log(`render: ${size.file} · ${size.width}x${size.height} · page ${layout.height} px tall · no sideways scroll`);
      await page.close();
    }
  } finally {
    await browser.close();
    fs.rmSync(dir, { recursive: true, force: true });
  }
}

main().catch((error) => {
  console.error(`render_pages: ${error.message}`);
  process.exit(1);
});
