/** @file accessibility.mjs
 *  @brief Scan the main views, modal and risk states for automated accessibility regressions.
 *  @note This complements, but does not replace, a manual accessibility review.
 */
import assert from 'node:assert/strict';
const {chromium} = await import(process.env.PLAYWRIGHT_MODULE || new URL('../../frontend/node_modules/playwright/index.mjs', import.meta.url).href);
const {default: AxeBuilder} = await import(process.env.AXE_MODULE || new URL('../../frontend/node_modules/@axe-core/playwright/dist/index.mjs', import.meta.url).href);
const browser = await chromium.launch();
const context = await browser.newContext({viewport: {width: 1366, height: 768}, reducedMotion: 'reduce'});
const page = await context.newPage();
const base = process.env.BASE_URL || 'http://127.0.0.1:8000';
const reports = [];
try {
  for (const route of ['plant', 'personalise', 'species', 'settings']) {
    await page.goto(`${base}/#${route}`);
    await page.waitForFunction(() => document.querySelector('#connection-label').textContent.includes('Simulación conectada'));
    const results = await new AxeBuilder({page}).withTags(['wcag2a', 'wcag2aa', 'wcag21aa']).analyze();
    reports.push({route, violations: results.violations.map(v => ({id: v.id, impact: v.impact, nodes: v.nodes.map(n => ({target: n.target, summary: n.failureSummary}))}))});
  }
  await page.click('#demo-button');
  const modal = await new AxeBuilder({page}).withTags(['wcag2a', 'wcag2aa', 'wcag21aa']).analyze();
  reports.push({route: 'scenario-dialog', violations: modal.violations.map(v => ({id: v.id, nodes: v.nodes.map(n => n.target)}))});
  for (const scenario of ['pending', 'cold', 'hot', 'thirsty', 'stale']) {
    await page.goto(`${base}/?scenario=${scenario}`);
    await page.waitForFunction(() => document.querySelector('#connection-label').textContent.includes('Simulación conectada'));
    const results = await new AxeBuilder({page}).withTags(['wcag2a', 'wcag2aa', 'wcag21aa']).analyze();
    reports.push({scenario, violations: results.violations.map(v => ({id: v.id, impact: v.impact, nodes: v.nodes.map(n => ({target: n.target, summary: n.failureSummary}))}))});
  }
  console.log(JSON.stringify(reports, null, 2));
  assert.ok(reports.every(report => report.violations.length === 0), 'Resolve automated accessibility violations');
} finally {
  await browser.close();
}
