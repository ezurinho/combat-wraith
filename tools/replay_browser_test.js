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

function replayVersion(root) {
  return fs.readFileSync(path.join(root, '.github', 'version'), 'utf8').trim();
}

function buildReplayTest(root) {
  const version = replayVersion(root);
  const built = path.join(root, 'build', process.platform === 'win32' ? 'replay-test.exe' : 'replay-test');
  if (process.platform === 'win32') {
    // cl.exe is only on PATH inside the vcvars shell; the batch script sets it
    // up and passes the real version, so the page cannot say "dev".
    execFileSync(process.env.ComSpec || 'cmd.exe',
      ['/d', '/s', '/c', '.\\build-replay-test.bat'],
      { cwd: root, stdio: 'inherit', windowsHide: true });
  } else {
    // The replay builder is plain C++ with vendored JSON.
    const compiler = process.env.CXX || 'g++';
    fs.mkdirSync(path.dirname(built), { recursive: true });
    execFileSync(compiler, [
      '-std=c++17', '-O2', `-DWRAITH_VERSION="${version}"`,
      '-I', path.join(root, 'third_party', 'json'),
      path.join(root, 'src', 'replay.cpp'),
      path.join(root, 'src', 'replay_test.cpp'),
      '-o', built,
    ], { stdio: 'inherit' });
  }
  return built;
}

function resolveReplayTest() {
  if (process.argv[2]) return process.argv[2];
  if (process.env.REPLAY_TEST_EXE) return process.env.REPLAY_TEST_EXE;
  const root = path.resolve(__dirname, '..');
  const built = path.join(root, 'build', process.platform === 'win32' ? 'replay-test.exe' : 'replay-test');
  const sources = [
    path.join(root, 'src', 'replay.cpp'),
    path.join(root, 'src', 'replay_test.cpp'),
    path.join(root, '.github', 'version'),
  ];
  const newest = Math.max(...sources.map((file) => fs.statSync(file).mtimeMs));
  if (fs.existsSync(built) && fs.statSync(built).mtimeMs >= newest) return built;
  // A binary built before a source or version change reports a stale version in
  // the page. Rebuild it now instead of failing later inside the browser.
  return buildReplayTest(root);
}

function versionInPage(file) {
  const match = /id="doctor-version">([^<]*)</.exec(fs.readFileSync(file, 'utf8'));
  return match ? match[1] : '';
}

function installedBrowserPaths() {
  const paths = [];
  for (const base of [process.env.ProgramFiles, process.env['ProgramFiles(x86)']].filter(Boolean)) {
    paths.push(path.join(base, 'Google', 'Chrome', 'Application', 'chrome.exe'));
    paths.push(path.join(base, 'Microsoft', 'Edge', 'Application', 'msedge.exe'));
  }
  if (process.env.LOCALAPPDATA) {
    paths.push(path.join(process.env.LOCALAPPDATA, 'Google', 'Chrome', 'Application', 'chrome.exe'));
    paths.push(path.join(process.env.LOCALAPPDATA, 'Microsoft', 'Edge', 'Application', 'msedge.exe'));
  }
  return paths.filter((file) => fs.existsSync(file));
}

async function launchBrowser() {
  const attempts = [];
  if (process.env.CHROMIUM_PATH) {
    attempts.push({ label: `CHROMIUM_PATH ${process.env.CHROMIUM_PATH}`,
      options: { executablePath: process.env.CHROMIUM_PATH } });
  }
  attempts.push({ label: 'playwright chromium', options: {} });
  attempts.push({ label: 'installed chrome', options: { channel: 'chrome' } });
  attempts.push({ label: 'installed edge', options: { channel: 'msedge' } });
  for (const file of installedBrowserPaths()) {
    attempts.push({ label: file, options: { executablePath: file } });
  }
  const failures = [];
  for (const attempt of attempts) {
    try {
      // Headless is explicit: this test never puts a window on the screen.
      const browser = await chromium.launch({ headless: true, ...attempt.options });
      console.log(`[replay] browser: ${attempt.label}`);
      return browser;
    } catch (error) {
      failures.push(`${attempt.label}: ${String(error && error.message || error).split('\n')[0]}`);
    }
  }
  throw new Error('no headless browser could start. Run `npx playwright install chromium` '
    + 'or set CHROMIUM_PATH to an installed Chrome or Edge.\n'
    + failures.map((line) => `- ${line}`).join('\n'));
}

async function main() {
  const exe = resolveReplayTest();
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'combat-replay-'));
  const file = path.join(dir, 'replay.html');
  try {
    try {
      execFileSync(exe, ['--write-events-html', file], { windowsHide: true });
    } catch (error) {
      throw new Error(`cannot run the replay test binary (${exe}): `
        + String(error && error.message || error).split('\n')[0]);
    }
    const root = path.resolve(__dirname, '..');
    const expectedVersion = replayVersion(root);
    console.log(`[replay] version: ${expectedVersion}`);
    if (versionInPage(file) !== expectedVersion) {
      // A stale binary is a build problem, not a page failure. Rebuild once and
      // say which version is wrong if it still does not carry the real one.
      const fresh = buildReplayTest(root);
      execFileSync(fresh, ['--write-events-html', file], { windowsHide: true });
      if (versionInPage(file) !== expectedVersion) {
        throw new Error(`the replay test reports ${versionInPage(file) || 'no version'}, `
          + `expected ${expectedVersion}; rebuild it with build-replay-test.bat`);
      }
    }
    const browser = await launchBrowser();
    const page = await browser.newPage();
    const errors = [];
    page.on('pageerror', (error) => errors.push(error.message));
    await page.addInitScript(() => {
      window.fetch = async () => ({
        ok: true,
        json: async () => ({ tag_name: 'v99.0.0' }),
      });
    });
    try {
      await page.goto(`file://${file}`);
      assert.equal(await page.locator('#frame').textContent(), 'Frame 1 / 4');
      assert.equal(await page.locator('#doctor').isHidden(), true);
      await page.click('#doctor-open');
      assert.equal(await page.locator('#doctor').isVisible(), true);
      assert.equal(await page.locator('#doctor-version').textContent(), fs.readFileSync(path.join(__dirname, '..', '.github', 'version'), 'utf8').trim());
      await page.waitForFunction(() => document.querySelector('#doctor-latest').textContent.includes('newer release'));
      assert.match(await page.locator('#doctor-latest').textContent(), /v99\.0\.0 · newer release/);
      assert.match(await page.locator('#doctor-account').textContent(), /trace loaded, no account needed/);
      assert.match(await page.locator('#doctor-data').textContent(), /4 frames from/);
      assert.equal(await page.locator('#doctor-error').textContent(), 'none');
      await page.click('#doctor-close');
      assert.equal(await page.locator('#doctor').isHidden(), true);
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
      if (process.env.REPLAY_SHOT) await page.screenshot({ path: process.env.REPLAY_SHOT, fullPage: true });
      assert.equal(await page.locator('#dps').getAttribute('data-peak'), '90');
      assert.equal(await page.locator('#dps .dps-bars i').count(), 4);
      assert.match(await page.locator('#dps .dps-head b').textContent(), /peak 90 hp\/s/);
      assert.equal(await page.locator('#dps .dps-bars i').last().evaluate((node) => node.getBoundingClientRect().height > 2), true);
      assert.equal(await page.locator('#team-health').getAttribute('data-points'), '4');
      assert.equal(await page.locator('#team-health').getAttribute('data-blue-final'), '45');
      assert.equal(await page.locator('#first-down').getAttribute('data-blue'), '3');
      assert.equal(await page.locator('#first-down').getAttribute('data-red'), '-1');
      assert.match(await page.locator('#first-down').textContent(), /blue 3 s · red none/);
      assert.equal(await page.locator('#first-hit').getAttribute('data-blue'), '1');
      assert.equal(await page.locator('#first-hit').getAttribute('data-red'), '-1');
      assert.match(await page.locator('#first-hit').textContent(), /blue 1 s · red none/);
      assert.equal(await page.locator('#team-low').getAttribute('data-blue'), '45');
      assert.equal(await page.locator('#team-low').getAttribute('data-blue-t'), '3');
      assert.match(await page.locator('#team-low').textContent(), /blue 45% at 3 s · red 100% at 0 s/);
      assert.equal(await page.locator('#man-advantage').getAttribute('data-blue'), '3');
      assert.equal(await page.locator('#man-advantage').getAttribute('data-red'), '0');
      assert.match(await page.locator('#man-advantage').textContent(), /blue3 s/);
      assert.match(await page.locator('#man-advantage').textContent(), /red0 s/);
      assert.equal(await page.locator('#team-spread').getAttribute('data-points'), '0');
      assert.match(await page.locator('#team-spread').textContent(), /Both teams need two living players/);
      assert.equal(await page.locator('#team-health').getAttribute('data-red-final'), '100');
      assert.equal(await page.locator('#team-health svg polyline').count(), 2);
      assert.match(await page.locator('#team-health .health-head b').textContent(), /blue 45% · red 100%/);
      assert.equal(await page.locator('#team-health svg').evaluate((node) => node.getBoundingClientRect().height > 40), true);
      assert.equal(await page.locator('#damage-share').getAttribute('data-total'), '110');
      assert.equal(await page.locator('#damage-share .share-head b').textContent(), 'total 110 hp');
      assert.equal(await page.locator('#damage-share .share-row').count(), 2);
      assert.match(await page.locator('#damage-share .share-row').nth(0).textContent(), /blue0 hp · 0%/);
      assert.match(await page.locator('#damage-share .share-row').nth(1).textContent(), /red110 hp · 100%/);
      assert.equal(await page.locator('#damage-share .share-row').nth(1).locator('i')
        .evaluate((node) => node.getBoundingClientRect().width > 2), true);
      assert.equal(await page.locator('#damage-share .share-empty').count(), 0);
      assert.equal(await page.locator('#damage-trade').getAttribute('data-blue-dealt'), '0');
      assert.equal(await page.locator('#damage-trade').getAttribute('data-blue-taken'), '110');
      assert.equal(await page.locator('#damage-trade').getAttribute('data-red-dealt'), '110');
      assert.equal(await page.locator('#damage-trade').getAttribute('data-red-taken'), '0');
      assert.equal(await page.locator('#damage-trade .trade-row').count(), 2);
      assert.match(await page.locator('#damage-trade .trade-row').nth(0).textContent(), /blue\s*dealt 0 · taken 110/);
      assert.match(await page.locator('#damage-trade .trade-row').nth(1).textContent(), /red\s*dealt 110 · taken 0/);
      assert.equal(await page.locator('#damage-trade .trade-track').count(), 4);
      assert.equal(await page.locator('#damage-trade .trade-track i.taken').first().evaluate((node) => node.getBoundingClientRect().width > 2), true);
      await page.setViewportSize({ width: 390, height: 844 });
      assert.equal(await page.locator('#timeline button').count(), 2);
      assert.equal(await page.locator('#dps .dps-bars i').count(), 4);
      assert.equal(await page.locator('#damage-share .share-row').count(), 2);
      assert.equal(await page.locator('#damage-trade .trade-row').count(), 2);
      assert.equal(await page.locator('#team-low').getAttribute('data-blue'), '45');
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
  // One line for the reason, so a failed CI job says what broke without a
  // stack of Node internals first. REPLAY_DEBUG=1 keeps the full stack.
  console.error(`[replay] failed: ${String(error && error.message || error).split('\n')[0]}`);
  if (process.env.REPLAY_DEBUG) console.error(error.stack || error.message);
  process.exit(1);
});
