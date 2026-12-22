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

function resolveReplayTest() {
  if (process.argv[2]) return process.argv[2];
  if (process.env.REPLAY_TEST_EXE) return process.env.REPLAY_TEST_EXE;
  const root = path.resolve(__dirname, '..');
  const built = path.join(root, 'build', 'replay-test');
  const compiler = process.env.CXX || 'g++';
  const version = fs.readFileSync(path.join(root, '.github', 'version'), 'utf8').trim();
  // The replay builder is plain C++ with vendored JSON. Linux and macOS can
  // build the same test binary the Windows job gets from CMake.
  try {
    fs.mkdirSync(path.dirname(built), { recursive: true });
    execFileSync(compiler, [
      '-std=c++17', '-O2', `-DWRAITH_VERSION="${version}"`,
      '-I', path.join(root, 'third_party', 'json'),
      path.join(root, 'src', 'replay.cpp'),
      path.join(root, 'src', 'replay_page.cpp'),
      path.join(root, 'src', 'replay_css.cpp'),
      path.join(root, 'src', 'replay_script.cpp'),
      path.join(root, 'src', 'replay_util.cpp'),
      path.join(root, 'src', 'replay_test.cpp'),
      '-o', built,
    ], { stdio: 'inherit' });
    return built;
  } catch (error) {
    throw new Error(
      `cannot build the portable replay test; pass its path as the first argument: ${error.message}`,
      { cause: error },
    );
  }
}

async function main() {
  const exe = resolveReplayTest();
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'combat-replay-'));
  const file = path.join(dir, 'replay.html');
  try {
    execFileSync(exe, ['--write-events-html', file], { windowsHide: true });
    const spreadFile = path.join(dir, 'spread.html');
    execFileSync(exe, ['--write-spread-html', spreadFile], { windowsHide: true });
    const comebackFile = path.join(dir, 'comebacks.html');
    execFileSync(exe, ['--write-comeback-html', comebackFile], { windowsHide: true });
    const moveFile = path.join(dir, 'movement.html');
    execFileSync(exe, ['--write-move-html', moveFile], { windowsHide: true });
    // Headless is explicit: this test never puts a window on the screen.
    const browser = await chromium.launch({
      headless: true,
      windowsHide: true,
      ...(process.env.CHROMIUM_PATH ? { executablePath: process.env.CHROMIUM_PATH } : {}),
    });
    const page = await browser.newPage();
    await page.setViewportSize({ width: 1440, height: 900 });
    const errors = [];
    page.on('pageerror', (error) => errors.push(error.message));
    const goto = async (url) => {
      await page.goto(url);
      if (await page.locator('#mode-simple').getAttribute('aria-pressed') === 'true') {
        await page.click('#mode-advanced');
      }
    };
    await page.addInitScript(() => {
      window.fetch = async () => ({
        ok: true,
        json: async () => ({ tag_name: 'v99.0.0' }),
      });
    });
    try {
      await page.goto(`file://${file}`);

      assert.equal(await page.locator('#mode-simple').getAttribute('aria-pressed'), 'true',
        'simple mode is the default');
      assert.equal(await page.locator('#doctor-open').isHidden(), true,
        'simple mode hides the setup check');
      assert.equal(await page.locator('#drill-plan').isHidden(), true,
        'simple mode hides the drill plan');
      assert.equal(await page.locator('#dps').isVisible(), true,
        'simple mode keeps the damage per second card');
      await page.click('#mode-advanced');
      assert.equal(await page.locator('#mode-advanced').getAttribute('aria-pressed'), 'true',
        'the advanced button turns advanced mode on');
      assert.equal(await page.locator('#doctor-open').isVisible(), true,
        'advanced mode shows the setup check');
      assert.equal(await page.locator('#drill-plan').isVisible(), true,
        'advanced mode shows the drill plan');
      await page.reload();
      assert.equal(await page.locator('#mode-advanced').getAttribute('aria-pressed'), 'true',
        'the view mode is saved across a reload');
      assert.equal(await page.locator('#doctor-open').isVisible(), true,
        'the saved advanced mode stays after a reload');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 1 / 4');
      assert.equal(await page.locator('#play').evaluate((node) => getComputedStyle(node).minHeight), '40px',
        'primary replay buttons are 40 px tall');
      assert.ok(await page.locator('.facts span').first().evaluate((node) => parseFloat(getComputedStyle(node).fontSize)) >= 12,
        'small labels stay at 12 px or more');
      const shell = await page.evaluate(() => {
        const links = [...document.querySelectorAll('.toc a')];
        return {
          count: links.length,
          missing: links.filter((a) => !document.querySelector(a.getAttribute('href'))).map((a) => a.getAttribute('href')),
          groups: document.querySelectorAll('.bar-group').length,
          sticky: getComputedStyle(document.querySelector('.transport')).position,
          skip: document.querySelector('.skip') ? document.querySelector('.skip').getAttribute('href') : null,
        };
      });
      assert.equal(shell.count, 8, 'the section nav lists eight sections');
      assert.deepEqual(shell.missing, [], 'every section nav link has a target');
      assert.equal(shell.groups, 5, 'the button bar has five groups');
      assert.equal(shell.sticky, 'sticky', 'the transport bar sticks to the top');
      assert.equal(shell.skip, '#stage', 'the skip link points at the stage');
      await page.click('.toc a[href="#dps"]');
      await page.waitForFunction(() => location.hash === '#dps');
      const dpsTop = await page.locator('#dps').evaluate((node) => node.getBoundingClientRect().top);
      assert.ok(dpsTop >= 0 && dpsTop < 160, `the damage anchor lands below the sticky bar (top ${dpsTop})`);
      await page.evaluate(() => window.scrollTo(0, 1800));
      await page.waitForTimeout(100);
      const stickyTop = await page.locator('.transport').evaluate((node) => Math.round(node.getBoundingClientRect().top));
      assert.equal(stickyTop, 0, 'the transport bar stays at the top while scrolling');
      await page.evaluate(() => window.scrollTo(0, 0));
      await goto(`file://${file}?t=2`);
      assert.notEqual(await page.locator('#clock').textContent(), '0.0 s',
        'the ?t= link starts the replay at that second');
      assert.notEqual(await page.locator('#frame').textContent(), 'Frame 1 / 4');
      await goto(`file://${file}`);
      assert.equal(await page.locator('#doctor').isHidden(), true);
      await page.click('#doctor-open');
      assert.equal(await page.locator('#doctor').isVisible(), true);
      assert.equal(await page.locator('#doctor-open').getAttribute('aria-expanded'), 'true');
      assert.equal(await page.locator('#doctor-version').textContent(), fs.readFileSync(path.join(__dirname, '..', '.github', 'version'), 'utf8').trim());
      await page.waitForFunction(() => document.querySelector('#doctor-latest').textContent.includes('newer release'));
      assert.match(await page.locator('#doctor-latest').textContent(), /v99\.0\.0 · newer release/);
      assert.match(await page.locator('#doctor-account').textContent(), /trace loaded, no account needed/);
      assert.match(await page.locator('#doctor-data').textContent(), /4 frames from/);
      assert.match(await page.locator('#doctor-alive').textContent(), /ready: 2 changes/);
      assert.match(await page.locator('#doctor-control').textContent(), /ready: 4 seconds/);
      assert.match(await page.locator('#doctor-swing').textContent(), /ready: red \+110 hp from 0 s to 3 s/);
      const leadShares = await page.locator('#lead-time').evaluate((node) => ({
        blue: Number(node.dataset.blue), red: Number(node.dataset.red),
        even: Number(node.dataset.even), total: Number(node.dataset.total),
      }));
      assert.equal(leadShares.blue + leadShares.red + leadShares.even, 100,
        'the lead-time shares add to 100');
      assert.equal(leadShares.total > 0, true, 'the lead-time card has a clock');
      assert.equal(await page.locator('#lead-time .leadtime-bar span').count(), 3);
      assert.equal(await page.locator('#lead-time .leadtime-bar span.lt-blue')
        .evaluate((node) => node.getBoundingClientRect().width >= 0), true);
      assert.match(await page.locator('#doctor-lead-time').textContent(), /ready: blue \d+% · red \d+% · even \d+%/);
      assert.match(await page.locator('#lead-time').getAttribute('aria-label'), /Time in lead: blue \d+ percent/);
      assert.equal(await page.locator('#doctor-error').textContent(), 'none');
      await page.click('#doctor-close');
      assert.equal(await page.locator('#doctor').isHidden(), true);
      assert.equal(await page.locator('#doctor-open').getAttribute('aria-expanded'), 'false');
      await page.evaluate(() => {
        window.fetch = async () => ({ ok: false, status: 404 });
      });
      await page.click('#doctor-open');
      await page.waitForFunction(() => document.querySelector('#doctor-latest').textContent === 'check failed');
      assert.match(await page.locator('#doctor-cause').textContent(), /GitHub returned 404/);
      assert.equal(await page.locator('#doctor-retry').isVisible(), true);
      await page.evaluate(() => {
        window.fetch = async () => ({ ok: true, json: async () => ({ tag_name: 'v99.0.0' }) });
      });
      await page.click('#doctor-retry');
      await page.waitForFunction(() => document.querySelector('#doctor-latest').textContent.includes('newer release'));
      assert.equal(await page.locator('#doctor-retry').isVisible(), false);
      await page.click('#doctor-close');
      await page.locator('#stage').focus();
      await page.keyboard.press('ArrowRight');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 2 / 4');
      await page.keyboard.press('End');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 4 / 4');
      await page.keyboard.press('Home');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 1 / 4');
      await page.keyboard.press('Space');
      assert.equal(await page.locator('#play').getAttribute('aria-pressed'), 'true');
      await page.keyboard.press('Space');
      assert.equal(await page.locator('#play').getAttribute('aria-pressed'), 'false');
      await page.keyboard.press('Home');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 1 / 4');
      assert.equal(await page.locator('#cells').getAttribute('aria-pressed'), 'false');
      assert.equal(await page.locator('#cells-count').textContent(), 'map cells off');
      await page.click('#cells');
      assert.equal(await page.locator('#cells').getAttribute('aria-pressed'), 'true');
      assert.match(await page.locator('#cells-count').textContent(), /^blue \d+ · red \d+ cells$/);
      if (process.env.REPLAY_CELLS_SHOT) await page.screenshot({ path: process.env.REPLAY_CELLS_SHOT, fullPage: true });
      await page.locator('#stage').focus();
      await page.keyboard.press('m');
      assert.equal(await page.locator('#cells').getAttribute('aria-pressed'), 'false');
      assert.equal(await page.locator('#cells-count').textContent(), 'map cells off');
      assert.equal(await page.locator('#scrub').getAttribute('aria-label'), 'Replay frame');
      assert.match(await page.locator('#scrub').getAttribute('aria-valuetext'), /Frame 1 of 4, 0\.0 seconds/);
      assert.equal(await page.locator('#timeline button').count(), 2);
      const timelineBox = await page.locator('#timeline').boundingBox();
      const downBox = await page.locator('#timeline button[data-event="down"]').boundingBox();
      assert.ok(downBox.x >= timelineBox.x - 0.5, 'the last mark starts inside the timeline');
      assert.ok(downBox.x + downBox.width <= timelineBox.x + timelineBox.width + 0.5,
        'the last mark ends inside the timeline');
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
      assert.equal(await page.locator('#swing').getAttribute('data-hp'), '110');
      assert.equal(await page.locator('#swing').getAttribute('data-side'), 'red');
      assert.equal(await page.locator('#swing').getAttribute('data-start'), '0');
      assert.equal(await page.locator('#swing').getAttribute('data-end'), '3');
      assert.match(await page.locator('#swing .swing-head b').textContent(), /red \+110 hp/);
      await page.click('#swing-jump');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 4 / 4');
      // Closest fight: the smallest recorded distance between a living blue and red player.
      assert.equal(await page.locator('#closest').getAttribute('data-distance'), '4');
      assert.equal(await page.locator('#closest').getAttribute('data-time'), '0');
      assert.equal(await page.locator('#closest').getAttribute('data-frame'), '0');
      assert.equal(await page.locator('#closest').getAttribute('data-blue-slot'), '2');
      assert.equal(await page.locator('#closest').getAttribute('data-red-slot'), '1');
      assert.match(await page.locator('#closest .closest-head b').textContent(), /4 units · 0 s/);
      assert.match(await page.locator('#closest .closest-note').textContent(), /blue 2 and red 1 came within 4 units at 0 s\./);
      assert.match(await page.locator('#doctor-closest').textContent(), /ready: 4 units at 0 s/);
      // Biggest drop: the largest health loss of one recorded player between frames.
      assert.equal(await page.locator('#biggest-drop').getAttribute('data-hp'), '90');
      assert.equal(await page.locator('#biggest-drop').getAttribute('data-side'), 'blue');
      assert.equal(await page.locator('#biggest-drop').getAttribute('data-slot'), '2');
      assert.equal(await page.locator('#biggest-drop').getAttribute('data-time'), '3');
      assert.equal(await page.locator('#biggest-drop').getAttribute('data-frame'), '3');
      assert.match(await page.locator('#biggest-drop .closest-head b').textContent(), /blue 2 -90 hp/);
      assert.match(await page.locator('#biggest-drop .closest-note').textContent(), /Blue 2 lost 90 hp between 2 s and 3 s\./);
      assert.match(await page.locator('#doctor-drop').textContent(), /ready: blue 2 -90 hp at 3 s/);
      await page.click('#drop-jump');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 4 / 4');
      // Worst streak: consecutive recorded downs by one side without a down by the other side.
      assert.equal(await page.locator('#worst-streak').getAttribute('data-count'), '1');
      assert.equal(await page.locator('#worst-streak').getAttribute('data-side'), 'blue');
      assert.equal(await page.locator('#worst-streak').getAttribute('data-start'), '3');
      assert.equal(await page.locator('#worst-streak').getAttribute('data-end'), '3');
      assert.equal(await page.locator('#worst-streak').getAttribute('data-start-frame'), '3');
      assert.equal(await page.locator('#worst-streak').getAttribute('data-end-frame'), '3');
      assert.match(await page.locator('#worst-streak .closest-head b').textContent(), /blue 1 down/);
      assert.match(await page.locator('#worst-streak .closest-note').textContent(), /Blue went down at 3 s\./);
      assert.equal(await page.locator('#doctor-streak').textContent(), 'ready: blue 1 down from 3 s');
      // Longest quiet gap: the longest span between the trace edges and events.
      assert.equal(await page.locator('#quiet-gap').getAttribute('data-seconds'), '2');
      assert.equal(await page.locator('#quiet-gap').getAttribute('data-start'), '0');
      assert.equal(await page.locator('#quiet-gap').getAttribute('data-end'), '2');
      assert.equal(await page.locator('#quiet-gap').getAttribute('data-start-frame'), '0');
      assert.equal(await page.locator('#quiet-gap').getAttribute('data-end-frame'), '2');
      assert.match(await page.locator('#quiet-gap .closest-head b').textContent(), /2 s quiet/);
      assert.match(await page.locator('#quiet-gap .closest-note').textContent(), /No recorded hits or downs between 0 s and 2 s\./);
      assert.equal(await page.locator('#doctor-gap').textContent(), 'ready: 2 s from 0 s to 2 s');
      assert.equal(await page.evaluate(() => {
        const card = document.getElementById('quiet-gap');
        return card.getBoundingClientRect().right <= window.innerWidth + 1;
      }), true, 'the quiet gap card fits 360 px');
      await page.locator('#stage').focus();
      await page.keyboard.press('End');
      await page.click('#gap-jump');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 1 / 4');
      assert.equal(await page.locator('#clock').textContent(), '0.0 s');
      // Hit rhythm: this trace records one blue hit and no red hit, so no pair yet.
      assert.equal(await page.locator('#hit-rhythm').getAttribute('data-blue-hits'), '1');
      assert.equal(await page.locator('#hit-rhythm').getAttribute('data-red-hits'), '0');
      assert.equal(await page.locator('#hit-rhythm').getAttribute('data-fast'), '-1');
      assert.equal(await page.locator('#hit-rhythm').getAttribute('data-fast-team'), 'none');
      assert.equal(await page.locator('#hit-rhythm').getAttribute('data-frame'), '-1');
      assert.equal(await page.locator('#hit-rhythm').getAttribute('data-time'), '-1');
      assert.match(await page.locator('#hit-rhythm .closest-head b').textContent(), /no pair yet/);
      assert.match(await page.locator('#hit-rhythm .closest-note').textContent(), /Hits are recorded, but no side has two yet\./);
      assert.equal(await page.locator('#doctor-rhythm').textContent(), 'missing: no hit pairs');
      assert.equal(await page.locator('#rhythm-jump').count(), 0, 'no jump button without a pair');
      // Hit burst: this trace records one blue hit at 2 s, so the burst is one hit.
      assert.equal(await page.locator('#hit-burst').getAttribute('data-count'), '1');
      assert.equal(await page.locator('#hit-burst').getAttribute('data-blue'), '1');
      assert.equal(await page.locator('#hit-burst').getAttribute('data-red'), '0');
      assert.equal(await page.locator('#hit-burst').getAttribute('data-start'), '2');
      assert.equal(await page.locator('#hit-burst').getAttribute('data-frame'), '2');
      assert.match(await page.locator('#hit-burst .closest-head b').textContent(), /1 hit in 5 s/);
      assert.match(await page.locator('#hit-burst .closest-note').textContent(), /Most hits in any 5 s window: 1 hit from 2 s \(blue 1, red 0\)\./);
      assert.equal(await page.locator('#doctor-burst').textContent(), 'ready: 1 hit in 5 s');
      await page.click('#burst-jump');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 3 / 4');
      // Time to first hit: one blue hit at 2 s, no red hit to answer it.
      assert.equal(await page.locator('#time-to-first-hit').getAttribute('data-first'), '2');
      assert.equal(await page.locator('#time-to-first-hit').getAttribute('data-team'), 'blue');
      assert.equal(await page.locator('#time-to-first-hit').getAttribute('data-frame'), '2');
      assert.equal(await page.locator('#time-to-first-hit').getAttribute('data-answer'), '-1');
      assert.match(await page.locator('#time-to-first-hit .closest-head b').textContent(), /2 s/);
      assert.match(await page.locator('#time-to-first-hit .closest-note').textContent(), /First hit lands 2 s into the trace \(blue\); red has no recorded answer\./);
      assert.equal(await page.locator('#doctor-first').textContent(), 'ready: blue at 2 s');
      await page.click('#first-jump');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 3 / 4');
      // Hit distance: the single blue hit lands 4 units from the nearest red.
      assert.equal(await page.locator('#hit-distance').getAttribute('data-close'), '1');
      assert.equal(await page.locator('#hit-distance').getAttribute('data-mid'), '0');
      assert.equal(await page.locator('#hit-distance').getAttribute('data-far'), '0');
      assert.equal(await page.locator('#hit-distance').getAttribute('data-count'), '1');
      assert.equal(await page.locator('#hit-distance').getAttribute('data-avg'), '4');
      assert.match(await page.locator('#hit-distance .closest-head b').textContent(), /close 1 · mid 0 · far 0/);
      assert.match(await page.locator('#hit-distance .closest-note').textContent(), /Hits by distance between the nearest living players: close 1, mid 0, far 0 \(average 4 units\)\./);
      assert.equal(await page.locator('#doctor-distance').textContent(), 'ready: close 1 · mid 0 · far 0');
      // Hit streak: one blue hit at 2 s, so one hit and no gap yet.
      assert.equal(await page.locator('#hit-streak').getAttribute('data-run'), '1');
      assert.equal(await page.locator('#hit-streak').getAttribute('data-team'), 'blue');
      assert.equal(await page.locator('#hit-streak').getAttribute('data-gap'), '-1');
      assert.equal(await page.locator('#hit-streak').getAttribute('data-frame'), '2');
      assert.equal(await page.locator('#hit-streak').getAttribute('data-time'), '2');
      assert.match(await page.locator('#hit-streak .closest-head b').textContent(), /streak 1 · gap —/);
      assert.match(await page.locator('#hit-streak .closest-note').textContent(), /Longest streak: blue lands 1 hit from 2 s\. Only one recorded hit, so there is no gap yet\./);
      assert.equal(await page.locator('#doctor-hitstreak').textContent(), 'ready: streak 1 · gap —');
      // Session stats: one blue down at 3 s, one hit, four frames.
      assert.equal(await page.locator('#session-stats').getAttribute('data-seconds'), '3');
      assert.equal(await page.locator('#session-stats').getAttribute('data-frames'), '4');
      assert.equal(await page.locator('#session-stats').getAttribute('data-hits'), '1');
      assert.equal(await page.locator('#session-stats').getAttribute('data-downs'), '1');
      assert.equal(await page.locator('#session-stats').getAttribute('data-blue-kd'), '0');
      assert.equal(await page.locator('#session-stats').getAttribute('data-red-kd'), '-1');
      assert.match(await page.locator('#session-stats .closest-head b').textContent(), /blue 0 · red no deaths/);
      assert.match(await page.locator('#session-stats .closest-note').textContent(), /Session: 3 s, 4 frames, 1 hit, 1 down\. Blue 0 K\/D, red no deaths K\/D\./);
      assert.equal(await page.locator('#doctor-session').textContent(), 'ready: blue 0 · red no deaths');
      // Time alive: the events fixture is four frames (0, 1, 2, 3 s); the one
      // blue down lands at 3 s, so both sides are alive 3 s of 3 s recorded
      // (the down frame still has a player standing for the interval to 3 s).
      assert.equal(await page.locator('#time-alive').getAttribute('data-total'), '3');
      assert.match(await page.locator('#time-alive .closest-head b').textContent(), /blue 3 s · red 3 s/);
      assert.match(await page.locator('#time-alive .closest-note').textContent(), /Time alive over 3 s recorded: blue 3 s \(100%\), red 3 s \(100%\)\./);
      assert.equal(await page.locator('#doctor-timealive').textContent(), 'ready: blue 3 s · red 3 s');
      const downPace = page.locator('#down-pace');
      assert.equal(await downPace.count(), 1, 'the down pace card is in the replay');
      assert.equal(await downPace.getAttribute('data-downs'), '1');
      assert.equal(await downPace.getAttribute('data-pairs'), '0');
      assert.match(await downPace.locator('.closest-head b').textContent(), /1 down · no pair yet/);
      assert.equal(await page.locator('#doctor-downpace').textContent(), 'missing: no down pairs');
      const firstBlood = page.locator('#first-blood');
      assert.equal(await firstBlood.count(), 1, 'the first blood card is in the replay');
      assert.equal(await firstBlood.getAttribute('data-team'), 'blue');
      assert.equal(await firstBlood.getAttribute('data-at'), '3');
      assert.match(await firstBlood.locator('.closest-head b').textContent(), /blue · 3 s/);
      assert.match(await firstBlood.locator('.closest-note').textContent(), /First blood: blue went down at 3 s \(frame 3\)\./);
      assert.equal(await page.locator('#doctor-firstblood').textContent(), 'ready: blue at 3 s');
      const rhythmCard = page.locator('#damage-rhythm');
      assert.equal(await rhythmCard.count(), 1, 'the damage rhythm card is in the replay');
      assert.equal(await page.locator('#doctor-damagerhythm').count(), 1, 'the setup check lists the damage rhythm');
      assert.match(await rhythmCard.getAttribute('data-hits'), /^\d+$/);
      const rhythmData = await rhythmCard.evaluate((node) => ({
        hits: node.getAttribute('data-hits'),
        busy: node.getAttribute('data-busy'),
        head: node.querySelector('.closest-head b').textContent,
        note: node.querySelector('.closest-note').textContent,
        doctor: document.getElementById('doctor-damagerhythm').textContent,
      }));
      if (Number(rhythmData.hits) >= 2) {
        assert.match(rhythmData.head, /hits\/s · (blue|red) busiest/);
        assert.match(rhythmData.note, /Damage rhythm: \d+ hits over [\d.]+ s \([\d.]+ hits\/s\)\. Blue \d+ avg/);
        assert.match(rhythmData.doctor, /^ready: /);
      } else if (Number(rhythmData.hits) === 1) {
        assert.equal(rhythmData.head, '1 hit \u00b7 single');
        assert.equal(rhythmData.note, 'One recorded hit; a rate needs at least two.');
        assert.equal(rhythmData.doctor, 'missing: no hits');
      } else {
        assert.equal(rhythmData.head, 'no hits');
        assert.equal(rhythmData.note, 'No recorded hits in this trace.');
        assert.equal(rhythmData.doctor, 'missing: no hits');
      }
      await page.locator('#stage').focus();
      await page.keyboard.press('End');
      await page.click('#hitstreak-jump');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 3 / 4');
      await page.setViewportSize({ width: 360, height: 800 });
      assert.equal(await page.evaluate(() => {
        const card = document.getElementById('worst-streak');
        const list = document.getElementById('event-list');
        const rhythm = document.getElementById('hit-rhythm');
        const burst = document.getElementById('hit-burst');
        const first = document.getElementById('time-to-first-hit');
        const distance = document.getElementById('hit-distance');
        const hs = document.getElementById('hit-streak');
        const ss = document.getElementById('session-stats');
        const ta = document.getElementById('time-alive');
        const rhythmCardEl = document.getElementById('damage-rhythm');
        return rhythmCardEl.getBoundingClientRect().right <= window.innerWidth + 1
          && ta.getBoundingClientRect().right <= window.innerWidth + 1
          && ss.getBoundingClientRect().right <= window.innerWidth + 1
          && hs.getBoundingClientRect().right <= window.innerWidth + 1
          && card.getBoundingClientRect().right <= window.innerWidth + 1
          && list.getBoundingClientRect().right <= window.innerWidth + 1
          && rhythm.getBoundingClientRect().right <= window.innerWidth + 1
          && burst.getBoundingClientRect().right <= window.innerWidth + 1
          && first.getBoundingClientRect().right <= window.innerWidth + 1
          && distance.getBoundingClientRect().right <= window.innerWidth + 1;
      }), true, 'worst streak, event filters, hit rhythm, hit burst, time to first hit, hit distance and hit streak fit 360 px');
      await page.setViewportSize({ width: 1440, height: 900 });
      await page.locator('#stage').focus();
      await page.keyboard.press('Home');
      await page.click('#streak-jump');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 4 / 4');
      await page.click('#closest-jump');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 1 / 4');
      // Drill plan: compiled from the recorded metrics, profile persists, copy works.
      assert.equal(await page.locator('#drill-plan').getAttribute('data-drills'), '4');
      assert.equal(await page.locator('#drill-plan').getAttribute('data-sens'), '30');
      assert.equal(await page.locator('#drill-plan').getAttribute('data-fov'), '90');
      assert.match(await page.locator('#drill-head').textContent(), /4 drills · sens 30 · fov 90/);
      assert.equal(await page.locator('#drill-plan .drill-item').count(), 4);
      assert.match(await page.locator('#drill-plan .drill-item').nth(0).textContent(), /pre-aim first contact/);
      assert.match(await page.locator('#drill-jump-0').textContent(), /Jump to 3 s/);
      await page.click('#drill-jump-0');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 4 / 4');
      await page.fill('#drill-sens', '45');
      await page.fill('#drill-fov', '103');
      assert.equal(await page.locator('#drill-plan').getAttribute('data-sens'), '45');
      assert.equal(await page.locator('#drill-plan').getAttribute('data-fov'), '103');
      assert.match(await page.locator('#drill-head').textContent(), /4 drills · sens 45 · fov 103/);
      await page.click('#drill-copy');
      await page.waitForFunction(() => (document.getElementById('drill-status').textContent || '').length > 0, null, { timeout: 5000 });
      assert.equal(await page.locator('#drill-copy').getAttribute('data-copied'), 'true');
      assert.match(await page.locator('#drill-status').textContent(), /^plan copied · 4 drills$/);
      await page.reload();
      assert.equal(await page.locator('#drill-sens').inputValue(), '45');
      assert.equal(await page.locator('#drill-fov').inputValue(), '103');
      assert.match(await page.locator('#drill-head').textContent(), /4 drills · sens 45 · fov 103/);
      await page.click('#doctor-open');
      assert.match(await page.locator('#doctor-drill').textContent(), /ready: 4 drills · sens 45 · fov 103/);
      await page.click('#doctor-close');
      await page.setViewportSize({ width: 360, height: 800 });
      assert.equal(await page.evaluate(() => document.querySelector('#drill-plan').getBoundingClientRect().right <= window.innerWidth + 1), true,
        'the drill plan card fits a 360 px screen');
      await page.setViewportSize({ width: 1440, height: 900 });
      await page.fill('#drill-sens', '30');
      await page.fill('#drill-fov', '90');
      await page.click('#closest-jump');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 1 / 4');
      await page.click('#next');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 2 / 4');
      // Share link: the URL carries the current second and follows the frame.
      assert.match(await page.locator('#share').getAttribute('data-url'), /[?&]t=1(&|$)/);
      await page.click('#share');
      await page.waitForFunction(() => (document.getElementById('share-status').textContent || '').length > 0, null, { timeout: 5000 });
      assert.equal(await page.locator('#share').getAttribute('data-copied'), 'true');
      const shareText = await page.locator('#share-status').textContent();
      assert.match(shareText, /^link (copied · 1\.0 s|: .*[?&]t=1)/);
      await page.locator('#stage').focus();
      await page.keyboard.press('ArrowRight');
      assert.match(await page.locator('#share').getAttribute('data-url'), /[?&]t=2(&|$)/);
      await page.keyboard.press('ArrowLeft');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 2 / 4');
      // Event stepper, playback speed and the RGB accent, pressed in the real page.
      await page.locator('#stage').focus();
      await page.keyboard.press('Home');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 1 / 4');
      assert.equal(await page.locator('#prev-event').isDisabled(), true);
      assert.equal(await page.locator('#next-event').isDisabled(), false);
      await page.click('#next-event');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 3 / 4');
      assert.equal(await page.locator('#clock').textContent(), '2.0 s');
      assert.equal(await page.locator('#prev-event').isDisabled(), true);
      assert.equal(await page.locator('#next-event').isDisabled(), false);
      await page.click('#next-event');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 4 / 4');
      assert.equal(await page.locator('#next-event').isDisabled(), true);
      assert.equal(await page.locator('#prev-event').isDisabled(), false);
      await page.click('#prev-event');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 3 / 4');
      await page.locator('#stage').focus();
      await page.keyboard.press(']');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 4 / 4');
      await page.keyboard.press('[');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 3 / 4');
      // Down navigation: next/prev down skip hits, disabled at the ends, and comma/period do the same.
      await page.locator('#stage').focus();
      await page.keyboard.press('Home');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 1 / 4');
      assert.equal(await page.locator('#prev-down').isDisabled(), true);
      assert.equal(await page.locator('#next-down').isDisabled(), false);
      await page.click('#next-down');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 4 / 4');
      assert.equal(await page.locator('#prev-down').isDisabled(), true);
      assert.equal(await page.locator('#next-down').isDisabled(), true);
      await page.locator('#stage').focus();
      await page.keyboard.press('Home');
      await page.keyboard.press('.');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 4 / 4');
      await page.keyboard.press('Home');
      await page.keyboard.press(',');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 1 / 4');
      assert.equal(await page.evaluate(() => window.__replaySpeedMs()), 80);
      await page.selectOption('#speed', '4');
      assert.equal(await page.locator('html').getAttribute('data-speed'), '4');
      assert.equal(await page.evaluate(() => window.__replaySpeedMs()), 20);
      await page.selectOption('#speed', '0.5');
      assert.equal(await page.evaluate(() => window.__replaySpeedMs()), 160);
      await page.selectOption('#speed', '4');
      await page.locator('#stage').focus();
      await page.keyboard.press('Home');
      await page.click('#play');
      await page.waitForFunction(() => document.querySelector('#frame').textContent === 'Frame 4 / 4' && document.querySelector('#play').getAttribute('aria-pressed') === 'false', null, { timeout: 3000 });
      assert.equal(await page.locator('#play').getAttribute('aria-pressed'), 'false');
      await page.selectOption('#speed', '1');
      await page.emulateMedia({ reducedMotion: 'no-preference' });
      await goto(`file://${file}`);
      assert.equal(await page.locator('html').getAttribute('data-rgb'), '1');
      assert.equal(await page.locator('#rgb').getAttribute('aria-pressed'), 'true');
      assert.equal(await page.evaluate(() => getComputedStyle(document.documentElement).animationName), 'cw-hue');
      const hueA = await page.evaluate(() => parseFloat(getComputedStyle(document.documentElement).getPropertyValue('--cw-hue')));
      const colorA = await page.locator('.kicker').evaluate((node) => getComputedStyle(node).color);
      await page.waitForTimeout(500);
      const hueB = await page.evaluate(() => parseFloat(getComputedStyle(document.documentElement).getPropertyValue('--cw-hue')));
      const colorB = await page.locator('.kicker').evaluate((node) => getComputedStyle(node).color);
      assert.ok(Number.isFinite(hueA) && Number.isFinite(hueB), 'the hue is a readable angle');
      assert.notEqual(hueA, hueB, 'the hue moves while RGB is on');
      assert.notEqual(colorA, colorB, 'the accent colour changes while RGB is on');
      await page.locator('#stage').focus();
      await page.keyboard.press('c');
      assert.equal(await page.locator('#rgb').getAttribute('aria-pressed'), 'false');
      assert.equal(await page.locator('html').getAttribute('data-rgb'), null);
      assert.equal(await page.evaluate(() => getComputedStyle(document.documentElement).animationName), 'none');
      const stillA = await page.locator('.kicker').evaluate((node) => getComputedStyle(node).color);
      await page.waitForTimeout(250);
      const stillB = await page.locator('.kicker').evaluate((node) => getComputedStyle(node).color);
      assert.equal(stillA, stillB, 'the accent stays still with RGB off');
      assert.equal(stillA, 'rgb(216, 178, 94)', 'RGB off returns the amber accent');
      await page.click('#rgb');
      assert.equal(await page.locator('html').getAttribute('data-rgb'), '1');
      await page.emulateMedia({ reducedMotion: 'reduce' });
      await goto(`file://${file}`);
      assert.equal(await page.locator('html').getAttribute('data-rgb'), '1');
      assert.equal(await page.evaluate(() => getComputedStyle(document.documentElement).animationName), 'none');
      const redA = await page.locator('.kicker').evaluate((node) => getComputedStyle(node).color);
      await page.waitForTimeout(250);
      const redB = await page.locator('.kicker').evaluate((node) => getComputedStyle(node).color);
      assert.equal(redA, redB, 'reduce-motion keeps the accent still');
      await page.emulateMedia({ reducedMotion: 'no-preference' });
      await goto(`file://${file}`);
      await page.evaluate(() => { try { localStorage.removeItem('cw-bookmarks'); } catch {} });
      await goto(`file://${file}`);
      // Keyboard key list: opens from the button or ?, closes by Esc, the close button, the backdrop or ?.
      assert.equal(await page.locator('#keys-help').isHidden(), true);
      assert.equal(await page.locator('#keys-open').getAttribute('aria-expanded'), 'false');
      await page.locator('#stage').focus();
      await page.keyboard.press('?');
      assert.equal(await page.locator('#keys-help').isVisible(), true);
      assert.equal(await page.locator('#keys-open').getAttribute('aria-expanded'), 'true');
      assert.equal(await page.locator('#keys-title').textContent(), 'keyboard keys');
      assert.equal(await page.locator('#keys-help dt').count(), 20);
      assert.match(await page.locator('#keys-help').textContent(), /download the full roster as CSV/);
      assert.match(await page.locator('#keys-help').textContent(), /save or remove a bookmark/);
      assert.match(await page.locator('#keys-help').textContent(), /loop playback on or off/);
      assert.match(await page.locator('#keys-help').textContent(), /cycle the event filter/);
      assert.match(await page.locator('#keys-help').textContent(), /show movement trails/);
      assert.match(await page.locator('#keys-help').textContent(), /show the damage heatmap/);
      assert.match(await page.locator('#keys-help').textContent(), /download a replay manifest/);
      assert.match(await page.locator('#keys-help').textContent(), /download a readable HTML report/);
      assert.match(await page.locator('#keys-help').textContent(), /download a PNG of this frame/);
      assert.match(await page.locator('#keys-help').textContent(), /search the event list/);
      assert.equal(await page.evaluate(() => document.activeElement && document.activeElement.id), 'keys-close');
      await page.keyboard.press('Escape');
      assert.equal(await page.locator('#keys-help').isHidden(), true);
      assert.equal(await page.locator('#keys-open').getAttribute('aria-expanded'), 'false');
      assert.equal(await page.evaluate(() => document.activeElement && document.activeElement.id), 'keys-open');
      await page.locator('#stage').focus();
      await page.keyboard.press('?');
      await page.click('#keys-close');
      assert.equal(await page.locator('#keys-help').isHidden(), true);
      await page.click('#keys-open');
      assert.equal(await page.locator('#keys-help').isVisible(), true);
      await page.mouse.click(5, 5);
      assert.equal(await page.locator('#keys-help').isHidden(), true);
      await page.locator('#stage').focus();
      await page.keyboard.press('?');
      await page.keyboard.press('?');
      assert.equal(await page.locator('#keys-help').isHidden(), true);
      // Bookmarks: button and B save the current frame, chips jump and remove, the count shows in the doctor, and the list survives a reload.
      assert.equal(await page.locator('#bookmarks').getAttribute('data-count'), '0');
      assert.match(await page.locator('#bookmarks').textContent(), /no bookmarks yet/);
      assert.equal(await page.locator('#bookmark').getAttribute('aria-pressed'), 'false');
      assert.equal(await page.locator('#doctor-bookmarks').textContent(), '0 saved');
      await page.locator('#stage').focus();
      await page.keyboard.press('ArrowRight');
      await page.keyboard.press('ArrowRight');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 3 / 4');
      await page.keyboard.press('b');
      assert.equal(await page.locator('#bookmarks').getAttribute('data-count'), '1');
      assert.equal(await page.locator('#bookmark').getAttribute('aria-pressed'), 'true');
      assert.equal(await page.locator('#bookmarks .bookmark-jump').textContent(), '2.0 s');
      assert.equal(await page.locator('#doctor-bookmarks').textContent(), '1 saved');
      // Bookmark labels: edit inline, Escape cancels, Enter saves and shows on the chip, event row and reload; empty clears.
      await page.click('#bookmarks .bookmark-edit');
      assert.equal(await page.locator('.bookmark-label-input').isVisible(), true);
      await page.fill('.bookmark-label-input', 'ace');
      await page.locator('.bookmark-label-input').press('Escape');
      assert.equal(await page.locator('#bookmarks .bookmark-jump').textContent(), '2.0 s');
      await page.click('#bookmarks .bookmark-edit');
      await page.fill('.bookmark-label-input', 'clutch');
      await page.locator('.bookmark-label-input').press('Enter');
      assert.equal(await page.locator('#bookmarks .bookmark-jump').textContent(), '2.0 s · clutch');
      assert.equal(await page.locator('#bookmarks .bookmark-jump').getAttribute('data-label'), 'clutch');
      assert.equal(await page.locator('#bookmarks .bookmark-edit').textContent(), 'edit');
      assert.match(await page.locator('#event-rows .event-row.bookmark').textContent(), /bookmark · clutch/);
      await page.reload();
      assert.equal(await page.locator('#bookmarks .bookmark-jump').textContent(), '2.0 s · clutch');
      await page.click('#bookmarks .bookmark-edit');
      await page.fill('.bookmark-label-input', 'x'.repeat(60));
      assert.equal(await page.locator('.bookmark-label-input').inputValue().then((v) => v.length <= 40), true);
      await page.fill('.bookmark-label-input', '');
      await page.locator('.bookmark-label-input').press('Enter');
      assert.equal(await page.locator('#bookmarks .bookmark-jump').textContent(), '2.0 s');
      assert.equal(await page.locator('#bookmarks .bookmark-edit').textContent(), 'label');
      await page.keyboard.press('Home');
      assert.equal(await page.locator('#bookmark').getAttribute('aria-pressed'), 'false');
      await page.click('#bookmark');
      assert.equal(await page.locator('#bookmarks').getAttribute('data-count'), '2');
      assert.equal(await page.locator('#bookmarks .bookmark-jump').count(), 2);
      assert.equal(await page.locator('#bookmark').getAttribute('aria-pressed'), 'true');
      assert.equal(await page.locator('#bookmarks .bookmark-jump').first().textContent(), '0.0 s');
      await page.click('#bookmarks .bookmark-jump >> nth=1');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 3 / 4');
      assert.equal(await page.locator('#bookmark').getAttribute('aria-pressed'), 'true');
      await page.click('#bookmarks .bookmark-remove >> nth=0');
      assert.equal(await page.locator('#bookmarks').getAttribute('data-count'), '1');
      assert.equal(await page.locator('#bookmarks .bookmark-jump').first().textContent(), '2.0 s');
      await page.click('#bookmark');
      assert.equal(await page.locator('#bookmarks').getAttribute('data-count'), '0');
      assert.match(await page.locator('#bookmarks').textContent(), /no bookmarks yet/);
      await page.keyboard.press('b');
      assert.equal(await page.locator('#bookmarks').getAttribute('data-count'), '1');
      await page.reload();
      assert.equal(await page.locator('#bookmarks').getAttribute('data-count'), '1');
      assert.equal(await page.locator('#bookmarks .bookmark-jump').textContent(), '2.0 s');
      assert.equal(await page.locator('#doctor-bookmarks').textContent(), '1 saved');
      await page.click('#bookmarks .bookmark-jump');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 3 / 4');
      await page.click('#bookmarks .bookmark-remove');
      assert.equal(await page.locator('#bookmarks').getAttribute('data-count'), '0');
      await page.reload();
      assert.equal(await page.locator('#bookmarks').getAttribute('data-count'), '0');
      // Event list: every recorded event is a row, a row jumps to its frame, the filters work by button and key, and the choice survives a reload.
      assert.equal(await page.locator('#event-list').getAttribute('data-count'), '2');
      assert.equal(await page.locator('#event-list').getAttribute('data-shown'), '2');
      assert.equal(await page.locator('#event-list').getAttribute('data-filter'), 'all');
      assert.equal(await page.locator('#events-count').textContent(), '2 of 2');
      assert.equal(await page.locator('#event-rows .event-row').count(), 2);
      assert.equal(await page.locator('#event-rows .event-row.hit').count(), 1);
      assert.equal(await page.locator('#event-rows .event-row.down').count(), 1);
      assert.match(await page.locator('#event-rows .event-row').first().textContent(), /2\.0 s/);
      assert.match(await page.locator('#event-rows .event-row').first().textContent(), /blue hit/);
      assert.match(await page.locator('#event-rows .event-row').last().textContent(), /3\.0 s/);
      assert.match(await page.locator('#event-rows .event-row').last().textContent(), /blue down/);
      assert.equal(await page.locator('#doctor-events').textContent(), '2 listed · 2 shown');
      await page.click('#event-rows .event-row >> nth=0');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 3 / 4');
      assert.equal(await page.locator('#event-rows .event-row').first().getAttribute('aria-current'), 'true');
      assert.equal(await page.locator('#event-rows .event-row').last().getAttribute('aria-current'), 'false');
      await page.click('#ev-filter-hits');
      assert.equal(await page.locator('#event-list').getAttribute('data-filter'), 'hits');
      assert.equal(await page.locator('#event-list').getAttribute('data-shown'), '1');
      assert.equal(await page.locator('#events-count').textContent(), '1 of 2');
      assert.equal(await page.locator('#ev-filter-hits').getAttribute('aria-pressed'), 'true');
      assert.equal(await page.locator('#ev-filter-all').getAttribute('aria-pressed'), 'false');
      assert.equal(await page.locator('#event-rows .event-row.hit').isVisible(), true);
      assert.equal(await page.locator('#event-rows .event-row.down').isVisible(), false);
      await page.locator('#stage').focus();
      await page.keyboard.press('e');
      assert.equal(await page.locator('#event-list').getAttribute('data-filter'), 'downs');
      assert.equal(await page.locator('#events-count').textContent(), '1 of 2');
      assert.equal(await page.locator('#event-rows .event-row.down').isVisible(), true);
      assert.equal(await page.locator('#event-rows .event-row.hit').isVisible(), false);
      await page.click('#event-rows .event-row.down');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 4 / 4');
      assert.equal(await page.locator('#event-rows .event-row.down').getAttribute('aria-current'), 'true');
      await page.reload();
      assert.equal(await page.locator('#event-list').getAttribute('data-filter'), 'downs');
      assert.equal(await page.locator('#ev-filter-downs').getAttribute('aria-pressed'), 'true');
      assert.equal(await page.locator('#events-count').textContent(), '1 of 2');
      // Bookmarks join the event list and the filter cycle covers bookmarks and other.
      await page.locator('#stage').focus();
      await page.keyboard.press('Home');
      await page.keyboard.press('b');
      assert.equal(await page.locator('#ev-count-bookmarks').textContent(), '1');
      assert.equal(await page.locator('#event-list').getAttribute('data-count'), '2');
      assert.equal(await page.locator('#event-rows .event-row.bookmark').count(), 1);
      await page.click('#ev-filter-bookmarks');
      assert.equal(await page.locator('#event-list').getAttribute('data-filter'), 'bookmarks');
      assert.equal(await page.locator('#event-list').getAttribute('data-shown'), '1');
      assert.equal(await page.locator('#events-count').textContent(), '1 of 3');
      assert.equal(await page.locator('#ev-filter-bookmarks').getAttribute('aria-pressed'), 'true');
      assert.equal(await page.locator('#event-rows .event-row.bookmark').isVisible(), true);
      assert.equal(await page.locator('#event-rows .event-row.hit').isVisible(), false);
      assert.match(await page.locator('#event-rows .event-row.bookmark').textContent(), /bookmark/);
      await page.locator('#stage').focus();
      await page.keyboard.press('e');
      assert.equal(await page.locator('#event-list').getAttribute('data-filter'), 'other');
      assert.equal(await page.locator('#event-list').getAttribute('data-shown'), '0');
      assert.equal(await page.locator('#events-count').textContent(), '0 of 3');
      assert.equal(await page.locator('#events-empty').isVisible(), true);
      assert.match(await page.locator('#events-empty').textContent(), /no other events/);
      await page.locator('#stage').focus();
      await page.keyboard.press('e');
      assert.equal(await page.locator('#event-list').getAttribute('data-filter'), 'all');
      assert.equal(await page.locator('#event-rows .event-row:visible').count(), 3);
      await page.click('#event-rows .event-row.bookmark');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 1 / 4');
      await page.click('#bookmark');
      assert.equal(await page.locator('#ev-count-bookmarks').textContent(), '0');
      assert.equal(await page.locator('#event-rows .event-row.bookmark').count(), 0);
      assert.equal(await page.locator('#event-rows .event-row:visible').count(), 2);
      await page.locator('#stage').focus();
      await page.keyboard.press('e');
      assert.equal(await page.locator('#event-list').getAttribute('data-filter'), 'hits');
      await page.click('#ev-filter-all');
      assert.equal(await page.evaluate(() => document.querySelector('#event-list').getBoundingClientRect().right <= window.innerWidth + 1), true,
        'the event list stays inside the page');
      // Event search combines with the type filter and copy shown copies only the visible rows.
      await page.fill('#event-search', 'down');
      assert.equal(await page.locator('#event-list').getAttribute('data-query'), 'down');
      assert.equal(await page.locator('#event-list').getAttribute('data-shown'), '1');
      assert.equal(await page.locator('#events-count').textContent(), '1 of 2');
      assert.equal(await page.locator('#event-rows .event-row.down').isVisible(), true);
      assert.equal(await page.locator('#event-rows .event-row.hit').isVisible(), false);
      await page.click('#events-copy');
      await page.waitForFunction(() => (document.getElementById('events-copy-status').textContent || '').length > 0, null, { timeout: 5000 });
      assert.equal(await page.locator('#events-copy').getAttribute('data-copied'), 'true');
      assert.equal(await page.locator('#events-copy').getAttribute('data-rows'), '1');
      assert.match(await page.locator('#events-copy-status').textContent(), /^events copied · 1 event$/);

      // Download shown exports the same visible rows as a CSV file with a header.
      const eventsCsvDownload = await Promise.all([page.waitForEvent('download'), page.click('#events-csv')]);
      assert.equal(eventsCsvDownload[0].suggestedFilename(), 'combat-wraith-replay-4-frames-events.csv');
      assert.equal(await page.locator('#events-csv').getAttribute('data-saved'), 'true');
      assert.equal(await page.locator('#events-csv').getAttribute('data-rows'), '1');
      assert.match(await page.locator('#events-csv-status').textContent(), /^events csv saved · 1 event$/);
      const csvBody = fs.readFileSync(await eventsCsvDownload[0].path(), 'utf8');
      assert.equal(csvBody.split('\n')[0], 'time_s,type,label,frame,team');
      assert.equal(csvBody.trim().split('\n').length, 2);
      assert.match(csvBody, /down/);
      await page.click('#event-search-clear');
      assert.equal(await page.inputValue('#event-search'), '');
      assert.equal(await page.locator('#event-list').getAttribute('data-shown'), '2');
      // The shown event summary counts only the visible rows and the filter updates it.
      assert.equal(await page.locator('#events-summary').getAttribute('data-shown'), '2');
      assert.equal(await page.locator('#events-summary li[data-k="hits"] b').textContent(), '1');
      assert.equal(await page.locator('#events-summary li[data-k="downs"] b').textContent(), '1');
      assert.match(await page.locator('#events-summary li[data-k="span"] b').textContent(), /^2\.0–3\.0 s$/);
      await page.click('#ev-filter-hits');
      assert.equal(await page.locator('#events-summary').getAttribute('data-shown'), '1');
      assert.equal(await page.locator('#events-summary').getAttribute('data-downs'), '0');
      assert.equal(await page.locator('#events-summary li[data-k="downs"] b').textContent(), '0');
      await page.click('#ev-filter-all');
      await page.locator('#stage').focus();
      await page.keyboard.press('/');
      assert.equal(await page.evaluate(() => document.activeElement && document.activeElement.id), 'event-search');
      await page.fill('#event-search', 'zzz');
      assert.equal(await page.locator('#event-list').getAttribute('data-shown'), '0');
      assert.equal(await page.locator('#events-empty').isVisible(), true);
      assert.match(await page.locator('#events-empty').textContent(), /no events match "zzz"/);
      assert.equal(await page.locator('#events-summary').getAttribute('data-shown'), '0');
      assert.match(await page.locator('#events-summary').textContent(), /no shown events/);
      assert.equal(await page.locator('#events-copy').isDisabled(), true);
      assert.equal(await page.locator('#events-csv').isDisabled(), true);
      await page.locator('#event-search').press('Escape');
      assert.equal(await page.inputValue('#event-search'), '');
      assert.equal(await page.locator('#event-list').getAttribute('data-shown'), '2');
      await page.click('#ev-filter-hits');
      await page.fill('#event-search', 'blue hit');
      assert.equal(await page.locator('#event-list').getAttribute('data-shown'), '1');
      await page.click('#ev-filter-downs');
      assert.equal(await page.locator('#event-list').getAttribute('data-shown'), '0');
      assert.match(await page.locator('#events-empty').textContent(), /no events match "blue hit"/);
      await page.click('#ev-filter-all');
      await page.click('#event-search-clear');
      assert.equal(await page.locator('#event-rows .event-row:visible').count(), 2);
      // Loop playback and remembered speed: speed survives a reload, loop wraps the last frame to the first and keeps playing, L toggles it.
      await page.evaluate(() => { try { localStorage.removeItem('cw-loop'); localStorage.removeItem('cw-speed'); } catch {} });
      await goto(`file://${file}`);
      assert.equal(await page.locator('#loop').getAttribute('aria-pressed'), 'false');
      assert.equal(await page.locator('#loop').textContent(), 'loop');
      assert.equal(await page.locator('#speed').inputValue(), '1');
      await page.selectOption('#speed', '4');
      await page.reload();
      assert.equal(await page.locator('#speed').inputValue(), '4');
      assert.equal(await page.evaluate(() => window.__replaySpeedMs()), 20);
      await page.click('#loop');
      assert.equal(await page.locator('#loop').getAttribute('aria-pressed'), 'true');
      await page.reload();
      assert.equal(await page.locator('#loop').getAttribute('aria-pressed'), 'true');
      await page.selectOption('#speed', '1');
      await page.locator('#stage').focus();
      await page.keyboard.press('Home');
      await page.click('#play');
      await page.waitForFunction(() => document.querySelector('#frame').textContent === 'Frame 4 / 4', null, { timeout: 3000 });
      assert.equal(await page.locator('#play').getAttribute('aria-pressed'), 'true', 'loop keeps playing on the last frame');
      await page.waitForFunction(() => document.querySelector('#frame').textContent === 'Frame 1 / 4' && document.querySelector('#play').getAttribute('aria-pressed') === 'true', null, { timeout: 3000 });
      await page.click('#play');
      assert.equal(await page.locator('#play').getAttribute('aria-pressed'), 'false');
      await page.locator('#stage').focus();
      await page.keyboard.press('l');
      assert.equal(await page.locator('#loop').getAttribute('aria-pressed'), 'false');
      await page.reload();
      assert.equal(await page.locator('#loop').getAttribute('aria-pressed'), 'false');
      await page.locator('#stage').focus();
      await page.keyboard.press('l');
      assert.equal(await page.locator('#loop').getAttribute('aria-pressed'), 'true');
      await page.click('#loop');
      assert.equal(await page.locator('#loop').getAttribute('aria-pressed'), 'false');
      await page.selectOption('#speed', '1');
      await page.evaluate(() => { try { localStorage.removeItem('cw-loop'); localStorage.removeItem('cw-speed'); } catch {} });
      await page.locator('#stage').focus();
      await page.keyboard.press('Home');
      await page.locator('#stage').focus();
      await page.keyboard.press('ArrowRight');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 2 / 4');
      // Motion trails: off by default, the button or T draws the paths so far and reports the point count, active button takes the RGB hue.
      await page.locator('#stage').focus();
      await page.keyboard.press('Home');
      assert.equal(await page.locator('#trails').getAttribute('aria-pressed'), 'false');
      assert.equal(await page.locator('#stage').getAttribute('data-trails'), '0');
      await page.click('#trails');
      assert.equal(await page.locator('#trails').getAttribute('aria-pressed'), 'true');
      const trailPoints = Number(await page.locator('#stage').getAttribute('data-trails'));
      assert.ok(trailPoints >= 3, `trails draw the first frame players, got ${trailPoints}`);
      await page.click('#next');
      const trailMore = Number(await page.locator('#stage').getAttribute('data-trails'));
      assert.ok(trailMore > trailPoints, `stepping forward lengthens the trails, got ${trailMore} <= ${trailPoints}`);
      assert.equal(await page.locator('#frame').textContent(), 'Frame 2 / 4');
      await page.locator('#stage').focus();
      await page.keyboard.press('t');
      assert.equal(await page.locator('#trails').getAttribute('aria-pressed'), 'false');
      assert.equal(await page.locator('#stage').getAttribute('data-trails'), '0');
      await page.locator('#stage').focus();
      await page.keyboard.press('t');
      assert.equal(await page.locator('#trails').getAttribute('aria-pressed'), 'true');
      await page.click('#trails');
      assert.equal(await page.locator('#trails').getAttribute('aria-pressed'), 'false');
      // Damage heatmap: off by default, the button or H fills flat cells from recorded health drops and reports counts.
      await page.locator('#stage').focus();
      await page.keyboard.press('Home');
      assert.equal(await page.locator('#heat').getAttribute('aria-pressed'), 'false');
      assert.equal(await page.locator('#heat-status').textContent(), 'heatmap off');
      assert.equal(await page.locator('#stage').getAttribute('data-heat'), '0');
      const baseCanvas = await page.locator('#stage').evaluate((node) => node.toDataURL());
      await page.click('#heat');
      assert.equal(await page.locator('#heat').getAttribute('aria-pressed'), 'true');
      assert.equal(await page.locator('#stage').getAttribute('data-heat'), '5');
      assert.equal(await page.locator('#stage').getAttribute('data-heat-downs'), '1');
      assert.equal(await page.locator('#stage').getAttribute('data-heat-cells'), '2');
      assert.equal(await page.locator('#heat-status').textContent(), 'heatmap · 5 hits on 2 cells · 1 down');
      const heatCanvas = await page.locator('#stage').evaluate((node) => node.toDataURL());
      assert.notEqual(heatCanvas, baseCanvas, 'the heatmap draws cells on the stage');
      await page.locator('#stage').focus();
      await page.keyboard.press('h');
      assert.equal(await page.locator('#heat').getAttribute('aria-pressed'), 'false');
      assert.equal(await page.locator('#heat-status').textContent(), 'heatmap off');
      assert.equal(await page.locator('#stage').getAttribute('data-heat'), '0');
      await page.locator('#stage').focus();
      await page.keyboard.press('h');
      assert.equal(await page.locator('#heat').getAttribute('aria-pressed'), 'true');
      await page.click('#heat');
      assert.equal(await page.locator('#heat').getAttribute('aria-pressed'), 'false');
      // Death recap: each recorded down lists the health both sides lost in the 5 s before it and jumps to its frame.
      await goto(`file://${file}`);
      assert.equal(await page.locator('#death-recap').getAttribute('data-downs'), '1');
      assert.equal(await page.locator('#death-recap').getAttribute('data-shown'), '1');
      assert.equal(await page.locator('#death-recap .recap-head b').textContent(), '1 down');
      assert.deepEqual(await page.locator('#death-recap thead th').allTextContents(), ['time', 'down', 'blue lost', 'red lost', 'frame']);
      assert.equal(await page.locator('#death-recap tbody tr').count(), 1);
      const recapRow = page.locator('#death-recap tbody tr').first();
      assert.equal(await recapRow.getAttribute('data-team'), '0');
      assert.equal(await recapRow.getAttribute('data-frame'), '3');
      assert.equal(await recapRow.getAttribute('data-time'), '3');
      assert.equal(await recapRow.getAttribute('data-blue-lost'), '110');
      assert.equal(await recapRow.getAttribute('data-red-lost'), '0');
      assert.match(await recapRow.textContent(), /blue down/);
      assert.match(await recapRow.textContent(), /110 hp/);
      assert.match(await page.locator('#death-recap .recap-note').textContent(), /no attacker id/);
      assert.match(await page.locator('#doctor-recap').textContent(), /ready: 1 down · last window blue 110 hp · red 0 hp/);
      await page.click('.recap-jump');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 4 / 4');
      assert.equal(await page.evaluate(() => document.querySelector('#death-recap').getBoundingClientRect().right <= window.innerWidth + 1), true,
        'the death recap stays inside the page');
      // Themes panel: accent options including rgb, the picked accent applies and survives a reload, Escape and the backdrop close it.
      await page.evaluate(() => { try { localStorage.removeItem('cw-accent'); } catch {} });
      await goto(`file://${file}`);
      assert.equal(await page.locator('#themes-help').isHidden(), true);
      assert.equal(await page.locator('#themes-open').getAttribute('aria-expanded'), 'false');
      await page.click('#themes-open');
      assert.equal(await page.locator('#themes-help').isVisible(), true);
      assert.equal(await page.locator('#themes-title').textContent(), 'themes');
      assert.equal(await page.locator('#themes-help .accent-option').count(), 6);
      assert.equal(await page.locator('#accent-rgb').getAttribute('aria-pressed'), 'true');
      await page.click('#accent-lime');
      assert.equal(await page.locator('html').getAttribute('data-accent'), 'lime');
      assert.equal(await page.locator('html').getAttribute('data-rgb'), null);
      assert.equal(await page.locator('#accent-lime').getAttribute('aria-pressed'), 'true');
      assert.equal(await page.locator('#accent-rgb').getAttribute('aria-pressed'), 'false');
      assert.equal(await page.locator('#rgb').getAttribute('aria-pressed'), 'false');
      assert.equal(await page.locator('.kicker').evaluate((node) => getComputedStyle(node).color), 'rgb(190, 242, 100)');
      assert.equal(await page.evaluate(() => getComputedStyle(document.documentElement).animationName), 'none');
      await page.reload();
      assert.equal(await page.locator('html').getAttribute('data-accent'), 'lime');
      assert.equal(await page.locator('#accent-lime').getAttribute('aria-pressed'), 'true');
      await page.click('#themes-open');
      await page.click('#accent-rgb');
      assert.equal(await page.locator('html').getAttribute('data-rgb'), '1');
      assert.equal(await page.locator('#accent-rgb').getAttribute('aria-pressed'), 'true');
      assert.equal(await page.locator('#rgb').getAttribute('aria-pressed'), 'true');
      assert.equal(await page.evaluate(() => getComputedStyle(document.documentElement).animationName), 'cw-hue');
      const themeHueA = await page.evaluate(() => parseFloat(getComputedStyle(document.documentElement).getPropertyValue('--cw-hue')));
      await page.waitForTimeout(300);
      const themeHueB = await page.evaluate(() => parseFloat(getComputedStyle(document.documentElement).getPropertyValue('--cw-hue')));
      assert.notEqual(themeHueA, themeHueB, 'the rgb theme cycles the hue');
      await page.keyboard.press('Escape');
      assert.equal(await page.locator('#themes-help').isHidden(), true);
      assert.equal(await page.locator('#themes-open').getAttribute('aria-expanded'), 'false');
      await page.click('#themes-open');
      await page.mouse.click(5, 5);
      assert.equal(await page.locator('#themes-help').isHidden(), true);
      await page.evaluate(() => { try { localStorage.removeItem('cw-accent'); } catch {} });
      await goto(`file://${file}`);
      assert.equal(await page.locator('#accent-rgb').getAttribute('aria-pressed'), 'true');
      // Side scoreboard: two side rows, lowercase columns, data attributes the page can read.
      assert.equal(await page.locator('#scoreboard').isVisible(), true);
      assert.equal(await page.locator('#scoreboard caption').textContent(), 'side scoreboard');
      assert.deepEqual(await page.locator('#scoreboard thead th').allTextContents(), ['side', 'hits taken', 'damage dealt', 'downs', 'k/d']);
      assert.equal(await page.locator('#scoreboard tbody tr').count(), 2);
      assert.equal(await page.locator('#scoreboard tbody tr[data-side="blue"] th').textContent(), 'blue');
      assert.equal(await page.locator('#scoreboard tbody tr[data-side="red"] th').textContent(), 'red');
      assert.match(await page.locator('#scoreboard').getAttribute('data-blue-downs'), /^\d+$/);
      assert.match(await page.locator('#scoreboard').getAttribute('data-red-damage'), /^\d+(\.\d+)?$/);
      // Roster: the frame's recorded players, numbered per side, with health and nearest enemy, following the frame.
      await goto(`file://${file}`);
      assert.equal(await page.locator('#roster').getAttribute('data-rows'), '3');
      assert.equal(await page.locator('#roster').getAttribute('data-blue'), '2');
      assert.equal(await page.locator('#roster').getAttribute('data-red'), '1');
      assert.equal(await page.locator('#roster-count').textContent(), '3 players');
      assert.equal(await page.locator('#roster-rows tr').count(), 3);
      assert.deepEqual(await page.locator('#roster thead th').allTextContents(), ['player', 'health', 'nearest enemy']);
      assert.equal(await page.locator('#roster-rows tr').first().locator('td').first().textContent(), 'blue 1');
      assert.equal(await page.locator('#roster-rows tr[data-team="0"]').nth(1).locator('td').first().textContent(), 'blue 2');
      assert.equal(await page.locator('#roster-rows tr[data-team="1"] td').first().textContent(), 'red 1');
      assert.equal(await page.locator('#roster-rows tr').first().getAttribute('data-hp'), '100');
      assert.equal(await page.locator('#roster-rows tr').first().getAttribute('data-nearest'), '7.0');
      assert.match(await page.locator('#roster-rows tr').first().textContent(), /7\.0 units/);
      assert.match(await page.locator('#doctor-roster').textContent(), /3 rows at frame 1/);
      await page.click('#next');
      assert.equal(await page.locator('#roster-rows tr').first().getAttribute('data-hp'), '95');
      assert.match(await page.locator('#doctor-roster').textContent(), /3 rows at frame 2/);
      await page.locator('#stage').focus();
      await page.keyboard.press('End');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 4 / 4');
      assert.equal(await page.locator('#roster-rows tr[data-team="0"]').nth(1).getAttribute('data-hp'), '0');
      assert.equal(await page.locator('#roster-rows tr[data-team="0"]').nth(1).getAttribute('data-nearest'), '-1');
      assert.match(await page.locator('#roster-rows tr[data-team="0"]').nth(1).textContent(), /none/);
      assert.equal(await page.evaluate(() => document.querySelector('#roster').getBoundingClientRect().right <= window.innerWidth + 1), true,
        'the roster stays inside the page');
      // Export manifest: the button downloads a JSON file with app, version, frames, bookmarks and events; X does the same.
      await page.evaluate(() => { try { localStorage.removeItem('cw-bookmarks'); localStorage.setItem('cw-event-filter', 'all'); } catch {} });
      await goto(`file://${file}`);
      assert.equal(await page.locator('#export-status').textContent(), '');
      await page.click('#next');
      await page.locator('#stage').focus();
      await page.keyboard.press('b');
      await page.click('#bookmarks .bookmark-edit');
      await page.fill('.bookmark-label-input', 'clutch');
      await page.locator('.bookmark-label-input').press('Enter');
      const [download] = await Promise.all([
        page.waitForEvent('download'),
        page.click('#export'),
      ]);
      assert.equal(download.suggestedFilename(), 'combat-wraith-replay-4-frames.json');
      const dpath = await download.path();
      const manifest = JSON.parse(fs.readFileSync(dpath, 'utf8'));
      assert.equal(manifest.app, 'combat-wraith');
      assert.equal(manifest.frames, 4);
      assert.equal(manifest.duration_s, 3);
      assert.equal(manifest.bookmarks.length, 1);
      assert.equal(manifest.bookmarks[0].frame, 2);
      assert.equal(manifest.bookmarks[0].t, 1);
      assert.equal(manifest.bookmarks[0].label, 'clutch');
      assert.equal(manifest.events.length, 2);
      assert.equal(manifest.events[1].text, 'blue down');
      assert.equal(manifest.current.frame, 2);
      assert.equal(await page.locator('#export').getAttribute('data-manifest'), 'combat-wraith-replay-4-frames.json');
      assert.equal(await page.locator('#export-status').getAttribute('data-saved'), 'true');
      assert.equal(await page.locator('#export-status').textContent(), 'manifest saved · 1 bookmark');
      const [download2] = await Promise.all([
        page.waitForEvent('download'),
        (async () => { await page.locator('#stage').focus(); await page.keyboard.press('x'); })(),
      ]);
      assert.equal(download2.suggestedFilename(), 'combat-wraith-replay-4-frames.json');
      // CSV export: the button and V download every frame's roster with a header row.
      const [csvDownload] = await Promise.all([
        page.waitForEvent('download'),
        page.click('#csv'),
      ]);
      assert.equal(csvDownload.suggestedFilename(), 'combat-wraith-replay-4-frames.csv');
      const csvPath = await csvDownload.path();
      const csvText = fs.readFileSync(csvPath, 'utf8');
      const csvLines = csvText.trim().split('\n');
      assert.equal(csvLines[0], 'frame,time_s,player,team,slot,x,z,hp');
      assert.equal(csvLines.length, 13, 'one header row and three players in all four frames');
      assert.equal(csvLines[1], '1,0,blue 1,0,1,1,3,100');
      assert.equal(csvLines[4], '2,1,blue 1,0,1,1,3,95');
      assert.equal(await page.locator('#csv').getAttribute('data-csv'), 'combat-wraith-replay-4-frames.csv');
      assert.equal(await page.locator('#csv-status').getAttribute('data-saved'), 'true');
      assert.equal(await page.locator('#csv-status').textContent(), 'csv saved · 12 rows');
      const [csvDownload2] = await Promise.all([
        page.waitForEvent('download'),
        (async () => { await page.locator('#stage').focus(); await page.keyboard.press('v'); })(),
      ]);
      assert.equal(csvDownload2.suggestedFilename(), 'combat-wraith-replay-4-frames.csv');
      // HTML report: the button and R download one readable file with the real trace summary, events and bookmarks.
      const [reportDownload] = await Promise.all([
        page.waitForEvent('download'),
        page.click('#report'),
      ]);
      assert.equal(reportDownload.suggestedFilename(), 'combat-wraith-replay-4-frames-report.html');
      const reportPath = await reportDownload.path();
      const reportHtml = fs.readFileSync(reportPath, 'utf8');
      assert.match(reportHtml, /^<!doctype html>/);
      assert.match(reportHtml, /<h1>combat-wraith replay report<\/h1>/);
      assert.match(reportHtml, /<td>frames<\/td><td>4<\/td>/);
      assert.match(reportHtml, /<td>duration<\/td><td>3 s<\/td>/);
      assert.match(reportHtml, /<td>events<\/td><td>2<\/td>/);
      assert.match(reportHtml, /<td>bookmarks<\/td><td>1<\/td>/);
      assert.match(reportHtml, /blue down/);
      assert.match(reportHtml, /<td>2<\/td><td>1\.00 s<\/td>/);
      assert.match(reportHtml, /Health lost is the sum of drops/);
      assert.equal(await page.locator('#report').getAttribute('data-report'), 'combat-wraith-replay-4-frames-report.html');
      assert.equal(await page.locator('#report-status').getAttribute('data-saved'), 'true');
      assert.equal(await page.locator('#report-status').textContent(), 'report saved · 4 frames');
      const [reportDownload2] = await Promise.all([
        page.waitForEvent('download'),
        (async () => { await page.locator('#stage').focus(); await page.keyboard.press('r'); })(),
      ]);
      assert.equal(reportDownload2.suggestedFilename(), 'combat-wraith-replay-4-frames-report.html');
      // Snapshot export: the button and P download the current stage as a PNG.
      await page.locator('#stage').focus();
      await page.keyboard.press('Home');
      const [shotDownload] = await Promise.all([
        page.waitForEvent('download'),
        page.click('#snapshot'),
      ]);
      assert.equal(shotDownload.suggestedFilename(), 'combat-wraith-replay-4-frames-frame-1.png');
      const shotPath = await shotDownload.path();
      const shotBytes = fs.readFileSync(shotPath);
      assert.equal(shotBytes.subarray(0, 8).toString('hex'), '89504e470d0a1a0a', 'the snapshot is a real PNG');
      assert.ok(shotBytes.length > 2000, `the snapshot has content (${shotBytes.length} bytes)`);
      assert.equal(await page.locator('#snapshot').getAttribute('data-snapshot'), 'combat-wraith-replay-4-frames-frame-1.png');
      await page.waitForFunction(() => document.querySelector('#snapshot-status').textContent === 'snapshot saved · frame 1');
      assert.equal(await page.locator('#snapshot-status').getAttribute('data-saved'), 'true');
      await page.click('#next');
      const [shotDownload2] = await Promise.all([
        page.waitForEvent('download'),
        (async () => { await page.locator('#stage').focus(); await page.keyboard.press('p'); })(),
      ]);
      assert.equal(shotDownload2.suggestedFilename(), 'combat-wraith-replay-4-frames-frame-2.png');
      await page.waitForFunction(() => document.querySelector('#snapshot-status').textContent === 'snapshot saved · frame 2');
      const reportPage = await browser.newPage();
      await reportPage.setViewportSize({ width: 360, height: 800 });
      const reportPreview = path.join(dir, 'report-preview.html');
      fs.copyFileSync(reportPath, reportPreview);
      await reportPage.goto(`file://${reportPreview}`);
      assert.equal(await reportPage.locator('h1').textContent(), 'combat-wraith replay report');
      assert.equal(await reportPage.locator('table').count(), 3);
      assert.equal(await reportPage.evaluate(() => document.documentElement.scrollWidth > window.innerWidth), false,
        'the exported report fits a 360 px screen');
      await reportPage.close();
      await page.evaluate(() => { try { localStorage.removeItem('cw-bookmarks'); } catch {} });
      await goto(`file://${file}`);
      await page.click('#next');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 2 / 4');
      if (process.env.REPLAY_SHOT) await page.screenshot({ path: process.env.REPLAY_SHOT, fullPage: true });
      assert.equal(await page.locator('#dps').getAttribute('data-peak'), '90');
      assert.equal(await page.locator('#dps .dps-bars i').count(), 4);
      assert.match(await page.locator('#dps .dps-head b').textContent(), /peak 90 hp\/s/);
      assert.equal(await page.locator('#dps .dps-bars i').last().evaluate((node) => node.getBoundingClientRect().height > 2), true);
      assert.equal(await page.locator('#health-control').getAttribute('data-blue'), '0');
      assert.equal(await page.locator('#health-control').getAttribute('data-red'), '3');
      assert.equal(await page.locator('#health-control').getAttribute('data-even'), '1');
      assert.equal(await page.locator('#health-control').getAttribute('data-seconds'), '4');
      assert.match(await page.locator('#health-control .control-head b').textContent(), /blue 0 s · red 3 s · even 1 s/);
      assert.equal(await page.locator('#health-control .control-strip i').count(), 4);
      assert.equal(await page.locator('#health-control .control-strip i.red').count(), 3);
      assert.equal(await page.locator('#health-control .control-strip i.even').count(), 1);
      assert.equal(await page.locator('#health-control .control-legend i').count(), 3);
      assert.equal(await page.locator('#health-control details tbody tr').count(), 4);
      assert.match(await page.locator('#health-control details tbody tr').last().textContent(), /3 s\s*45%\s*100%\s*red/);
      assert.equal(await page.locator('#team-health').getAttribute('data-points'), '4');
      assert.equal(await page.locator('#team-health').getAttribute('data-blue-final'), '45');
      assert.equal(await page.locator('#first-down').getAttribute('data-blue'), '3');
      assert.equal(await page.locator('#first-down').getAttribute('data-red'), '-1');
      assert.match(await page.locator('#first-down').textContent(), /blue 3 s · red none/);
      assert.equal(await page.locator('#first-hit').getAttribute('data-blue'), '1');
      assert.equal(await page.locator('#first-hit').getAttribute('data-red'), '-1');
      assert.match(await page.locator('#first-hit').textContent(), /blue 1 s · red none/);
      assert.equal(await page.locator('#man-advantage').getAttribute('data-blue'), '3');
      assert.equal(await page.locator('#man-advantage').getAttribute('data-red'), '0');
      assert.match(await page.locator('#man-advantage').textContent(), /blue3 s/);
      assert.match(await page.locator('#man-advantage').textContent(), /red0 s/);
      assert.equal(await page.locator('#team-spread').getAttribute('data-points'), '0');
      assert.match(await page.locator('#team-spread').textContent(), /Both teams need two living players/);
      assert.equal(await page.locator('#team-pressure').getAttribute('data-points'), '4');
      assert.equal(await page.locator('#team-pressure').getAttribute('data-blue'), '7');
      assert.equal(await page.locator('#team-pressure').getAttribute('data-red'), '7');
      assert.match(await page.locator('#team-pressure .spread-head b').textContent(), /blue 7 · red 7 units/);
      assert.equal(await page.locator('#team-pressure svg polyline').count(), 2);
      assert.equal(await page.locator('#team-pressure svg').evaluate((node) => node.getBoundingClientRect().height > 40), true);
      assert.equal(await page.locator('#map-control').getAttribute('data-points'), '4');
      assert.equal(await page.locator('#map-control').getAttribute('data-blue'), '50');
      assert.equal(await page.locator('#map-control').getAttribute('data-red'), '50');
      assert.match(await page.locator('#map-control .spread-head b').textContent(), /blue 50% · red 50%/);
      assert.equal(await page.locator('#map-control svg polyline').count(), 2);
      assert.equal(await page.locator('#map-control details table tbody tr').count(), 4);
      assert.match(await page.locator('#map-control details table tbody tr').first().textContent(), /0 s\s*68\.8%\s*31\.2%/);
      assert.equal(await page.locator('#damage-lead').getAttribute('data-final'), '-110');
      assert.equal(await page.locator('#damage-lead').getAttribute('data-peak'), '-110');
      assert.equal(await page.locator('#damage-lead').getAttribute('data-points'), '4');
      assert.match(await page.locator('#damage-lead .spread-head b').textContent(), /red \+110 hp · peak red \+110 hp/);
      assert.equal(await page.locator('#damage-lead svg polyline.lead').count(), 1);
      assert.equal(await page.locator('#damage-lead svg line.zero').count(), 1);
      assert.equal(await page.locator('#damage-lead svg').evaluate((node) => node.getBoundingClientRect().height > 40), true);
      assert.equal(await page.locator('#team-health').getAttribute('data-red-final'), '100');
      assert.equal(await page.locator('#team-health svg polyline').count(), 2);
      assert.match(await page.locator('#team-health .health-head b').textContent(), /blue 45% · red 100%/);
      assert.equal(await page.locator('#team-health svg').evaluate((node) => node.getBoundingClientRect().height > 40), true);
      assert.equal(await page.locator('#alive-count').getAttribute('data-blue-start'), '2');
      assert.equal(await page.locator('#alive-count').getAttribute('data-red-start'), '1');
      assert.equal(await page.locator('#alive-count').getAttribute('data-blue-end'), '1');
      assert.equal(await page.locator('#alive-count').getAttribute('data-red-end'), '1');
      assert.equal(await page.locator('#alive-count').getAttribute('data-points'), '2');
      assert.equal(await page.locator('#alive-count').getAttribute('data-changes'), '2');
      assert.match(await page.locator('#alive-count .health-head b').textContent(), /blue 2 → 1 · red 1/);
      assert.equal(await page.locator('#alive-count svg polyline').count(), 2);
      assert.equal(await page.locator('#alive-count svg line.down').count(), 1);
      assert.equal(await page.locator('#alive-count details table tbody tr').count(), 2);
      assert.match(await page.locator('#alive-count details table tbody tr').last().textContent(), /3 s\s*1\s*1/);
      assert.equal(await page.locator('#alive-count svg').evaluate((node) => node.getBoundingClientRect().height > 40), true);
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
      await goto(`file://${spreadFile}`);
      assert.equal(await page.locator('#team-spread').getAttribute('data-points'), '2');
      assert.equal(await page.locator('#team-spread').getAttribute('data-blue'), '4');
      assert.equal(await page.locator('#team-spread').getAttribute('data-red'), '2');
      assert.match(await page.locator('#team-spread .spread-head b').textContent(), /blue 4 · red 2 units/);
      assert.equal(await page.locator('#team-spread svg polyline').count(), 2);
      assert.equal(await page.locator('#team-spread svg').evaluate((node) => node.getBoundingClientRect().height > 40), true);
      assert.equal(await page.locator('#alive-count').getAttribute('data-points'), '1');
      assert.match(await page.locator('#alive-count .health-head b').textContent(), /blue 2 · red 2/);
      assert.equal(await page.locator('#alive-count svg line.down').count(), 0);
      assert.equal(await page.locator('#team-pressure').getAttribute('data-points'), '2');
      assert.equal(await page.locator('#team-pressure').getAttribute('data-blue'), '2.4');
      assert.equal(await page.locator('#team-pressure').getAttribute('data-red'), '2.4');
      assert.match(await page.locator('#team-pressure .spread-head b').textContent(), /blue 2.4 · red 2.4 units/);
      assert.equal(await page.locator('#team-pressure svg polyline').count(), 2);
      assert.equal(await page.locator('#damage-lead').getAttribute('data-final'), '0');
      assert.match(await page.locator('#damage-lead').textContent(), /No damage in this trace/);
      assert.equal(await page.locator('#swing').getAttribute('data-hp'), '0');
      assert.equal(await page.locator('#swing-jump').count(), 0);
      assert.match(await page.locator('#swing').textContent(), /No damage in this trace/);
      assert.equal(await page.locator('#comebacks').getAttribute('data-total'), '0');
      assert.match(await page.locator('#comebacks .leadtime-head b').textContent(), /^none$/);
      assert.match(await page.locator('#comebacks').textContent(), /No damage in this trace/);
      if (process.env.REPLAY_NO_DAMAGE_SHOT) await page.screenshot({ path: process.env.REPLAY_NO_DAMAGE_SHOT, fullPage: true });

      // Movement and top zone cards: a trace where blue walks 5 units, red
      // steps 2 units, then both hold still.
      await page.setViewportSize({ width: 1440, height: 900 });
      await goto(`file://${moveFile}`);
      assert.equal(await page.locator('#movement').getAttribute('data-blue'), '5');
      assert.equal(await page.locator('#movement').getAttribute('data-red'), '2');
      assert.equal(await page.locator('#movement').getAttribute('data-blue-speed'), '3.3');
      assert.equal(await page.locator('#movement').getAttribute('data-red-speed'), '1.3');
      assert.equal(await page.locator('#movement').getAttribute('data-distance'), '5');
      assert.equal(await page.locator('#movement').getAttribute('data-side'), 'blue');
      assert.equal(await page.locator('#movement').getAttribute('data-slot'), '1');
      assert.equal(await page.locator('#movement').getAttribute('data-time'), '0.5');
      assert.equal(await page.locator('#movement').getAttribute('data-frame'), '1');
      assert.match(await page.locator('#movement .closest-head b').textContent(), /blue 5 · red 2 units/);
      assert.match(await page.locator('#movement .closest-note').textContent(),
        /Fastest step: blue 1 moved 5 units in 0\.5 s \(10 units\/s\) at 0\.5 s\./);
      assert.equal(await page.locator('#hot-zone').getAttribute('data-blue-zone'), 'I1');
      assert.equal(await page.locator('#hot-zone').getAttribute('data-blue-seconds'), '1');
      assert.equal(await page.locator('#hot-zone').getAttribute('data-red-zone'), 'P16');
      assert.equal(await page.locator('#hot-zone').getAttribute('data-red-seconds'), '1');
      assert.match(await page.locator('#hot-zone .closest-head b').textContent(), /blue I1 1 s · red P16 1 s/);
      await page.click('#move-jump');
      assert.equal(await page.locator('#frame').textContent(), 'Frame 2 / 4');
      assert.equal(await page.locator('#clock').textContent(), '0.5 s');
      await page.click('#doctor-open');
      assert.match(await page.locator('#doctor-move').textContent(), /ready: blue 5 units · red 2 units/);
      assert.match(await page.locator('#doctor-zone').textContent(), /ready: blue I1 1 s · red P16 1 s/);
      await page.click('#doctor-close');
      await page.setViewportSize({ width: 360, height: 800 });
      await goto(`file://${moveFile}`);
      assert.equal(await page.locator('#movement').isVisible(), true);
      assert.equal(await page.evaluate(() => document.querySelector('#movement').getBoundingClientRect().right <= window.innerWidth + 1), true,
        'the movement card stays inside a 360 px screen');
      assert.equal(await page.locator('#hot-zone').isVisible(), true);
      assert.equal(await page.evaluate(() => document.querySelector('#hot-zone').getBoundingClientRect().right <= window.innerWidth + 1), true,
        'the top zone card stays inside a 360 px screen');
      assert.equal(await page.locator('#move-jump').isVisible(), true);
      assert.equal(await page.evaluate(() => document.documentElement.scrollWidth > window.innerWidth), false,
        'the movement page fits a 360 px screen');
      await page.setViewportSize({ width: 1440, height: 900 });

      // A fight where the damage lead changes hands twice for blue and once
      // for red. This is the page the README captures use.
      await page.setViewportSize({ width: 1440, height: 900 });
      await goto(`file://${comebackFile}`);
      assert.equal(await page.locator('#comebacks').getAttribute('data-blue'), '2');
      assert.equal(await page.locator('#comebacks').getAttribute('data-red'), '1');
      assert.equal(await page.locator('#comebacks').getAttribute('data-total'), '3');
      assert.equal(await page.locator('#comebacks').getAttribute('data-first'), '2');
      assert.match(await page.locator('#comebacks .leadtime-head b').textContent(), /blue 2 · red 1/);
      assert.match(await page.locator('#comebacks .leadtime-note').textContent(),
        /Blue came back at 2 s and 4 s\. Red came back at 3 s\./);
      assert.equal(await page.locator('#comebacks .leadtime-head b')
        .evaluate((node) => node.getBoundingClientRect().width <= node.closest('.leadtime').clientWidth), true,
        'the comeback count stays inside its card');
      await page.click('#doctor-open');
      assert.match(await page.locator('#doctor-comebacks').textContent(), /ready: blue 2 · red 1/);
      await page.click('#doctor-close');
      if (process.env.REPLAY_COMEBACK_SHOT) await page.screenshot({ path: process.env.REPLAY_COMEBACK_SHOT, fullPage: true });
      await page.setViewportSize({ width: 390, height: 844 });
      await goto(`file://${comebackFile}`);
      assert.equal(await page.locator('#comebacks').isVisible(), true);
      if (process.env.REPLAY_COMEBACK_390_SHOT) await page.screenshot({ path: process.env.REPLAY_COMEBACK_390_SHOT, fullPage: true });
      await page.setViewportSize({ width: 360, height: 800 });
      await goto(`file://${comebackFile}`);
      assert.equal(await page.locator('#comebacks').isVisible(), true);
      assert.equal(await page.evaluate(() => document.querySelector('#comebacks').getBoundingClientRect().right <= window.innerWidth + 1), true,
        'the comeback card stays inside a 360 px screen');
      assert.equal(await page.evaluate(() => document.documentElement.scrollWidth > window.innerWidth), false,
        'the comeback page fits a 360 px screen');
      if (process.env.REPLAY_COMEBACK_360_SHOT) await page.screenshot({ path: process.env.REPLAY_COMEBACK_360_SHOT, fullPage: true });
      await page.setViewportSize({ width: 1440, height: 900 });
      await goto(`file://${file}`);
      await page.setViewportSize({ width: 390, height: 844 });
      assert.equal(await page.locator('#timeline button').count(), 2);
      assert.equal(await page.locator('#dps .dps-bars i').count(), 4);
      assert.equal(await page.locator('#damage-share .share-row').count(), 2);
      assert.equal(await page.locator('#damage-trade .trade-row').count(), 2);
            assert.equal(await page.locator('#team-pressure svg polyline').count(), 2);
      assert.equal(await page.locator('#health-control .control-strip i').count(), 4);

      assert.equal(await page.locator('#alive-count svg polyline').count(), 2);
      assert.equal(await page.locator('#alive-count details table tbody tr').count(), 2);
      assert.equal(await page.locator('#map-control svg polyline').count(), 2);
      assert.equal(await page.locator('#map-control details table tbody tr').count(), 4);
      assert.equal(await page.locator('#cells').isVisible(), true);
      if (process.env.REPLAY_NARROW_SHOT) await page.screenshot({ path: process.env.REPLAY_NARROW_SHOT, fullPage: true });
      await page.click('#cells');
      assert.match(await page.locator('#cells-count').textContent(), /^blue \d+ · red \d+ cells$/);
      if (process.env.REPLAY_NARROW_CELLS_SHOT) await page.screenshot({ path: process.env.REPLAY_NARROW_CELLS_SHOT, fullPage: true });
      assert.equal(await page.locator('#damage-lead svg polyline.lead').count(), 1);
      assert.equal(await page.evaluate(() => document.documentElement.scrollWidth > window.innerWidth), false,
        'the replay fits a 390 px screen');
      await page.setViewportSize({ width: 360, height: 800 });
      await goto(`file://${file}`);
      assert.equal(await page.evaluate(() => document.documentElement.scrollWidth > window.innerWidth), false,
        'the replay fits a 360 px screen');
      assert.equal(await page.locator('#health-control').isVisible(), true);
      assert.equal(await page.locator('#health-control .control-strip i').count(), 4);
      assert.equal(await page.locator('#swing').isVisible(), true);
      assert.equal(await page.locator('#swing-jump').isVisible(), true);
      assert.equal(await page.locator('#lead-time').isVisible(), true);
      assert.equal(await page.evaluate(() => document.querySelector('#lead-time').getBoundingClientRect().right <= window.innerWidth + 1), true,
        'the time in lead card stays inside a 360 px screen');
      assert.equal(await page.locator('#longest-lead').isVisible(), true);
      assert.equal(await page.evaluate(() => document.querySelector('#longest-lead').getBoundingClientRect().right <= window.innerWidth + 1), true,
        'the longest lead card stays inside a 360 px screen');
      assert.equal(await page.locator('#scoreboard').isVisible(), true);
      assert.equal(await page.evaluate(() => document.querySelector('#scoreboard').getBoundingClientRect().right <= window.innerWidth + 1), true,
        'the scoreboard stays inside a 360 px screen');
      assert.equal(await page.locator('#biggest-drop').isVisible(), true);
      assert.equal(await page.evaluate(() => document.querySelector('#biggest-drop').getBoundingClientRect().right <= window.innerWidth + 1), true,
        'the biggest drop card stays inside a 360 px screen');
      assert.equal(await page.locator('#drop-jump').isVisible(), true);
      assert.equal(await page.locator('#play').isVisible(), true);
      assert.equal(await page.locator('#doctor-open').isVisible(), true);
      if (process.env.REPLAY_360_SHOT) await page.screenshot({ path: process.env.REPLAY_360_SHOT, fullPage: true });
      if (process.env.REPLAY_CLI_HTML) {
        // The portable CLI writes the same page without any Windows code; open
        // its real output and check it draws the controls and the cards.
        await page.setViewportSize({ width: 1366, height: 768 });
        await goto(`file://${path.resolve(process.env.REPLAY_CLI_HTML)}`);
        assert.equal(await page.locator('h1').textContent(), 'Fight replay');
        assert.equal(await page.locator('#play').isVisible(), true);
        assert.equal(await page.locator('#timeline').isVisible(), true);
        assert.equal(await page.locator('#scoreboard').isVisible(), true);
        assert.equal(await page.evaluate(() => document.documentElement.scrollWidth > window.innerWidth), false,
          'the CLI replay page fits 1366 px');
      }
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
