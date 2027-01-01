// Build first: python3 scripts/build_web.py
// Run with Playwright installed: node --test scripts/test_web_settings.cjs
// The Settings page of the portal, generated and minified, with mocked APIs: every setting the
// firmware declares has a place, the page offers only the buttons of the reader, and it saves
// nothing but what was changed.
const { test } = require('node:test');
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { join } = require('node:path');
const { gunzipSync } = require('node:zlib');
const { chromium } = require('playwright');
const root = join(__dirname, '..');
const A4 = 'eego_a4';
const PLUS = 'metalio_eink4_plus';

function asset(name) {
  const header = readFileSync(join(root, 'src/network/html', name + '.generated.h'), 'utf8');
  return gunzipSync(Buffer.from(header.match(/0x[0-9a-f]{2}/gi).map(x => parseInt(x, 16))));
}

// Keys of SettingsList.cpp, without the ones the web API keeps to itself (isWebSettingAvailable).
function declaredSettings() {
  const source = readFileSync(join(root, 'src/SettingsList.cpp'), 'utf8').replace(/\/\/.*$/gm, '');
  const api = new Set(['hideClock', 'displayStatusBarTextSize', 'menuNavigation']);
  const keys = [...source.matchAll(/"(\w+)"/g)].map(m => m[1])
    .filter(key => !api.has(key) && !key.startsWith('statusBar') && key !== 'stablePageNumbers');
  assert.ok(keys.length > 100, `only ${keys.length} settings found in SettingsList.cpp`);
  return keys;
}

const TOGGLES = ['quickResumeSleepScreen', 'trackReadingStats', 'pwrBtnFootnoteBack'];
const VALUES = {
  frontlightScheduleStart: { value: 65535, min: 0, max: 65535, step: 1 },
  frontlightScheduleEnd: { value: 1439, min: 0, max: 65535, step: 1 },
  clockUtcOffsetQ: { value: 52, min: 0, max: 104, step: 1 },
  readingIdleTimeThresholdUnits: { value: 30, min: 3, max: 60, step: 1 },
  wordSpacing: { value: 6, min: 0, max: 8, step: 1 },
};
function mockSetting(key) {
  const base = { key, name: 'name of ' + key, category: 'Any' };
  if (VALUES[key]) return { ...base, type: 'value', ...VALUES[key] };
  if (TOGGLES.includes(key)) return { ...base, type: 'toggle', value: 0 };
  if (/^bo(User|Pass|Server|Cf)|^deviceName$|Folder$/.test(key) && key !== 'moveFinishedToReadFolder') {
    return { ...base, type: 'string', value: '' };
  }
  return { ...base, type: 'enum', value: 1, options: ['Zero', 'One', 'Two'] };
}

async function open(browser, device, keys, options = {}) {
  const page = await browser.newPage({ viewport: options.viewport || { width: 1280, height: 900 } });
  page.setDefaultTimeout(10000);
  const result = { page, errors: [], saved: [] };
  page.on('pageerror', error => result.errors.push(error.message));
  await page.route('http://reader.test/**', route => {
    const path = new URL(route.request().url()).pathname;
    if (path === '/settings') return route.fulfill({ contentType: 'text/html', body: asset('SettingsPageHtml') });
    if (path === '/style.css') return route.fulfill({ contentType: 'text/css', body: asset('StyleCss') });
    if (path === '/api/status') return route.fulfill({ json: { device, language: 'en' } });
    if (path === '/api/settings' && route.request().method() === 'POST') {
      result.saved.push(route.request().postDataJSON());
      return route.fulfill({ body: 'ok' });
    }
    if (path === '/api/settings') return route.fulfill({ json: keys.map(mockSetting) });
    if (path === '/api/status-bars') return route.fulfill({ status: 500, body: '' });
    if (path.startsWith('/api/')) return route.fulfill({ json: [] });
    return route.fulfill({ body: '', contentType: 'application/javascript' });
  });
  await page.goto('http://reader.test/settings' + (options.hash || ''));
  await page.waitForSelector('#setting-shortPwrBtn', { state: 'attached' });
  return result;
}

const shown = (page, key) => page.locator('#setting-' + key).count();

test('settings page of the portal', { timeout: 60000 }, async t => {
  const browser = await chromium.launch({ headless: true, executablePath: process.env.CHROMIUM_PATH });
  t.after(() => browser.close());
  const declared = declaredSettings();
  const shortPresses = ['confirmButtonShort', 'frontButtonLeftShort', 'frontButtonRightShort'];
  const plusOnly = ['longPressMenuAction', 'frontButtonLeftLong', 'frontButtonRightLong',
    'frontButtonOrientationAware', ...shortPresses];
  const all = [...new Set([...declared, ...shortPresses])];

  await t.test('every setting has one place on each reader', async () => {
    for (const device of [A4, PLUS]) {
      const { page, errors } = await open(browser, device, [...all, 'notPlacedYet']);
      for (const key of all) {
        const absent = key === 'longPressBackAction' || (device === A4 && plusOnly.includes(key));
        assert.equal(await shown(page, key), absent ? 0 : 1, `${key} on ${device}`);
      }
      // Only an unknown setting lands in the card of settings without a place.
      const stray = await page.locator('#settings-diagnostics .card').last().locator('.setting-row').evaluateAll(
        rows => rows.map(row => row.id.replace('row-setting-', '')));
      assert.deepEqual(stray, ['notPlacedYet'], `settings without a place in settings.js (${device})`);
      assert.deepEqual(errors, []);
      await page.close();
    }
  });

  await t.test('a short press the firmware does not offer is named, not editable', async () => {
    const { page } = await open(browser, PLUS, declared.filter(key => !shortPresses.includes(key)), { hash: '#controls' });
    for (const key of shortPresses) assert.equal(await shown(page, key), 0, key);
    assert.deepEqual(await page.locator('.fixed').allTextContents(), ['Reading menu', 'Previous page', 'Next page']);
    await page.close();
  });

  await t.test('only what was changed is sent, as the firmware stores it', async () => {
    const { page, saved, errors } = await open(browser, PLUS, all, { hash: '#controls' });
    const touched = await page.evaluate(() => allSettings.filter(s => getValue(s) !== undefined &&
      getValue(s) !== originalValues[s.key]).map(s => s.key));
    assert.deepEqual(touched, [], 'opening the page changes a value');
    await page.selectOption('#setting-sideButtonUpLong', '2');
    await page.click('#set-nav [data-section="display"]');
    await page.fill('#setting-frontlightScheduleStart', '21:30');
    await page.fill('#setting-frontlightScheduleEnd', '');
    await page.click('#set-nav [data-section="time"]');
    await page.selectOption('#setting-clockUtcOffsetQ', { label: 'UTC-3:30' });
    await page.click('#set-nav [data-section="stats"]');
    assert.equal(await page.inputValue('#setting-readingIdleTimeThresholdUnits'), '300');
    await page.fill('#setting-readingIdleTimeThresholdUnits', '120');
    await page.click('#saveBtn');
    await page.waitForFunction(() => document.getElementById('message').textContent !== '');
    assert.deepEqual(saved, [{ sideButtonUpLong: 2, frontlightScheduleStart: 1290, frontlightScheduleEnd: 65535,
      clockUtcOffsetQ: 34, readingIdleTimeThresholdUnits: 12 }]);
    assert.deepEqual(errors, []);
    await page.close();
  });

  await t.test('a small screen picks the section in a list and never scrolls sideways', async () => {
    const { page } = await open(browser, PLUS, all, { viewport: { width: 320, height: 568 } });
    for (const section of await page.locator('#set-select option').evaluateAll(list => list.map(o => o.value))) {
      await page.selectOption('#set-select', section);
      assert.equal(await page.locator('.set-section:visible').count(), 1, section);
      const width = await page.evaluate(() => document.documentElement.scrollWidth);
      assert.ok(width <= 320, `${section} is ${width} px wide`);
    }
    await page.close();
  });

  await t.test('every name the page adds has its French text', () => {
    const source = readFileSync(join(root, 'web/pages/settings.js'), 'utf8');
    const french = JSON.parse(readFileSync(join(root, 'web/i18n/fr.json'), 'utf8'));
    const part = source.slice(source.indexOf('const LAYOUT'), source.indexOf('function showSection'));
    const names = [...part.matchAll(/'([A-Z][A-Za-z+,.:\- ]+)'/g)].map(m => m[1])
      .filter(name => !/^(Top|Middle|Bottom)(Left|Center|Right)$/.test(name));
    assert.ok(names.length > 50);
    assert.deepEqual(names.filter(name => !(name in french)), []);
  });
});
