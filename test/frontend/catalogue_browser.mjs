/** @file catalogue_browser.mjs
 *  @brief Exercise catalogue, custom profiles and watering using the production-shaped mock.
 *  @details Checks context isolation, botanical illustrations and confirmation flows in the DOM.
 */
import assert from 'node:assert/strict';
const {chromium} = await import(process.env.PLAYWRIGHT_MODULE || new URL('../../frontend/node_modules/playwright/index.mjs', import.meta.url).href);
const base = process.env.BASE_URL || 'http://127.0.0.1:8000';
const browser = await chromium.launch();
const page = await browser.newPage({viewport: {width: 1366, height: 768}, reducedMotion: 'reduce'});
const failures = [];
page.on('pageerror', error => failures.push(error.message));
let checks = 0;
function check(value, label) { assert.ok(value, label); checks++; }
const text = selector => page.locator(selector).textContent();
async function connected() { await page.waitForFunction(() => document.querySelector('#connection-label').textContent.includes('Simulación conectada')); }
async function selectionConfirmation() {
  await page.waitForSelector('#context-dialog[open]');
  await page.click('#confirm-context');
}
try {
  await page.goto(base);
  await page.evaluate(async () => {
    const reset = await fetch('/dev/reset', {method: 'POST', headers: {'Content-Type': 'application/json'}, body: '{}'});
    if (!reset.ok) throw new Error('Mock reset failed');
  });
  await page.reload();
  await connected();
  check(await page.locator('#care-section').isVisible(), 'Active species care appears only on main page');
  check(await page.locator('#care-items .care-item').count() === 5, 'Available placement, watering, light, environment and toxicity');
  check((await text('#care-items')).includes('No es tóxico para perros ni gatos.'), 'Care information comes from the Boston fern source');
  check(await page.locator('#care-section').evaluate(el => el === el.parentElement.lastElementChild), 'Care sits immediately before the main-page footer boundary');
  check(await page.locator('#watering-last').evaluate(el => parseFloat(getComputedStyle(el).fontSize)) >= 14, 'Last watering is readable at projector size');
  check(await text('#watering-last') === 'Sin registro de riego', 'No watering before confirmation');
  await page.click('#water-button');
  check(await text('#watering-title') === 'Antes de regar', 'Educational modal heading');
  check((await text('#watering-dialog')).includes('Si la humedad excesiva persiste'), 'Educational content');
  await page.click('#cancel-watering');
  check(await text('#watering-last') === 'Sin registro de riego', 'Cancel leaves no record');
  await page.click('#water-button');
  await page.click('#confirm-watering');
  check(await text('#watering-last') === 'Regada hoy', 'Confirmation saves browser timestamp');
  check(await page.evaluate(() => localStorage.length) === 1, 'Watering is browser-only');
  await page.reload();await connected();
  check(await text('#watering-last') === 'Regada hoy', 'Record survives browser reload');
  for (const [days, phrase] of [[1, 'Regada hace 1 día'], [3, 'Regada hace 3 días']]) {
    await page.evaluate(days => {
      const key = 'terrabuddy.last-watering.v1';
      const saved = JSON.parse(localStorage.getItem(key));
      const now = new Date();
      saved.timestamp = new Date(now.getFullYear(), now.getMonth(), now.getDate() - days, 12).getTime();
      localStorage.setItem(key, JSON.stringify(saved));
      window.dispatchEvent(new Event('online'));
    }, days);
    await page.waitForFunction(phrase => document.querySelector('#watering-last').textContent === phrase, phrase);
    check(await text('#watering-last') === phrase, `Calendar days ${days}`);
  }
  async function scenario(value) {
    await page.click('#demo-button');
    await page.selectOption('#scenario-select', value);
    await page.click('#apply-scenario');
    if (value !== 'disconnected') await connected();
    else await page.locator('#connection-notice:not([hidden])').waitFor();
  }
  await scenario('thirsty');
  check((await text('#metric-soil_moisture')).includes('El suelo necesita atención'), 'Alert belongs to soil panel');
  check(!(await text('#metric-soil_moisture')).includes('Aviso activo del backend'), 'No generic alert text');
  await page.click('#water-button');await page.click('#confirm-watering');
  check((await text('#metric-soil_moisture')).includes('El suelo necesita atención'), 'Watering does not suppress environmental alert');
  await scenario('stale');
  check((await text('#metric-soil_moisture')).includes('no resuelta'), 'Missing data retains active soil alert');
  await scenario('disconnected');
  check(await text('#connection-notice') === 'Sin conexión, revisa los ajustes y la conectividad de la red', 'Exact disconnection copy');
  await scenario('happy');
  await page.click('a[href="#settings"]');
  await page.locator('#species-status').waitFor({state: 'hidden'});
  check(!(await text('#settings-view')).includes('Diagnóstico'), 'No visible OLED diagnostic-mode reference');
  await page.click('a[href="#plant"]');

  let busyReads = 0;
  await page.route('**/api/v1/profiles', route => {
    if (++busyReads <= 2) return route.fulfill({status: 503, json: {error: {code: 'FILESYSTEM_BUSY'}}});
    return route.continue();
  });
  await page.click('a[href="#species"]');
  check(await page.locator('#care-section').isHidden(), 'Care does not appear on the species page');
  await page.locator('#species-status:not([hidden])').waitFor();
  check((await text('#species-status')).includes('ocupado'), 'Busy filesystem is not presented as a missing profile');
  await page.click('a[href="#settings"]');
  check(await page.locator('#species-status').isHidden(), 'View-specific errors clear on navigation');
  await page.click('a[href="#species"]');
  await page.unroute('**/api/v1/profiles');
  await page.locator('.species-card').first().waitFor();
  check(await page.locator('#species-status').isHidden(), 'Successful catalogue read clears stale error');
  check(await page.locator('.species-card').count() === 10, 'Ten species from built-in API');
  check(await page.locator('.species-card.active').count() === 1, 'Current species labelled');
  check(await page.locator('#species-search').count() === 0, 'No catalogue search bar');
  check(await page.locator('.species-card .species-art').count() === 10, 'All catalogue cards reuse a botanical illustration');
  for (const slug of ['aloe','boston_fern','jade','monstera','peace_lily','philodendron','pothos','rubber_plant','snake_plant','spider_plant']) {
    const art = await page.locator(`[data-species="${slug}"] .species-art use`).getAttribute('href');
    check(art === `assets/icons.svg#botanical-${slug}`, `Catalogue illustration for ${slug}`);
  }
  await page.click('[data-species="aloe"]');
  await page.waitForSelector('#profile-dialog[open]');
  check(!(await text('#profile-requirements')).includes('?'), 'Unknown boundaries never display question marks');
  check((await text('.range-legend')).includes('Límite no definido'), 'Shared legend explains open bounds');
  check(await page.locator('#profile-illustration use').getAttribute('href') === 'assets/icons.svg#botanical-aloe', 'Detail matches Aloe illustration');
  check((await text('#profile-dialog')).includes('Aloe vera'), 'Detail includes species identity');
  check(await page.locator('.range-legend span').count() === 3, 'Shared range colour legend');
  check(!(await text('#profile-requirements')).includes('Intervalo óptimo del perfil (provisional)'), 'No repeated provisional captions');
  check(await page.locator('#profile-requirements .range-edge').count() > 0, 'Unknown critical boundaries have neutral placeholders');
  check(await page.locator('.range-card').count() === 4, 'Four illustrated environmental cards');
  check((await text('#profile-requirements')).includes('°C'), 'Optimal ranges and units');
  check(!(await page.locator('#profile-technical').evaluate(el => el.open)), 'Technical details collapsed by default');
  await page.click('#profile-technical summary');
  check((await text('#profile-technical-content')).includes('Tolerancias temporales'), 'Complete technical thresholds remain available');
  await page.click('#select-profile');
  await selectionConfirmation();
  await page.waitForFunction(() => document.querySelector('#species-name').textContent === 'Aloe vera');
  check((await text('#care-title')) === 'Cuidados de Aloe vera', 'Main care follows selected species');
  check((await text('#care-items')).includes('Tóxica para perros y gatos.'), 'Species-specific toxicity is shown');
  check(await page.locator('#plant-species-illustration use').getAttribute('href') === 'assets/icons.svg#botanical-aloe', 'Main illustration matches Aloe');
  check(await page.locator('#plant-illustration').isHidden(), 'Fern is hidden for Aloe');
  check(await text('#watering-last') === 'Sin registro de riego', 'Context change clears watering');
  check(await page.evaluate(() => localStorage.length) === 0, 'Previous context record removed');
  check(await page.locator('#plant-face').getAttribute('data-state') === 'UNKNOWN', 'Hot reset waits for new evidence');

  await page.click('a[href="#personalise"]');
  await page.click('[data-preview-state="HOT"]');
  check(await page.locator('#plant-face').getAttribute('data-state') === 'UNKNOWN', 'Preview does not change monitoring');
  const expression = await page.locator('#plant-face use').getAttribute('href');
  await page.fill('#preference-name', 'Lola');
  check(await page.locator('#preference-pack').count() === 0, 'Shared OLED expression system has no obsolete pack selector');
  await page.click('#save-preferences');
  await page.waitForFunction(() => document.querySelector('#preferences-status').textContent.includes('Personalización aplicada'));
  await page.waitForFunction(() => document.querySelector('#plant-name').textContent === 'Lola');
  check(await page.locator('#plant-face use').getAttribute('href') === expression, 'Naming leaves the shared authoritative expression unchanged');
  check(await page.locator('#plant-face').getAttribute('data-state') === 'UNKNOWN', 'Personalisation does not reset state');
  await page.click('a[href="#plant"]');
  await page.click('#water-button');await page.click('#confirm-watering');
  await page.click('a[href="#personalise"]');
  await page.fill('#preference-name', 'Lola 2');await page.click('#save-preferences');
  await page.waitForFunction(() => document.querySelector('#plant-name').textContent === 'Lola 2');
  check(await text('#watering-last') === 'Regada hoy', 'Personalisation preserves watering');

  await page.click('a[href="#species"]');
  await page.click('#create-custom');
  check(await page.locator('[name="custom-workflow"][value="template"]').isChecked(), 'Template recommended by default');
  check(!(await page.locator('#custom-advanced').evaluate(el => el.open)), 'Advanced thresholds collapsed by default');
  await page.selectOption('#custom-base', 'boston_fern');
  await page.click('#custom-advanced summary');
  check(Number(await page.locator('[data-path="persistence.soil_moisture.critical_min"]').inputValue()) === 0.25, 'Inherited 900 seconds shown as 0.25 hours');
  await page.fill('#custom-name', 'Mi planta temporal');
  await page.fill('[data-path="temperature.optimal_max"]', '100');
  await page.click('#activate-custom');
  check(await page.locator('#custom-form [aria-invalid="true"]').count() > 0, 'Field-specific ordering error');
  check(await page.locator('#custom-dialog').evaluate(dialog => dialog.open), 'Invalid ordering keeps form open');
  check(await text('#species-name') === 'Aloe vera', 'Invalid custom request preserves active context');
  await page.fill('[data-path="temperature.optimal_max"]', '26');
  await page.fill('[data-path="persistence.soil_moisture.critical_min"]', '0.5');
  await page.click('#activate-custom');
  await selectionConfirmation();
  await page.waitForFunction(() => document.querySelector('#species-name').textContent === 'Mi planta temporal');
  await page.waitForFunction(() => location.hash === '#plant' && !document.querySelector('#plant-view').hidden);
  check(await page.locator('#care-section').isHidden(), 'Unknown custom profile has no invented care');
  check((await text('#active-profile-label')).includes('Perfil activo: Mi planta temporal · personalizado') && await page.evaluate(async () => (await (await fetch('/api/v1/monitoring')).json()).profile.provisional), 'Custom profile active and provisional in the authoritative snapshot');
  check(await page.locator('#plant-species-illustration use').getAttribute('href') === 'assets/icons.svg#botanical-custom', 'Dedicated custom illustration');
  check(await page.locator('#plant-species-illustration').isVisible(), 'Custom botanical illustration remains visible');
  check(await text('#watering-last') === 'Sin registro de riego', 'Custom context clears watering');
  await page.click('a[href="#species"]');
  await page.click('#active-profile-label button');
  check((await text('#profile-requirements')).includes('26'), 'Custom thresholds retrievable');
  check(await page.evaluate(async () => (await (await fetch('/api/v1/profiles/custom')).json()).persistence.soil_moisture.critical_min.value) === 1800, 'Half an hour submitted as exactly 1800 seconds');
  await page.click('#profile-dialog [data-management-close]');
  await page.click('#create-custom');
  await page.check('[name="custom-workflow"][value="manual"]');
  check(await page.locator('#custom-template-choice').isHidden(), 'Manual workflow does not inherit thresholds');
  await page.fill('#custom-name', 'Manual');
  await page.click('#activate-custom');
  await selectionConfirmation();
  await page.waitForFunction(() => document.querySelector('#species-name').textContent === 'Manual');
  await page.waitForFunction(() => location.hash === '#plant' && !document.querySelector('#plant-view').hidden);
  check(await page.locator('#plant-species-illustration use').getAttribute('href') === 'assets/icons.svg#botanical-custom' && await page.locator('#plant-species-illustration').isVisible(), 'Manual profile uses its own visible SVG symbol');
  await page.click('a[href="#species"]');
  await page.click('#active-profile-label button');
  check((await text('#profile-requirements')).includes('Rango óptimo sin datos'), 'Unknown thresholds explicit');
  check(await page.locator('#profile-requirements .range-empty').count() === 4, 'Unknown optimal ranges have neutral diagrams');
  await page.click('#profile-dialog [data-management-close]');

  await page.click('[data-species="jade"]');
  await page.click('#select-profile');
  await selectionConfirmation();
  await page.waitForFunction(() => document.querySelector('#species-name').textContent === 'Jade');
  await page.waitForFunction(() => location.hash === '#plant' && !document.querySelector('#plant-view').hidden);
  check((await text('#care-title')) === 'Cuidados de Jade', 'Care updates after replacing a custom profile');
  check(await page.locator('#plant-species-illustration use').getAttribute('href') === 'assets/icons.svg#botanical-jade', 'Predefined profile uses its corresponding illustration');
  check(await page.locator('#plant-species-illustration').isVisible(), 'Jade botanical illustration is visible');
  for (const [width, height] of [[1366, 768], [1920, 1080], [390, 844], [320, 740]]) {
    await page.setViewportSize({width, height});
    const layout = await page.evaluate(() => ({scroll: document.documentElement.scrollWidth, viewport: innerWidth, band: document.querySelector('.daily-strip').getBoundingClientRect().bottom}));
    check(layout.scroll <= layout.viewport, `No horizontal overflow at ${width}`);
    if (width >= 1366) check(layout.band <= height, `Main monitoring band visible at ${width}`);
    check(await page.locator('#water-button').evaluate(button => { const outer=button.getBoundingClientRect(), label=button.querySelector('span').getBoundingClientRect();return Math.abs((outer.left+outer.right-label.left-label.right)/2)<2 && Math.abs((outer.top+outer.bottom-label.top-label.bottom)/2)<2; }), `Watering label centred at ${width}`);
  }
  await page.click('#water-button');await page.click('#confirm-watering');
  check(await text('#watering-last') === 'Regada hoy', 'Record bound to currently selected profile context');
  await page.evaluate(async () => {
    const response = await fetch('/dev/reset', {method: 'POST', headers: {'Content-Type': 'application/json'}, body: '{}'});
    if (!response.ok) throw new Error('Mock reboot failed');
    window.dispatchEvent(new Event('online'));
  });
  await page.waitForFunction(() => document.querySelector('#species-name').textContent === 'Helecho de Boston');
  check((await text('#care-title')) === 'Cuidados de Helecho de Boston', 'Care restores after reboot');
  check(await text('#watering-last') === 'Sin registro de riego', 'Reboot/new boot context discards local watering');
  check(await text('#plant-name') === 'Pepita', 'Mock reboot restores default personalisation');
  await page.click('a[href="#plant"]');
  await page.locator('#plant-view').waitFor({state: 'visible'});
  const species = await page.evaluate(async () => (await (await fetch('/api/v1/profiles')).json()).items);
  let illustrated = species[0];
  await page.route('**/api/v1/monitoring', async route => {
    const response = await route.fetch();
    const data = await response.json();
    data.profile.slug = illustrated.slug;
    data.profile.name = illustrated.name;
    data.profile.user_defined = illustrated.slug === 'custom';
    await route.fulfill({response, json: data});
  });
  for (const profile of [...species, {slug: 'custom', name: 'Mi planta'}]) {
    illustrated = profile;
    await page.evaluate(() => window.dispatchEvent(new Event('online')));
    await page.waitForFunction(expected => document.querySelector('#species-name').textContent === expected, profile.name);
    check(await page.locator('#plant-species-illustration').isVisible(), `Plant illustration visible for ${profile.slug}`);
    check(await page.locator('#plant-species-illustration use').getAttribute('href') === `assets/icons.svg#botanical-${profile.slug}`, `Selected illustration for ${profile.slug}`);
    check(await page.locator('#plant-species-illustration use').evaluate(el => el.getBBox().width > 0 && el.getBBox().height > 0), `Rendered silhouette has geometry for ${profile.slug}`);
    check(await page.locator('#care-section').isVisible() === (profile.slug !== 'custom'), `Care correctly scoped for ${profile.slug}`);
  }
  await page.click('a[href="#personalise"]');
  check(await page.locator('#preview-species-illustration use').getAttribute('href') === 'assets/icons.svg#botanical-custom', 'Custom preview illustration follows active profile');
  await page.unroute('**/api/v1/monitoring');
  check(failures.length === 0, `No browser errors: ${failures.join('; ')}`);
  console.log(JSON.stringify({checks, errors: failures}));
} finally {
  await browser.close();
}
