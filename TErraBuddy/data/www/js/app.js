import {MonitorClient, fetchJSON} from './api.js';
import {STATES, renderExpression} from './expressions.js';
import './manage.js';

const $ = id => document.getElementById(id);
const number = new Intl.NumberFormat('es-ES', {maximumFractionDigits: 0});
const decimal = new Intl.NumberFormat('es-ES', {minimumFractionDigits: 1, maximumFractionDigits: 1});
const severity = {OPTIMAL: 'En buen rango', MILD: 'Desviación leve', MODERATE: 'Riesgo moderado', SEVERE: 'Riesgo elevado', CRITICAL: 'Riesgo crítico', UNKNOWN: 'Sin evaluación'};
const metrics = [
  {key: 'temperature', label: 'Temperatura', unit: '°C', icon: 'temperature', column: 'left', detail: ''},
  {key: 'soil_moisture', label: 'Humedad del suelo', unit: '%', icon: 'drop', column: 'left', detail: 'Índice relativo, no volumétrico.'},
  {key: 'light', label: 'Luz instantánea', unit: 'lux', icon: 'sun', column: 'right', detail: ''},
  {key: 'air_humidity', label: 'Humedad del aire', unit: '%', icon: 'air', column: 'right', detail: 'Fuera de la evaluación GPSAM.'},
];
const alertLabels = {COLD: 'Temperatura baja', HOT: 'Temperatura elevada', DRY_SOIL: 'El suelo necesita atención', WET_SOIL: 'Exceso de humedad en el suelo', EXCESS_LIGHT: 'Luz instantánea excesiva', DAILY_LOW_LIGHT: 'Exposición diaria insuficiente', DAILY_EXCESS_LIGHT: 'Exposición diaria excesiva'};
let snapshot = null;
let receivedAt = null;
let receivedMonotonic = null;
let connected = false;
let mock = false;
let transportError = '';
let previewState = 'HAPPY';
let previewPack = 'kawaii';
let lastAnnouncement = '';
let scenarioId = 'happy';

function element(tag, className = '', content = '') {
  const node = document.createElement(tag);
  node.className = className;
  node.textContent = content;
  return node;
}
function icon(name) {
  const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  svg.setAttribute('class', 'icon');
  svg.setAttribute('aria-hidden', 'true');
  const use = document.createElementNS(svg.namespaceURI, 'use');
  use.setAttribute('href', `assets/icons.svg#${name}`);
  svg.append(use);
  return svg;
}
function announce(message) {
  if (lastAnnouncement !== message) {
    $('announcer').textContent = message;
    lastAnnouncement = message;
  }
}
function timeAgo(ms) {
  if (ms === null) return 'Sin lectura';
  const seconds = Math.max(0, Math.floor(ms / 1000));
  if (seconds < 5) return 'ahora';
  if (seconds < 60) return `hace ${seconds} s`;
  return `hace ${Math.floor(seconds / 60)} min`;
}

const cards = new Map();
for (const metric of metrics) {
  const card = element('article', 'measurement-card');
  card.id = `metric-${metric.key}`;
  const top = element('div', 'measurement-top');
  const mark = element('span', 'measurement-icon');
  mark.append(icon(metric.icon));
  const heading = element('h2', '', metric.label);
  heading.id = `${card.id}-title`;
  card.setAttribute('aria-labelledby', heading.id);
  top.append(mark, heading);
  const value = element('div', 'measurement-value');
  const digits = element('span', 'measurement-digits', '—');
  value.append(digits, element('small', '', metric.unit));
  const meta = element('div', 'measurement-meta');
  const badge = element('span', 'severity-label');
  const label = element('span');
  const badgeIcon = icon('clock');
  badge.append(badgeIcon, label);
  const age = element('span', 'measurement-age');
  meta.append(badge, age);
  const detail = element('p', 'measurement-detail', metric.detail);
  card.append(top, value, meta, detail);
  $(`${metric.column}-measurements`).append(card);
  cards.set(metric.key, {card, digits, label, badgeIcon, age, detail});
}

function renderMeasurements() {
  const elapsed = receivedMonotonic === null ? 0 : performance.now() - receivedMonotonic;
  for (const metric of metrics) {
    const {card, digits, label, badgeIcon, age, detail} = cards.get(metric.key);
    const reading = snapshot?.measurements[metric.key];
    const risk = snapshot?.assessments[metric.key];
    const sampleAge = reading?.sample_age_ms === null || !reading ? null : reading.sample_age_ms + elapsed;
    const expired = reading?.status === 'OK' && sampleAge > reading.max_age_ms;
    const status = !connected ? 'OFFLINE' : expired ? 'STALE' : reading?.status;
    const usable = status === 'OK';
    let level = 'UNKNOWN';
    let text = {OFFLINE: receivedAt ? 'Sin conexión' : 'Esperando datos', WAIT: 'Primera lectura', ERROR: 'No disponible', STALE: 'Lectura antigua', DISABLED: 'Desactivado'}[status] || 'Sin evaluación';
    let mark = ['ERROR', 'STALE'].includes(status) ? 'alert' : 'clock';
    if (usable) {
      if (metric.key === 'air_humidity') {
        level = 'NEUTRAL'; text = 'Solo observación'; mark = 'air';
      } else {
        level = risk.adjusted_level;
        text = severity[level];
        if (level === 'OPTIMAL' && risk.deviation !== 'NONE') text = 'Desviación pequeña';
        if (risk.reason === 'DAILY_ASSESSMENT_REQUIRED') text = 'Ver exposición diaria';
        mark = level === 'OPTIMAL' ? 'check' : level === 'UNKNOWN' ? 'clock' : 'alert';
      }
    }
    card.dataset.level = level;
    card.dataset.status = status;
    digits.textContent = usable ? (metric.key === 'temperature' ? decimal : number).format(reading.value) : '—';
    label.textContent = text;
    badgeIcon.firstElementChild.setAttribute('href', `assets/icons.svg#${mark}`);
    age.textContent = sampleAge === null ? 'Sin muestra' : timeAgo(sampleAge);
    detail.textContent = status === 'STALE' ? 'Esperando una muestra reciente.' : status === 'ERROR' ? 'Lectura del sensor no válida.' : usable && risk?.reason === 'DAILY_ASSESSMENT_REQUIRED' ? 'El déficit depende de la exposición diaria.' : metric.detail;
    detail.hidden = !detail.textContent;
  }
}

function renderConnection() {
  const label = $('connection-label');
  label.replaceChildren(element('span', 'status-dot'), document.createTextNode(connected ? (mock ? 'Simulación conectada' : 'Conectado') : receivedAt || transportError ? 'Sin conexión' : 'Conectando…'));
  label.parentElement.classList.toggle('offline', !connected);
  $('last-update').textContent = receivedAt ? `Última actualización: ${timeAgo(Date.now() - receivedAt)}` : 'Todavía no hay una actualización válida';
  const notice = $('connection-notice');
  notice.hidden = !transportError;
  notice.textContent = transportError === 'INVALID_RESPONSE' ? 'Respuesta incompleta. Mediciones no disponibles; reintentando conexión.' : snapshot ? 'Sin conexión. Se conserva el último estado recibido; las mediciones no son actuales.' : 'Sin conexión. Aún no se ha recibido una actualización válida.';
}

function renderState() {
  const state = snapshot?.plant.state || 'UNKNOWN';
  const copy = STATES[state];
  renderExpression($('plant-face'), state, snapshot?.preferences.animation_pack || 'kawaii', connected);
  $('state-badge').parentElement.dataset.state = state;
  $('state-badge').hidden = connected || !snapshot;
  if (snapshot) {
    $('plant-name').textContent = snapshot.preferences.plant_name;
    $('species-name').textContent = snapshot.profile.name;
    $('species-name').title = `${snapshot.profile.scientific_name} · perfil provisional`;
  }
  if (!connected) {
    $('state-badge').textContent = snapshot ? `Último estado: ${copy.label}` : '';
    $('state-message').textContent = receivedAt || transportError ? 'Sin conexión' : 'Conectando…';
    $('state-description').textContent = transportError ? 'Reintentando conexión.' : '';
    $('state-description').hidden = !transportError;
    return;
  }
  let detail = copy.detail;
  let message = copy.message;
  if (state === 'UNKNOWN') {
    const reasons = snapshot.plant.coverage_reasons;
    if (reasons.includes('MEASUREMENT_UNAVAILABLE')) { message = 'Datos insuficientes.'; detail = 'Comprueba los sensores.'; }
    else if (reasons.includes('MEASUREMENT_STALE')) { message = 'Esperando nuevas mediciones.'; detail = 'Las alertas activas se conservan.'; }
    else if (reasons.includes('CLOCK_UNAVAILABLE')) { detail = 'Sin reloj UTC: exposición diaria no disponible.'; }
    else if (reasons.includes('INITIAL_ACQUISITION')) { message = 'Recopilando datos.'; detail = ''; }
    else if (reasons.includes('DAILY_HISTORY_UNAVAILABLE')) { message = 'Evaluando el entorno.'; detail = 'Se necesita un día completo de luz válido.'; }
    else if (reasons.includes('THRESHOLD_UNKNOWN')) { detail = 'Faltan límites conocidos en el perfil.'; }
  }
  if (snapshot.plant.transition_pending) detail += ' Cambio de estado en confirmación.';
  if (snapshot.display.mode === 'DIAGNOSTIC') detail += ' OLED en modo diagnóstico.';
  $('state-badge').textContent = '';
  $('state-message').textContent = message;
  $('state-description').textContent = detail.trim();
  $('state-description').hidden = !detail.trim();
}

function renderDaily() {
  const day = snapshot?.daily_light;
  $('daily-current').textContent = connected && day?.current ? number.format(day.current.lux_hours) : '—';
  $('daily-previous').textContent = connected && day?.previous.available ? number.format(day.previous.lux_hours) : '—';
  $('daily-coverage').textContent = !connected ? 'Sin conexión' : day.previous.available ? '24 h de cobertura válida' : 'Sin día completo válido';
  let summary = 'Esperando información de exposición.';
  if (!connected) summary = 'La exposición no se actualiza sin conexión.';
  else if (!day.clock_available) summary = 'Esperando un reloj UTC válido. No es un fallo del sensor de luz.';
  else if (!day.previous.available) summary = 'Recogiendo historial. Un día incompleto no confirma falta de luz.';
  else if (day.previous.attention_due) summary = day.previous.deviation === 'BELOW' ? 'La falta de luz diaria persiste: necesita atención.' : 'El exceso de luz diaria persiste: necesita atención.';
  else if (day.previous.deviation === 'BELOW') summary = 'Ayer hubo menos luz de la prevista. El backend sigue observando su persistencia.';
  else if (day.previous.deviation === 'ABOVE') summary = 'Ayer hubo más luz de la prevista. El backend sigue observando su persistencia.';
  else summary = 'Ayer: exposición en buen rango.';
  $('daily-summary').textContent = summary;
}

function renderAlerts() {
  const list = $('alerts-list');
  const active = snapshot?.alerts.filter(item => item.active) || [];
  list.replaceChildren();
  if (!active.length) {
    const row = element('div', `alert-row ${connected ? 'quiet' : 'neutral'}`);
    row.append(icon(connected ? 'check' : 'clock'), element('span', '', connected ? 'Sin alertas ambientales activas.' : 'No se pueden confirmar nuevas alertas sin datos actuales.'));
    list.append(row);
    return;
  }
  for (const alert of active) {
    const row = element('div', `alert-row ${!connected || !alert.data_known ? 'neutral' : ''}`);
    const content = element('span');
    content.append(element('strong', '', alertLabels[alert.condition] || 'Alerta ambiental'));
    let description = alert.source === 'DAILY_LIGHT' ? ' · Condición diaria persistente.' : ' · Aviso activo del backend.';
    if (alert.recovering) description += ' Recuperación en confirmación.';
    if (!alert.data_known) description += ' Datos actuales no disponibles; no se da por resuelta.';
    if (!connected) description += ' Conservada de la última actualización.';
    content.append(document.createTextNode(description));
    row.append(icon('alert'), content);
    list.append(row);
  }
}
function render() { renderConnection(); renderMeasurements(); renderState(); renderDaily(); renderAlerts(); }

const client = new MonitorClient(data => {
  // An older result from the same boot must not replace a newer snapshot.
  if (snapshot && snapshot.boot_id === data.boot_id && data.sequence < snapshot.sequence) return;
  const wasConnected = connected;
  const previousState = snapshot?.plant.state;
  snapshot = data;
  mock = data.source === 'MOCK';
  $('data-origin').textContent = mock ? 'Fixtures locales · datos ficticios' : 'ESP32 · datos reales';
  $('display-status').textContent = !data.display.available ? 'No disponible' : data.display.mode === 'DIAGNOSTIC' ? 'Diagnóstico · sin animaciones físicas' : 'Modo compañero';
  $('demo-button').hidden = !mock;
  $('demo-button').disabled = mock && !$('scenario-select').options.length;
  connected = true;
  transportError = '';
  receivedAt = Date.now();
  receivedMonotonic = performance.now();
  render();
  window.dispatchEvent(new CustomEvent('monitoring-update', {detail: data}));
  if (!wasConnected || previousState !== data.plant.state) announce(`Datos ${mock ? 'simulados ' : ''}actualizados. ${STATES[data.plant.state].label}.`);
}, error => {
  connected = false;
  transportError = error.message;
  render();
  announce('No se puede actualizar la monitorización. Reintentando conexión.');
});

function route() {
  const routeName = location.hash.slice(1);
  const name = ['plant', 'species', 'personalise', 'settings'].includes(routeName) ? routeName : 'plant';
  document.querySelectorAll('.view').forEach(view => { view.hidden = view.id !== `${name}-view`; });
  document.querySelectorAll('.navigation a').forEach(link => {
    if (link.hash === `#${name}`) link.setAttribute('aria-current', 'page');
    else link.removeAttribute('aria-current');
  });
  const titles = {plant: 'Mi planta', species: 'Especies', personalise: 'Vista previa', settings: 'Ajustes'};
  document.title = `${titles[name]} · TErraBuddy`;
  if (name === 'personalise') renderPreview();
}
window.addEventListener('hashchange', () => { route(); $('main').focus({preventScroll: true}); });

function renderPreview() {
  renderExpression($('preview-face'), previewState, previewPack);
  $('preview-message').textContent = STATES[previewState].message;
  $('preview-description').textContent = STATES[previewState].detail;
  $('preview-description').hidden = !STATES[previewState].detail;
  document.querySelectorAll('[data-preview-state]').forEach(button => {
    button.setAttribute('aria-pressed', String(button.dataset.previewState === previewState));
    renderExpression(button.querySelector('svg'), button.dataset.previewState, previewPack, false);
  });
  document.querySelectorAll('button[data-pack]').forEach(button => button.setAttribute('aria-pressed', String(button.dataset.pack === previewPack)));
}
for (const [state, copy] of Object.entries(STATES)) {
  const button = element('button', 'state-option');
  button.type = 'button';
  button.dataset.previewState = state;
  const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  svg.setAttribute('viewBox', '0 0 128 128');
  svg.setAttribute('aria-hidden', 'true');
  button.append(svg, document.createTextNode(copy.label));
  button.addEventListener('click', () => { previewState = state; renderPreview(); });
  $('preview-states').append(button);
}
document.querySelectorAll('button[data-pack]').forEach(button => button.addEventListener('click', () => { previewPack = button.dataset.pack; renderPreview(); }));
document.querySelectorAll('[data-close]').forEach(button => button.addEventListener('click', () => button.closest('dialog').close()));
function showInfo(title, content) {
  $('info-title').textContent = title;
  $('info-content').textContent = content;
  $('info-dialog').showModal();
}
$('about-button').addEventListener('click', () => showInfo('Acerca de TErraBuddy', 'TErraBuddy mide temperatura, humedad del aire y del suelo, y luz. El backend compara las condiciones y su duración con un perfil de especie. GPSAM estima riesgos ambientales; no es una evaluación fisiológica científicamente validada.'));
$('water-button').addEventListener('click', () => showInfo('Registro de riego', 'Disponible en un próximo incremento. En este prototipo no se guarda ningún evento. Regar no cancelará alertas ni reiniciará la evaluación ambiental.'));
for (const id of ['demo-button', 'settings-scenarios']) $(id).addEventListener('click', () => { $('scenario-select').value = scenarioId; $('scenario-dialog').showModal(); });
$('apply-scenario').addEventListener('click', () => {
  scenarioId = $('scenario-select').value;
  const url = new URL(location.href);
  url.searchParams.set('scenario', scenarioId);
  history.replaceState(null, '', url);
  $('scenario-dialog').close();
  connected = false;
  transportError = '';
  render();
  client.refresh(scenarioId);
});
document.addEventListener('visibilitychange', () => { if (!document.hidden) client.refresh(); });
window.addEventListener('online', () => client.refresh());
window.addEventListener('offline', () => { connected = false; transportError = 'OFFLINE'; render(); });

async function start() {
  render();
  renderPreview();
  route();
  try {
    const device = await fetchJSON('/api/v1/device', {signal: AbortSignal.timeout(4500)});
    mock = device.mode === 'MOCK';
    $('demo-button').hidden = !mock;
    $('demo-button').disabled = true;
    $('data-origin').textContent = mock ? 'Fixtures locales · datos ficticios' : 'API del dispositivo';
    $('environment-description').textContent = mock ? 'Servidor Python en este ordenador. El ESP32 no participa en esta demostración.' : 'Consultando el dispositivo a través de su API local.';
    if (mock) {
      const data = await fetchJSON('/dev/scenarios', {signal: AbortSignal.timeout(4500)});
      for (const scenario of data.scenarios) {
        const option = element('option', '', scenario.label);
        option.value = scenario.id;
        $('scenario-select').append(option);
      }
      const requested = new URL(location.href).searchParams.get('scenario');
      if (data.scenarios.some(item => item.id === requested)) scenarioId = requested;
      $('demo-button').hidden = false;
      $('demo-button').disabled = false;
      $('settings-scenarios').hidden = false;
    }
  } catch {
    $('environment-description').textContent = 'No se ha podido confirmar el entorno. Consulta el estado de conexión.';
  }
  client.refresh(mock ? scenarioId : null);
  setInterval(() => { renderConnection(); renderMeasurements(); }, 1000);
}
start();
