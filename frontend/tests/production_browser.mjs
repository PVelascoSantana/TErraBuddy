// Host-generated production serializer output, injected only by this test harness.
// This does NOT claim an ESP32/network/hardware test or add a runtime fallback.
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
const {chromium} = await import(process.env.PLAYWRIGHT_MODULE || 'playwright');
if (!process.env.EMBEDDED_CASES_OUT) throw new Error('Generate C++ cases with test_embedded.py and set EMBEDDED_CASES_OUT');
const cases = JSON.parse(await readFile(process.env.EMBEDDED_CASES_OUT, 'utf8'));
const byName = Object.fromEntries(cases.map(item => [item.case, item]));
const base = process.env.BASE_URL || 'http://127.0.0.1:8000';
const browser = await chromium.launch();
const page = await browser.newPage({viewport: {width: 1366, height: 768}, reducedMotion: 'reduce'});
const errors = [], devRequests = [], mutations = [];
page.on('pageerror', error => errors.push(error.message));
page.on('request', request => {
  if (request.url().includes('/dev/')) devRequests.push(request.url());
  if (request.method() !== 'GET') mutations.push(request.url());
});
let current = byName.happy, fail = false, sequence = 1, checks = 0;
function check(condition, message) { assert.ok(condition, message); checks++; }
await page.route('**/api/v1/device', route => route.fulfill({json: current.device}));
await page.route('**/api/v1/monitoring', route => fail
  ? route.fulfill({status: 503, json: {error: {code: 'SNAPSHOT_STALE', retryable: true}}})
  : route.fulfill({json: {...current.monitoring, sequence: sequence++}}));
async function select(name) {
  current = byName[name];
  const before = sequence;
  await page.evaluate(() => window.dispatchEvent(new Event('online')));
  await page.waitForResponse(response => response.url().endsWith('/api/v1/monitoring'));
  await page.waitForFunction(() => document.querySelector('#connection-label').textContent.trim() === 'Conectado');
  check(sequence > before, `Read-only refresh for ${name}`);
}
try {
  await page.goto(`${base}/?scenario=thirsty`);
  await page.waitForFunction(() => document.querySelector('#connection-label').textContent.trim() === 'Conectado');
  for (const item of cases) {
    check(await page.evaluate(async snapshot => {
      const {validateSnapshot} = await import('/js/api.js');
      return validateSnapshot(snapshot).source === 'DEVICE';
    }, item.monitoring), `Real C++ serializer matches browser contract: ${item.case}`);
  }
  check(await page.locator('#demo-button').isHidden(), 'Production hides mock picker');
  check(await page.locator('#plant-face').getAttribute('data-state') === 'HAPPY', 'Mock query parameter ignored in production');
  check((await page.locator('#state-description').textContent()).includes('OLED en modo diagnóstico'), 'Diagnostic OLED explicitly reported');
  await page.click('a[href="#settings"]');
  check(await page.locator('#data-origin').textContent() === 'ESP32 · datos reales', 'Real source identified');
  check((await page.locator('#display-status').textContent()).includes('Diagnóstico'), 'Settings use API display availability');
  await page.click('a[href="#plant"]');
  for (const [name, message] of [['history', 'Evaluando el entorno.'], ['invalid', 'Datos insuficientes.'], ['stale', 'Esperando nuevas mediciones.'], ['waiting', 'Recopilando datos.']]) {
    await select(name);
    await page.waitForFunction(expected => document.querySelector('#state-message').textContent === expected, message);
    check(await page.locator('#state-message').textContent() === message, `Backend coverage reason: ${name}`);
  }
  await select('zero_soil');
  check(await page.locator('#metric-soil_moisture .measurement-digits').textContent() === '0', 'Valid zero soil reading is retained');
  check(await page.locator('#metric-soil_moisture').getAttribute('data-level') === 'CRITICAL', 'Actual backend critical risk displayed');
  fail = true;
  await page.evaluate(() => window.dispatchEvent(new Event('online')));
  await page.waitForSelector('#connection-notice:not([hidden])');
  check(await page.locator('#metric-soil_moisture .measurement-digits').textContent() === '—', 'Stale publication never shown as live');
  check((await page.locator('#alerts-list').textContent()).includes('Conservada'), 'Production outage preserves known alerts');
  check(await page.locator('#demo-button').isHidden(), 'No simulated fallback on production outage');
  fail = false;await select('happy');
  await page.click('a[href="#personalise"]');
  await page.click('[data-preview-state="SLEEPING"]');
  check(await page.locator('#plant-face').getAttribute('data-state') === 'HAPPY', 'Local preview does not alter device state');
  check(devRequests.length === 0, 'No development API requests in production');
  check(mutations.length === 0, 'No mutation requests');
  check(errors.length === 0, `No browser errors: ${errors.join('; ')}`);
  console.log(JSON.stringify({checks, cppCases: cases.length, errors, devRequests, mutations}, null, 2));
} finally { await browser.close(); }
