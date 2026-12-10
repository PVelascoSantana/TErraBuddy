// Volatile catalogue/configuration UI. Threshold validation is not risk evaluation.
const $ = id => document.getElementById(id);
const parameters = {temperature: ['Temperatura', '°C'], soil_moisture: ['Humedad relativa del suelo', '%'], light: ['Luz instantánea', 'lux'], daily_light: ['Exposición diaria', 'lux·h']};
const limits = {critical_min: 'Crítico mínimo', optimal_min: 'Óptimo mínimo', optimal_max: 'Óptimo máximo', critical_max: 'Crítico máximo'};
const days = {below_optimal_days: 'Días por debajo del óptimo', above_optimal_days: 'Días por encima del óptimo'};
const fields = [];
const cached = new Map();
let latest = null, catalogue = [], cataloguePromise = null, baseProfile = null, selected = null;
let bearer = '', expires = 0, busy = false, preferencesDirty = false;
let authResolve = null, confirmResolve = null;
const errors = {OWNER_REQUIRED: 'Autoriza los cambios con un código de propietario.', INVALID_OR_EXPIRED_CODE: 'Código inválido, caducado o límite de intentos alcanzado.', CONTEXT_CONFLICT: 'El contexto ha cambiado. Revisa los datos y vuelve a confirmar.', COMMAND_BUSY: 'Hay otra operación pendiente. Espera a que termine.', INVALID_PROFILE: 'Revisa los nombres, rangos, orden de umbrales y tolerancias enteras positivas.', INVALID_PREFERENCES: 'Revisa el nombre (hasta 47 bytes UTF-8) y el pack seleccionado.', CHECKPOINT_INVALIDATION_FAILED: 'No se pudo invalidar el checkpoint. Se conserva el contexto actual.', CONTEXT_METADATA_FAILED: 'No se pudo registrar la definición del contexto. Se conserva la planta actual; revisa el almacenamiento.', PROFILE_UNAVAILABLE: 'El perfil no está disponible en el dispositivo.', REQUEST_ID_REUSED: 'La solicitud ya se recibió. Comprueba el estado antes de repetirla.'};
function node(tag, className = '', value = '') { const el = document.createElement(tag); el.className = className; el.textContent = value; return el; }
function message(value, success = false) { const el = $('management-status'); el.textContent = value; el.hidden = !value; el.classList.toggle('success', success); }
async function request(path, {method = 'GET', body} = {}) {
  const headers = {};
  if (bearer) headers.Authorization = `Bearer ${bearer}`;
  if (body !== undefined) headers['Content-Type'] = 'application/json';
  const response = await fetch(`/api/v1${path}`, {method, headers, body: body === undefined ? undefined : JSON.stringify(body), cache: 'no-store', signal: AbortSignal.timeout(6000)});
  let data;
  try { data = await response.json(); } catch { throw new Error('Respuesta no válida del dispositivo.'); }
  if (!response.ok) {
    if (response.status === 401 && path !== '/session') { bearer = ''; updateOwnerButtons(); }
    throw new Error(errors[data.error?.code] || `No se pudo completar la solicitud (${data.error?.code || response.status}).`);
  }
  return data;
}
function updateOwnerButtons() { document.querySelectorAll('[data-owner-unlock]').forEach(button => { button.textContent = bearer && Date.now() < expires ? 'Cambios autorizados' : 'Autorizar cambios'; }); }
async function owner() {
  if (bearer && Date.now() < expires) return true;
  bearer = ''; updateOwnerButtons();
  $('owner-help').textContent = latest?.source === 'MOCK' ? 'Simulación local: introduce DEMO1234. Este código no funciona en el ESP32.' : 'En el monitor serie (115200), envía OWNER_CODE e introduce el código mostrado. Abrir el monitor puede reiniciar la placa; autoriza antes de configurar la planta.';
  $('owner-code').value = ''; $('owner-error').textContent = '';
  $('owner-dialog').showModal();
  return new Promise(resolve => { authResolve = resolve; });
}
$('owner-form').addEventListener('submit', async event => {
  event.preventDefault(); const button = event.submitter; button.disabled = true;
  try { const data = await request('/session', {method: 'POST', body: {code: $('owner-code').value.trim()}}); bearer = data.token; expires = Date.now() + data.expires_in_s * 1000; updateOwnerButtons(); const resolve = authResolve; authResolve = null; $('owner-dialog').close(); resolve?.(true); }
  catch (error) { $('owner-error').textContent = error.message; }
  finally { button.disabled = false; }
});
$('owner-dialog').addEventListener('close', () => { authResolve?.(false); authResolve = null; });
document.querySelectorAll('[data-owner-unlock]').forEach(button => button.addEventListener('click', () => owner()));
document.querySelectorAll('[data-management-close]').forEach(button => button.addEventListener('click', () => button.closest('dialog').close()));
function confirmContext(name) { $('context-target').textContent = `Perfil solicitado: ${name}.`; $('context-dialog').showModal(); return new Promise(resolve => { confirmResolve = resolve; }); }
$('confirm-context').addEventListener('click', () => { const resolve = confirmResolve; confirmResolve = null; $('context-dialog').close(); resolve?.(true); });
$('context-dialog').addEventListener('close', () => { confirmResolve?.(false); confirmResolve = null; });
function identity() {
  if (!latest || !document.querySelector('#connection-label').textContent.includes('conectad') && document.querySelector('#connection-label').textContent.trim() !== 'Conectado') throw new Error('Espera a tener una conexión válida.');
  return {expected_boot_id: latest.boot_id, expected_generation: latest.profile.generation, expected_revision: latest.profile.config_revision};
}
function requestId() { return [...crypto.getRandomValues(new Uint8Array(16))].map(value => value.toString(16).padStart(2, '0')).join(''); }
async function perform(path, method, payload, name = null) {
  if (busy) return false;
  let expected;
  try { expected = identity(); } catch (error) { message(error.message); return false; }
  if (!await owner()) return false;
  if (name !== null && !await confirmContext(name)) return false;
  busy = true;
  document.querySelectorAll('#select-profile,#reset-context,#activate-custom,#save-preferences').forEach(button => { button.disabled = true; });
  const id = requestId();
  message('Solicitud en curso…');
  try {
    await request(path, {method, body: {...payload, ...expected, request_id: id}});
    let result;
    for (let attempt = 0; attempt < 30; attempt++) {
      await new Promise(resolve => setTimeout(resolve, 400));
      result = await request(`/operations/${id}`);
      if (result.status === 'FAILED') throw new Error(errors[result.error?.code] || 'La operación no pudo aplicarse.');
      if (result.status === 'SUCCEEDED') break;
    }
    if (result?.status !== 'SUCCEEDED') throw new Error('No se pudo confirmar la aplicación. Actualiza la monitorización antes de repetir la solicitud.');
    preferencesDirty = false;
    message(result.noop ? 'La configuración ya estaba aplicada.' : name === null ? 'Personalización aplicada en esta sesión.' : 'Perfil aplicado. Esperando mediciones del nuevo contexto.', true);
    cached.delete('custom');
    window.dispatchEvent(new Event('online'));
    return true;
  } catch (error) { message(`${error.message} No se reenvía la operación automáticamente.`); return false; }
  finally { busy = false; document.querySelectorAll('#select-profile,#reset-context,#activate-custom,#save-preferences').forEach(button => { button.disabled = false; }); }
}
async function profiles() {
  if (!cataloguePromise) cataloguePromise = request('/profiles').then(data => {
    catalogue = data.items;
    for (const profile of catalogue) { const option = node('option', '', profile.name); option.value = profile.slug; $('custom-base').append(option); }
    renderCatalogue();return catalogue;
  }).catch(error => { cataloguePromise = null; message(error.message); throw error; });
  return cataloguePromise;
}
async function detail(slug) { if (!cached.has(slug)) cached.set(slug, await request(`/profiles/${slug}`)); return cached.get(slug); }
const normalise = value => value.normalize('NFD').replace(/[\u0300-\u036f]/g, '').toLowerCase();
function renderCatalogue() {
  const query = normalise($('species-search').value);
  const list = catalogue.filter(profile => normalise(`${profile.name} ${profile.scientific_name}`).includes(query));
  $('species-grid').replaceChildren();
  for (const profile of list) {
    const active = latest?.profile.slug === profile.slug && !latest.profile.user_defined;
    const card = node('button', `species-card${active ? ' active' : ''}`); card.type = 'button'; card.dataset.species = profile.slug;
    const symbol = node('span', 'species-symbol');
    const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg'); svg.setAttribute('class', 'icon'); svg.setAttribute('aria-hidden', 'true');
    const use = document.createElementNS(svg.namespaceURI, 'use'); use.setAttribute('href', 'assets/icons.svg#leaf'); svg.append(use); symbol.append(svg);
    card.append(symbol, node('strong', '', profile.name), node('em', '', profile.scientific_name));
    if (profile.provisional) card.append(node('span', 'state-badge', 'Perfil provisional'));
    card.append(node('span', 'active-marker', active ? '✓ Especie activa' : 'Ver requisitos →'));
    card.addEventListener('click', () => showProfile(profile.slug).catch(error => message(error.message)));
    $('species-grid').append(card);
  }
  $('species-empty').hidden = list.length !== 0;
  $('active-profile-label').replaceChildren();
  if (latest) {
    $('active-profile-label').append(document.createTextNode(`Perfil activo: ${latest.profile.name}${latest.profile.user_defined ? ' · personalizado y provisional' : ''}`));
    if (latest.profile.user_defined) { const button = node('button', 'button', 'Ver perfil temporal'); button.type = 'button'; button.addEventListener('click', () => showProfile('custom').catch(error => message(error.message))); $('active-profile-label').append(button); }
  }
}
$('species-search').addEventListener('input', renderCatalogue);
function requirementTable(profile, persistence = false) {
  const scroll = node('div', 'table-scroll'); const table = node('table', 'requirements-table');
  const head = node('thead'); const heading = node('tr');
  for (const value of ['Parámetro', ...Object.values(limits)]) heading.append(node('th', '', value));
  head.append(heading); table.append(head); const body = node('tbody');
  for (const [parameter, [label, unit]] of Object.entries(parameters)) {
    const row = node('tr'); row.append(node('th', '', `${label} (${persistence ? parameter === 'daily_light' ? 'días' : 's' : unit})`));
    const source = persistence ? profile.persistence[parameter] : profile[parameter];
    const keys = persistence && parameter === 'daily_light' ? [null, 'below_optimal_days', 'above_optimal_days', null] : Object.keys(limits);
    for (const key of keys) {
      const cell = node('td'); const value = key ? source[key] : null;
      cell.append(node('span', 'profile-value', value?.value == null ? '—' : new Intl.NumberFormat('es-ES', {maximumFractionDigits: 4}).format(value.value)));
      if (value) cell.append(node('span', 'profile-confidence', value.confidence)); row.append(cell);
    }
    body.append(row);
  }
  table.append(body); scroll.append(table); return scroll;
}
async function showProfile(slug) {
  selected = await detail(slug);
  $('profile-title').textContent = selected.name;
  $('profile-scientific').textContent = selected.scientific_name || 'Nombre científico no indicado';
  $('profile-provisional').textContent = selected.user_defined ? 'Definido por el usuario · provisional' : selected.provisional ? 'Perfil provisional' : 'Perfil incorporado';
  $('profile-requirements').replaceChildren(node('h3', 'requirements-title', 'Requisitos ambientales'), requirementTable(selected), node('h3', 'requirements-title', 'Tolerancias de exposición'), requirementTable(selected, true));
  const active = latest?.profile.slug === slug;
  $('select-profile').hidden = !!selected.user_defined;
  $('select-profile').textContent = active ? 'Mantener esta especie' : 'Seleccionar especie';
  $('derive-profile').hidden = !!selected.user_defined;
  $('reset-context').hidden = !active || !!selected.user_defined;
  $('profile-dialog').showModal();
}
async function chooseProfile(force) {
  const chosen = selected;
  if (await perform('/active-profile', 'PUT', {slug: chosen.slug, new_context: force, confirm_new_monitoring_context: true}, chosen.name)) { $('profile-dialog').close(); location.hash = '#plant'; }
}
$('select-profile').addEventListener('click', () => chooseProfile(false));
$('reset-context').addEventListener('click', () => chooseProfile(true));

function inputField(path, label, unit, container) {
  const wrapper = node('label', '', `${label} (${unit})`);
  const input = document.createElement('input'); input.type = 'number'; input.step = 'any'; input.placeholder = 'Sin dato (ND)'; input.dataset.path = path.join('.');
  if (path[0] === 'persistence') { input.step = '1'; input.min = '1'; input.max = path[1] === 'daily_light' ? '49710' : '4294967295'; }
  else if (path[0] !== 'temperature') { input.min = '0'; if (path[0] === 'soil_moisture') input.max = '100'; }
  wrapper.append(input); $(container).append(wrapper); fields.push({path, input});
}
for (const [key, [label, unit]] of Object.entries(parameters)) {
  for (const [limit, title] of Object.entries(limits)) inputField([key, limit], `${label} · ${title.toLowerCase()}`, unit, limit.startsWith('optimal') ? 'custom-basic' : 'custom-critical');
  for (const [limit, title] of Object.entries(key === 'daily_light' ? days : limits)) inputField(['persistence', key, limit], `${label} · ${title.toLowerCase()}`, key === 'daily_light' ? 'días' : 's', 'custom-tolerances');
}
function pathValue(object, path) { return path.reduce((value, key) => value?.[key], object)?.value ?? null; }
function setPath(object, path, value) { let target = object; for (const key of path.slice(0, -1)) target = target[key] ||= {}; target[path.at(-1)] = value; }
async function fillCustom() {
  const slug = $('custom-base').value;
  baseProfile = slug ? await detail(slug) : null;
  $('custom-name').value = baseProfile?.name || ''; $('custom-scientific').value = baseProfile?.scientific_name || '';
  for (const field of fields) field.input.value = pathValue(baseProfile, field.path) ?? '';
}
async function customForm(base = '') { await profiles(); $('custom-base').value = base; await fillCustom(); $('custom-dialog').showModal(); }
$('create-custom').addEventListener('click', () => customForm().catch(error => message(error.message)));
$('derive-profile').addEventListener('click', () => { const slug = selected.slug; $('profile-dialog').close(); customForm(slug).catch(error => message(error.message)); });
$('custom-base').addEventListener('change', () => fillCustom().catch(error => message(error.message)));
$('custom-form').addEventListener('submit', async event => {
  event.preventDefault();
  const name = $('custom-name').value.trim(), scientific = $('custom-scientific').value.trim();
  if (!name || new TextEncoder().encode(name).length > 47 || new TextEncoder().encode(scientific).length > 63) { message('Revisa la longitud de los nombres: 47 y 63 bytes UTF-8 como máximo.'); return; }
  const overrides = {name, scientific_name: scientific};
  for (const field of fields) {
    const value = field.input.value === '' ? null : Number(field.input.value);
    if (value !== null && !Number.isFinite(value)) { message('Introduce números finitos o deja el campo vacío.'); return; }
    if (!baseProfile || value !== pathValue(baseProfile, field.path)) setPath(overrides, field.path, value);
  }
  if (await perform('/custom-profiles', 'POST', {base_slug: $('custom-base').value || null, overrides, confirm_new_monitoring_context: true}, name)) { $('custom-dialog').close(); location.hash = '#plant'; }
});
$('preferences-form').addEventListener('input', () => { preferencesDirty = true; });
$('preferences-form').addEventListener('submit', async event => {
  event.preventDefault(); const name = $('preference-name').value.trim();
  if (!name || new TextEncoder().encode(name).length > 47) { message('El nombre debe ocupar entre 1 y 47 bytes UTF-8.'); return; }
  await perform('/preferences', 'PATCH', {plant_name: name, animation_pack: $('preference-pack').value});
});
window.addEventListener('monitoring-update', event => {
  const previous = latest; latest = event.detail;
  if (previous && previous.boot_id !== latest.boot_id) { bearer = ''; expires = 0; preferencesDirty = false; cached.delete('custom'); updateOwnerButtons(); }
  if (!preferencesDirty) { $('preference-name').value = latest.preferences.plant_name; $('preference-pack').value = latest.preferences.animation_pack; }
  if (!previous || previous.profile.generation !== latest.profile.generation || previous.boot_id !== latest.boot_id) { cached.delete('custom'); renderCatalogue(); }
});
function route() { if (location.hash === '#species') profiles().catch(() => {}); }
window.addEventListener('hashchange', route); route();
