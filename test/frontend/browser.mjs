/** @file browser.mjs
 *  @brief Verify projector/mobile layout and backend-driven monitoring states in a browser.
 *  @details Local fixtures exercise unknown readings, disconnection, alert retention and previews.
 */
import assert from 'node:assert/strict';
import {mkdir} from 'node:fs/promises';
import {fileURLToPath} from 'node:url';
const {chromium} = await import(process.env.PLAYWRIGHT_MODULE || new URL('../../frontend/node_modules/playwright/index.mjs', import.meta.url).href);
const base = process.env.BASE_URL || 'http://127.0.0.1:8000';
const screenshots = process.env.SCREENSHOT_DIR || fileURLToPath(new URL('../../frontend/screenshots/', import.meta.url));
await mkdir(screenshots, {recursive: true});
const browser = await chromium.launch({headless: true});
const context = await browser.newContext({viewport: {width: 1366, height: 768}, reducedMotion: 'reduce'});
const page = await context.newPage();
const errors = [];
const externalRequests = [];
page.on('pageerror', error => errors.push(error.message));
page.on('request', request => { if (!request.url().startsWith(base)) externalRequests.push(request.url()); });
let assertions = 0;
const check = (condition, message) => { assert.ok(condition, message); assertions++; };

async function load(scenario = 'happy') {
  await page.goto(`${base}/?scenario=${scenario}`);
  if (!['disconnected', 'malformed'].includes(scenario)) await page.waitForFunction(() => document.querySelector('#connection-label').textContent.includes('Simulación conectada'));
}
async function scenario(id) {
  await page.click('#demo-button');
  await page.selectOption('#scenario-select', id);
  await page.click('#apply-scenario');
  if (!['disconnected', 'malformed'].includes(id)) await page.waitForFunction(() => document.querySelector('#connection-label').textContent.includes('Simulación conectada'));
  else await page.waitForSelector('#connection-notice:not([hidden])');
}
async function text(selector) { return page.locator(selector).textContent(); }

try {
  await load();
  check(await text('#page-title') === 'Tu planta, en tiempo real.', 'Approved main heading');
  check(await text('.brand small') === 'Monitorización inteligente.', 'Approved logo subtitle');
  check(await text('#preview-title') === 'Dale personalidad a tu planta.', 'Approved preview heading');
  check(await text('.site-footer > span') === 'TErraBuddy · Monitorización inteligente de plantas.', 'Approved footer text');
  check(await page.locator('.botanical-caption, .page-heading .eyebrow').count() === 0, 'Decorative copy removed');
  check(await page.locator('#state-badge').isHidden(), 'Connected state has one message, not a duplicate badge');
  check(await page.locator('#state-description').isHidden(), 'Happy state has no filler subtitle');
  check(await page.locator('#metric-temperature .measurement-detail').isHidden() && await page.locator('#metric-light .measurement-detail').isHidden(), 'Measurement filler removed');
  for (const [width, height] of [[1366, 768], [1920, 1080]]) {
    await page.setViewportSize({width, height});
    const sizes = await page.evaluate(() => ({width: document.documentElement.scrollWidth, viewport: innerWidth, dailyBottom: document.querySelector('.daily-strip').getBoundingClientRect().bottom, cards: [...document.querySelectorAll('.measurement-card')].map(e => e.getBoundingClientRect().bottom)}));
    check(sizes.width <= sizes.viewport, `No horizontal overflow at ${width}`);
    check(sizes.dailyBottom <= height, `Main composition fits at ${width}`);
    check(sizes.cards.every(bottom => bottom < height), `All measurements visible at ${width}`);
    const type = await page.locator('.measurement-value').first().evaluate(e => ({value: parseFloat(getComputedStyle(e).fontSize), unit: parseFloat(getComputedStyle(e.querySelector('small')).fontSize)}));
    const previousSize = width === 1366 ? 38 : 52;
    check(type.value / previousSize >= 1.18 && type.value / previousSize <= 1.25, `Values approximately 20% larger at ${width}`);
    check(type.unit >= (width === 1366 ? 22 : 26), `Prominent units at ${width}`);
    await page.screenshot({path: `${screenshots}/my-plant-${width}x${height}.png`, fullPage: true});
  }
  await page.setViewportSize({width: 1366, height: 768});
  const states = ['HAPPY', 'THIRSTY', 'OVERWATERED', 'HOT', 'COLD', 'LOW_LIGHT', 'EXCESS_LIGHT', 'SLEEPING', 'UNKNOWN'];
  const messages = ['¡Estoy genial!', 'Tengo sed', 'Demasiada agua', 'Tengo calor', 'Tengo frío', 'Necesito más luz', 'Demasiada luz', 'Zzz...', 'Estado indeterminado'];
  for (const state of states) {
    await scenario(state.toLowerCase());
    await page.waitForFunction(expected => document.querySelector('#plant-face').dataset.state === expected, state);
    check(await page.locator('#plant-face').getAttribute('data-state') === state, `API state ${state} is rendered`);
    check(await page.locator('#metric-air_humidity').getAttribute('data-level') === 'NEUTRAL', `Air humidity remains neutral in ${state}`);
    check(await text('#state-message') === (state === 'UNKNOWN' ? 'Evaluando el entorno.' : messages[states.indexOf(state)]), `Approved monitoring message for ${state}`);
    if (state === 'THIRSTY') await page.screenshot({path: `${screenshots}/thirsty-1366x768.png`, fullPage: true});
  }
  check((await text('#state-description')).includes('día completo'), 'Missing history is not labelled sensor failure');
  await page.route('**/api/v1/monitoring', async route => {
    const response = await route.fetch();
    const data = await response.json();
    data.plant.coverage_reasons = [];
    await route.fulfill({response, json: data});
  });
  await scenario('unknown');
  check(await text('#state-message') === 'Estado indeterminado', 'Unspecified cause does not invent an explanation');
  check(await page.locator('#state-description').isHidden(), 'Unspecified unknown has no fabricated detail');
  await page.unroute('**/api/v1/monitoring');
  await scenario('low_instant');
  check((await text('#metric-light .severity-label')).includes('Ver exposición diaria'), 'Instantaneous low light remains unquantified');
  check(await page.locator('#plant-face').getAttribute('data-state') === 'HAPPY', 'No browser-created low-light state');
  await scenario('unavailable');
  check((await text('#metric-temperature .measurement-digits')) === '—', 'Unavailable measurement is not zero');
  check(await text('#state-message') === 'Datos insuficientes.', 'Approved sensor-error message');
  await scenario('stale');
  check((await text('#metric-soil_moisture .severity-label')).includes('Lectura antigua'), 'Stale measurement explicit');
  check(await text('#state-message') === 'Esperando nuevas mediciones.', 'Approved stale-data message');
  check((await text('#metric-soil_moisture .measurement-detail')).includes('no resuelta'), 'Missing data preserves active alert in its measurement panel');
  await scenario('no_clock');
  check((await text('#daily-summary')).includes('UTC'), 'Missing clock is explicit');
  check((await text('#daily-current')) === '—', 'Unavailable light integral is not zero');
  await scenario('waiting');
  check((await text('#metric-soil_moisture .severity-label')).includes('Primera lectura'), 'Initial acquisition explicit');
  check(await text('#state-message') === 'Recopilando datos.', 'Approved acquisition message');
  await scenario('pending');
  check(await page.locator('#plant-face').getAttribute('data-state') === 'HAPPY', 'Pending candidate does not change expression');
  check(await page.locator('#metric-temperature').getAttribute('data-level') === 'MILD', 'Backend mild level displayed');
  await scenario('thirsty');
  await scenario('disconnected');
  check((await text('#metric-soil_moisture .measurement-digits')) === '—', 'Disconnected values suppressed');
  check((await text('#metric-soil_moisture .measurement-detail')).includes('Última alerta activa'), 'Disconnected alerts retained in their measurement panel');
  check((await text('#state-badge')).includes('Último estado'), 'Stale expression labelled');
  check(await text('#state-message') === 'Sin conexión', 'Disconnection remains separate from UNKNOWN');
  await page.screenshot({path: `${screenshots}/disconnected-1366x768.png`, fullPage: true});
  await scenario('happy');
  check((await text('#metric-temperature .measurement-digits')) === '22,4', 'Successful reconnect restores readings');
  await scenario('malformed');
  check((await text('#connection-notice')) === 'Sin conexión, revisa los ajustes y la conectividad de la red', 'Malformed response rejected with current connection notice');
  check((await text('#metric-temperature .measurement-digits')) === '—', 'Malformed response does not present previous readings as current');
  await scenario('happy');

  await page.route('**/api/v1/monitoring', route => route.abort('failed'));
  await page.waitForSelector('#connection-notice:not([hidden])', {timeout: 10000});
  check((await text('#connection-label')).includes('Sin conexión'), 'Real transport failure handled');
  await page.unroute('**/api/v1/monitoring');
  await page.waitForFunction(() => document.querySelector('#connection-label').textContent.includes('Simulación conectada'), {timeout: 20000});

  const liveState = await page.locator('#plant-face').getAttribute('data-state');
  await page.click('a[href="#personalise"]');
  for (const state of states) {
    await page.click(`[data-preview-state="${state}"]`);
    check(await page.locator('#preview-face').getAttribute('data-state') === state, `Shared SVG preview ${state}`);
    check(await page.locator('#preview-face use').getAttribute('href') === `assets/icons.svg#face-${state.toLowerCase().replaceAll('_', '-')}`, `Shared expression symbol for ${state}`);
    check(await text('#preview-message') === messages[states.indexOf(state)], `Approved preview message for ${state}`);
    check(await page.locator('#plant-face').getAttribute('data-state') === liveState, 'Preview leaves monitoring state unchanged');
  }
  await page.click('[data-preview-state="SLEEPING"]');
  check((await text('#preview-description')).includes('La monitorización continúa'), 'Sleeping preview uses current nighttime message');
  await page.screenshot({path: `${screenshots}/animation-preview-1366x768.png`, fullPage: true});
  check(await page.locator('#preview-face').evaluate(e => getComputedStyle(e).animationName) === 'none', 'Reduced motion respected');
  await page.click('a[href="#plant"]');
  await page.click('#water-button');
  check((await text('#watering-dialog')).includes('Antes de regar'), 'Watering shows its educational confirmation');
  check(await page.evaluate(() => localStorage.getItem('terrabuddy.last-watering.v1')) === null, 'Opening confirmation does not register watering');
  await page.keyboard.press('Escape');
  check(await page.locator('#watering-dialog').evaluate(e => !e.open), 'Dialog closes with keyboard');
  check(await page.evaluate(() => document.activeElement.id === 'water-button'), 'Dialog focus returns to trigger');
  await page.click('#water-button');
  await page.click('#confirm-watering');
  check(await text('#watering-last') === 'Regada hoy', 'Confirmation registers watering locally');
  check(await page.locator('#plant-face').getAttribute('data-state') === liveState, 'Watering does not alter GPSAM state');
  await page.click('a[href="#species"]');
  await page.locator('.species-card').first().waitFor();
  check(await page.locator('.species-card').count() === 10, 'Catalogue presents all ten built-in profiles');
  await page.click('a[href="#settings"]');
  check((await text('#settings-ssid')).includes('Modo simulación'), 'Settings identify mock data');
  await page.click('a[href="#plant"]');
  for (const [width, height] of [[390, 844], [320, 740]]) {
    await page.setViewportSize({width, height});
    check(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), `Mobile no horizontal overflow at ${width}`);
    await page.screenshot({path: `${screenshots}/my-plant-${width}x${height}.png`, fullPage: true});
    await scenario('excess_light');
    const unitFits = await page.locator('#metric-light').evaluate(card => {
      const unit = card.querySelector('.measurement-value small').getBoundingClientRect();
      const digits = card.querySelector('.measurement-digits').getBoundingClientRect();
      const bounds = card.getBoundingClientRect();
      return unit.right <= bounds.right && unit.left >= bounds.left && digits.right <= bounds.right;
    });
    check(unitFits, `Long light value and unit fit at ${width}`);
    check(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), `Warning state has no mobile overflow at ${width}`);
    await scenario('happy');
  }

  await load('disconnected');
  await page.waitForSelector('#connection-notice:not([hidden])');
  check((await text('#last-update')).includes('Todavía no'), 'Cold-start failure does not fabricate last update');
  await page.route('**/api/v1/device', route => route.abort('failed'));
  await load('happy');
  check(await page.locator('#demo-button').isVisible(), 'Snapshot labels mock data even if discovery fails');
  check(await page.locator('#demo-button').isDisabled(), 'Unavailable scenario discovery does not expose a broken picker');
  await page.unroute('**/api/v1/device');
  await page.emulateMedia({reducedMotion: 'no-preference'});
  check(await page.locator('#plant-face use').getAttribute('href') === 'assets/icons.svg#face-happy', 'Normal motion retains the shared authoritative expression');
  check(errors.length === 0, `No uncaught browser errors: ${errors.join('; ')}`);
  check(externalRequests.length === 0, 'No external resource requests');
  console.log(JSON.stringify({assertions, uncaughtErrors: errors, externalRequests, screenshots}, null, 2));
} finally {
  await browser.close();
}
