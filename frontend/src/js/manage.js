// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file manage.js @brief Handle session-only catalogue, profile and preference workflows. */

// Form threshold validation does not calculate GPSAM risk.
const $ = id => document.getElementById(id);
const parameters = {
    temperature: ['Temperatura', '°C'],
    soil_moisture: ['Humedad relativa del suelo', '%'],
    light: ['Luz instantánea', 'lux'],
    daily_light: ['Exposición diaria', 'lux·h']
};
const limits = {
    critical_min: 'Crítico mínimo',
    optimal_min: 'Óptimo mínimo',
    optimal_max: 'Óptimo máximo',
    critical_max: 'Crítico máximo'
};
const days = {
    below_optimal_days: 'Días por debajo del óptimo',
    above_optimal_days: 'Días por encima del óptimo'
};
const fields = [];
const cached = new Map();
// Volatile catalogue, selected profile and pending-form state.
let latest = null, catalogue = [], cataloguePromise = null, baseProfile = null, selected = null;
let busy = false, preferencesDirty = false, confirmResolve = null;
const errors = {
    FILESYSTEM_BUSY: 'El dispositivo está ocupado leyendo archivos. Vuelve a intentarlo.',
    PROFILE_UNAVAILABLE: 'No se puede leer el perfil instalado. Comprueba los archivos de plantas.',
    PROFILE_INVALID: 'El perfil instalado no supera la validación. Comprueba su esquema.',
    CONTEXT_CONFLICT: 'El contexto ha cambiado. Revisa los datos y vuelve a confirmar.',
    COMMAND_BUSY: 'Hay otra operación pendiente. Espera a que termine.',
    INVALID_PROFILE: 'Revisa los parámetros marcados; el dispositivo ha rechazado el perfil.',
    INVALID_PREFERENCES: 'Revisa el nombre de la planta.',
    CHECKPOINT_INVALIDATION_FAILED: 'No se pudo invalidar el checkpoint. Se conserva el contexto actual.',
    CONTEXT_METADATA_FAILED: 'No se pudieron guardar los metadatos del contexto. Se conserva la planta actual.',
    REQUEST_ID_REUSED: 'La solicitud ya se recibió. Comprueba su estado antes de repetirla.'
};

// Change if you updated the catalogue
const speciesSymbols = new Set([
    'aloe',
    'boston_fern',
    'jade',
    'monstera',
    'peace_lily',
    'philodendron',
    'pothos',
    'rubber_plant',
    'snake_plant',
    'spider_plant',
    'custom'
]);

/** Use only bundled botanical symbols, with a generic custom fallback. */
export function plantArtwork(slug) {
    const species = speciesSymbols.has(slug) ? slug : 'custom';

    return {
        symbol: `assets/icons.svg#botanical-${species}`
    };
}

function illustration(slug, className) {
    const art = plantArtwork(slug);

    const svg = document.createElementNS(
        'http://www.w3.org/2000/svg', 'svg'
    );

    svg.setAttribute('viewBox', '0 0 560 500');
    svg.setAttribute('class', className);
    svg.setAttribute('aria-hidden', 'true');

    const use = document.createElementNS(svg.namespaceURI, 'use');
    use.setAttribute('href', art.symbol);

    svg.append(use);
    return svg;
}

function node(tag, className = '', value = '') {
    const el = document.createElement(tag);
    el.className = className;
    el.textContent = value;
    return el;
}

const statuses = ['species-status', 'preferences-status', 'profile-error', 'custom-error'];

function clearErrors() {
    for (const id of statuses) {
        const el = $(id);
        el.hidden = true;
        el.textContent = '';
    }
}

function message(value, success = false) {
    const target = $('custom-dialog').open ? 'custom-error' : $('profile-dialog').open ? 'profile-error' : location.hash === '#personalise' ? 'preferences-status' : 'species-status';
    const el = $(target);
    el.textContent = value;
    el.hidden = !value;
    el.classList.toggle('success', success);
}

/** Send a management request and translate backend errors for display. */
async function request(path, { method = 'GET', body } = {}) {
    const headers = {};

    if (body !== undefined) {
        headers['Content-Type'] = 'application/json';
    }

    let response;

    try {
        response = await fetch(`/api/v1${path}`, {
            method,
            headers,
            body: body === undefined ? undefined : JSON.stringify(body),
            cache: 'no-store',
            signal: AbortSignal.timeout(6000)
        });
    }
    catch {
        throw new Error('No se pudo conectar con el dispositivo.');
    }

    let data;

    try {
        data = await response.json();
    }
    catch {
        throw new Error('Respuesta no válida del dispositivo.');
    }

    if (!response.ok) {
        const error = new Error(errors[data.error?.code] || `No se pudo completar la solicitud (${data.error?.code || response.status}).`);
        error.status = response.status;
        error.code = data.error?.code;
        throw error;
    }

    return data;
}

/** Retry a read once when the device filesystem is temporarily busy. */
async function read(path) {
    try {
        return await request(path);
    }
    catch (error) {
        if (error.code !== 'FILESYSTEM_BUSY') {
            throw error;
        }

        await new Promise(resolve => setTimeout(resolve, 200));
        return request(path);
    }
}

document.querySelectorAll('[data-management-close]').forEach(button => button.addEventListener('click', () => button.closest('dialog').close()));

/** Ask before replacing the current monitoring context. */
function confirmContext(name) {
    $('context-target').textContent = `Perfil solicitado: ${name}.`;
    $('context-dialog').showModal();
    return new Promise(resolve => {
        confirmResolve = resolve;
    });
}

$('confirm-context').addEventListener('click', () => {
    const resolve = confirmResolve;
    confirmResolve = null;
    $('context-dialog').close();
    resolve?.(true);
});

$('context-dialog').addEventListener('close', () => {
    confirmResolve?.(false);
    confirmResolve = null;
});

/** Bind writes to the boot, generation and revision currently shown. */
function identity() {
    if (!latest || !['Simulación conectada', 'Conectado'].includes($('connection-label').textContent.trim())) {
        throw new Error('Espera a tener una conexión válida.');
    }

    return {
        expected_boot_id: latest.boot_id,
        expected_generation: latest.profile.generation,
        expected_revision: latest.profile.config_revision
    };
}

function requestId() {
    return [...crypto.getRandomValues(new Uint8Array(16))].map(value => value.toString(16).padStart(2, '0')).join('');
}

/** Submit one context operation and poll its request ID until completion. */
async function perform(path, method, payload, name = null) {
    if (busy) {
        return false;
    }

    let expected;

    try {
        expected = identity();
    }
    catch (error) {
        message(error.message);
        return false;
    }

    if (name !== null && !await confirmContext(name)) {
        return false;
    }

    busy = true;

    document.querySelectorAll('#select-profile,#reset-context,#activate-custom,#save-preferences').forEach(button => {
        button.disabled = true;
    });

    const id = requestId();
    message('Solicitud en curso…');

    try {
        try {
            await request(path, {
                method,
                body: {
                    ...payload,
                    ...expected,
                    request_id: id
                }
            });
        }
        catch (error) {
            if (error.status && error.status < 500 && error.status !== 408) {
                throw error;
            }
            // A lost response may follow successful admission. Reconcile this ID; never resubmit.
            try {
                await request(`/operations/${id}`);
            }
            catch {
                throw new Error(`${error.message} Referencia: ${id}. Comprueba el estado antes de realizar otra solicitud.`);
            }
        }

        let result;

        for (let attempt = 0; attempt < 30; attempt++) {
            await new Promise(resolve => setTimeout(resolve, 400));
            result = await request(`/operations/${id}`);

            if (result.status === 'FAILED') {
                throw new Error(errors[result.error?.code] || 'La operación no pudo aplicarse.');
            }

            if (result.status === 'SUCCEEDED') {
                break;
            }
        }

        if (result?.status !== 'SUCCEEDED') {
            throw new Error('No se pudo confirmar la aplicación. Actualiza la monitorización antes de repetir la solicitud.');
        }

        preferencesDirty = false;
        message(result.noop ? 'La configuración ya estaba aplicada.' : path === '/preferences' ? 'Personalización aplicada en esta sesión.' : 'Perfil aplicado. Esperando mediciones del nuevo contexto.', true);
        cached.delete('custom');
        window.dispatchEvent(new Event('online'));
        return true;
    }
    catch (error) {
        message(error.message);
        return false;
    }
    finally {
        busy = false;

        document.querySelectorAll('#select-profile,#reset-context,#activate-custom,#save-preferences').forEach(button => {
            button.disabled = false;
        });
    }
}

/** Load the catalogue once for both the species grid and custom form. */
async function profiles() {
    if (!cataloguePromise) {
        cataloguePromise = read('/profiles').then(data => {
            catalogue = data.items;

            for (const profile of catalogue) {
                const option = node('option', '', profile.name);
                option.value = profile.slug;
                $('custom-base').append(option);
            }

            $('species-status').hidden = true;
            renderCatalogue();
            return catalogue;
        }).catch(error => {
            cataloguePromise = null;
            message(error.message);
            throw error;
        });
    }

    return cataloguePromise;
}

async function detail(slug) {
    if (!cached.has(slug)) {
        cached.set(slug, await read(`/profiles/${slug}`));
    }

    return cached.get(slug);
}

function renderCatalogue() {
    $('species-grid').replaceChildren();

    for (const profile of catalogue) {
        const active = latest?.profile.slug === profile.slug && !latest.profile.user_defined;
        const card = node('button', `species-card${active ? ' active' : ''}`);
        card.type = 'button';
        card.dataset.species = profile.slug;
        card.append(illustration(profile.slug, 'species-art'), node('strong', '', profile.name), node('em', '', profile.scientific_name));
        card.append(node('span', 'active-marker', active ? '✓ Especie activa' : 'Ver requisitos →'));
        card.addEventListener('click', () => showProfile(profile.slug).catch(error => message(error.message)));
        $('species-grid').append(card);
    }

    $('active-profile-label').replaceChildren();

    if (latest) {
        $('active-profile-label').append(document.createTextNode(`Perfil activo: ${latest.profile.name}${latest.profile.user_defined ? ' · personalizado' : ''}`));

        if (latest.profile.user_defined) {
            const button = node('button', 'button', 'Ver perfil temporal');
            button.type = 'button';
            button.addEventListener('click', () => showProfile('custom').catch(error => message(error.message)));
            $('active-profile-label').append(button);
        }
    }
}

/** Display known thresholds and confidence without filling unknown values. */
function requirementTable(profile, persistence = false) {
    const scroll = node('div', 'table-scroll');
    const table = node('table', 'requirements-table');
    const head = node('thead');
    const heading = node('tr');

    for (const value of ['Parámetro', ...Object.values(limits)]) {
        heading.append(node('th', '', value));
    }

    head.append(heading);
    table.append(head);
    const body = node('tbody');

    for (const [parameter, [label, unit]] of Object.entries(parameters)) {
        const row = node('tr');
        row.append(node('th', '', `${label} (${persistence ? parameter === 'daily_light' ? 'días' : 's' : unit})`));
        const source = persistence ? profile.persistence[parameter] : profile[parameter];
        const keys = persistence && parameter === 'daily_light' ? [null, 'below_optimal_days', 'above_optimal_days', null] : Object.keys(limits);

        for (const key of keys) {
            const cell = node('td');
            const value = key ? source[key] : null;
            cell.append(node('span', 'profile-value', value?.value == null ? '—' : new Intl.NumberFormat('es-ES', { maximumFractionDigits: 4 }).format(value.value)));

            if (value) {
                cell.append(node('span', 'profile-confidence', value.confidence));
            }

            row.append(cell);
        }

        body.append(row);
    }

    table.append(body);
    scroll.append(table);
    return scroll;
}

/** Visualize optimal and critical bounds, including missing limits. */
function rangeCard(profile, parameter, icon) {
    const [title, unit] = parameters[parameter];
    const values = profile[parameter];
    const card = node('article', 'range-card');
    const heading = node('h3', 'range-heading');
    const symbol = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
    symbol.setAttribute('class', 'icon');
    symbol.setAttribute('aria-hidden', 'true');
    const use = document.createElementNS(symbol.namespaceURI, 'use');
    use.setAttribute('href', `assets/icons.svg#${icon}`);
    symbol.append(use);
    heading.append(symbol, document.createTextNode(title));
    card.append(heading);
    const min = values.optimal_min?.value, max = values.optimal_max?.value;
    const fmt = value => new Intl.NumberFormat('es-ES', { maximumFractionDigits: 2 }).format(value);
    const known = value => typeof value === 'number' && Number.isFinite(value);
    const range = known(min) && known(max);
    card.append(node('p', 'optimal-range', range ? `${fmt(min)}–${fmt(max)} ${unit}` : 'Rango óptimo sin datos'));

    if (!range) {
        card.append(node('p', 'range-caption', 'Sin ambos límites óptimos, la evaluación puede quedar indeterminada.'));
    }

    if (range) {
        const left = known(values.critical_min?.value) ? values.critical_min.value : min;
        const right = known(values.critical_max?.value) ? values.critical_max.value : max;

        if (right > left) {
            const start = 100 * (min - left) / (right - left), end = 100 * (max - left) / (right - left);
            const bar = node('div', 'range-bar');
            bar.setAttribute('role', 'img');
            bar.setAttribute('aria-label', `Óptimo ${fmt(min)} a ${fmt(max)} ${unit}. Crítico inferior: ${known(values.critical_min?.value) ? fmt(left) : 'sin dato'}. Crítico superior: ${known(values.critical_max?.value) ? fmt(right) : 'sin dato'}.`);

            if (!known(values.critical_min?.value)) {
                bar.append(node('span', 'range-edge'));
            }

            const knownPart = node('span', 'range-known');
            knownPart.style.background = `linear-gradient(90deg, #c98d68 0 ${start}%, #63845b ${start}% ${end}%, #c98d68 ${end}% 100%)`;
            bar.append(knownPart);

            if (!known(values.critical_max?.value)) {
                bar.append(node('span', 'range-edge'));
            }

            card.append(bar);
        }
    }
    else {
        const empty = node('div', 'range-bar range-empty', 'Sin rango evaluable');
        card.append(empty);
    }

    const bounds = node('p', 'range-bounds');

    for (const [key, label] of [['critical_min', 'Crítico mín.'], ['critical_max', 'Crítico máx.']]) {
        bounds.append(node('span', '', `${label}: ${known(values[key]?.value) ? `${fmt(values[key].value)} ${unit}` : 'sin dato'}`));
    }

    card.append(bounds);

    if (parameter === 'light') {
        card.append(node('p', 'range-caption', 'La falta de luz se evalúa mediante exposición diaria.'));
    }

    if (parameter === 'soil_moisture') {
        card.append(node('p', 'range-caption', 'Índice relativo; no indica contenido volumétrico.'));
    }

    return card;
}

async function showProfile(slug) {
    selected = await detail(slug);
    $('species-status').hidden = true;
    $('profile-title').textContent = selected.name;
    $('profile-scientific').textContent = selected.scientific_name || 'Nombre científico no indicado';
    $('profile-provisional').hidden = !selected.user_defined;
    $('profile-provisional').textContent = selected.user_defined ? 'Definido por el usuario' : '';
    $('profile-requirements').replaceChildren();
    const cards = node('div', 'range-grid');

    for (const [key, symbol] of [
        ['temperature', 'temperature'],
        ['soil_moisture', 'drop'],
        ['light', 'sun'],
        ['daily_light', 'sun']
    ]) {
        cards.append(rangeCard(selected, key, symbol));
    }

    $('profile-requirements').append(cards);
    $('profile-technical-content').replaceChildren(node('h3', 'requirements-title', 'Todos los umbrales'), requirementTable(selected), node('h3', 'requirements-title', 'Tolerancias temporales'), requirementTable(selected, true));
    $('profile-technical').open = false;
    $('profile-error').hidden = true;
    $('profile-illustration').replaceChildren(illustration(selected.slug, 'profile-art'));
    const active = latest?.profile.slug === slug;
    $('select-profile').hidden = !!selected.user_defined;
    $('select-profile').textContent = active ? 'Mantener esta especie' : 'Seleccionar especie';
    $('derive-profile').hidden = !!selected.user_defined;
    $('reset-context').hidden = !active || !!selected.user_defined;
    $('profile-dialog').showModal();
}

async function chooseProfile(force) {
    const chosen = selected;
    const same = latest?.profile.slug === chosen.slug && !latest.profile.user_defined;

    if (await perform('/active-profile', 'PUT', {
        slug: chosen.slug,
        new_context: force,
        confirm_new_monitoring_context: true
    }, same && !force ? null : chosen.name)) {
        $('profile-dialog').close();
        location.hash = '#plant';
    }
}

$('select-profile').addEventListener('click', () => chooseProfile(false));
$('reset-context').addEventListener('click', () => chooseProfile(true));

// Display units and conversion factors for persisted exposure durations.
const timeUnits = {
    temperature: ['min', 60],
    soil_moisture: ['h', 3600],
    light: ['min', 60],
    daily_light: ['días', 1]
};

/** Register an input and its schema path for later profile validation. */
function inputField(path, label, unit, container, factor = 1) {
    const wrapper = node('label', '', `${label} (${unit})`), input = document.createElement('input');
    input.type = 'number';
    input.step = 'any';
    input.placeholder = 'Sin dato';
    input.dataset.path = path.join('.');
    input.inputMode = 'decimal';
    const error = node('span', 'field-error');
    error.setAttribute('role', 'alert');
    wrapper.append(input, error);
    container.append(wrapper);
    fields.push({
        path,
        input,
        error,
        factor
    });
}

function formCard(target, title, symbol, hint) {
    const card = node('section', 'parameter-form-card');
    const heading = node('h3', 'range-heading');
    const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
    svg.setAttribute('class', 'icon');
    svg.setAttribute('aria-hidden', 'true');
    const use = document.createElementNS(svg.namespaceURI, 'use');
    use.setAttribute('href', `assets/icons.svg#${symbol}`);
    svg.append(use);
    heading.append(svg, document.createTextNode(title));
    card.append(heading, node('p', 'range-caption', hint));
    const pair = node('div', 'input-pair');
    card.append(pair);
    $(target).append(card);
    return pair;
}

for (const [key, [label, unit]] of Object.entries(parameters)) {
    const symbol = key === 'temperature' ? 'temperature' : key === 'soil_moisture' ? 'drop' : 'sun';
    const hint = key === 'light' ? 'La luz baja se confirma con exposición diaria.' : key === 'soil_moisture' ? 'Porcentaje relativo, no volumétrico.' : key === 'daily_light' ? 'Luz acumulada en un día completo.' : 'Temperatura del ambiente.';
    const basic = formCard('custom-basic', label, symbol, hint);

    for (const limit of ['optimal_min', 'optimal_max']) {
        inputField([key, limit], limit === 'optimal_min' ? 'Mínimo óptimo' : 'Máximo óptimo', unit, basic);
    }

    const critical = formCard('custom-critical', label, symbol, 'Vacío = límite crítico desconocido.');

    for (const limit of ['critical_min', 'critical_max']) {
        inputField([key, limit], limit === 'critical_min' ? 'Crítico mínimo' : 'Crítico máximo', unit, critical);
    }

    const tolerances = formCard('custom-tolerances', label, symbol, 'Tiempo antes de requerir atención; vacío = desconocido.');

    for (const [limit, title] of Object.entries(key === 'daily_light' ? days : limits)) {
        inputField(['persistence', key, limit], title, timeUnits[key][0], tolerances, timeUnits[key][1]);
    }
}

function pathValue(object, path) {
    return path.reduce((value, key) => value?.[key], object)?.value ?? null;
}

function setPath(object, path, value) {
    let target = object;

    for (const key of path.slice(0, -1)) {
        target = target[key] ||= {};
    }

    target[path.at(-1)] = value;
}

/** Populate the custom form from a template or leave it blank for manual entry. */
async function fillCustom() {
    const manual = document.querySelector('[name="custom-workflow"]:checked').value === 'manual';
    $('custom-template-choice').hidden = manual;
    const slug = manual ? '' : $('custom-base').value;
    baseProfile = slug ? await detail(slug) : null;
    $('custom-name').value = baseProfile?.name || '';
    $('custom-scientific').value = baseProfile?.scientific_name || '';

    for (const field of fields) {
        field.input.value = baseProfile && pathValue(baseProfile, field.path) !== null ? pathValue(baseProfile, field.path) / field.factor : '';
    }

    clearFieldErrors();
    $('custom-error').hidden = true;
}

async function customForm(base = '') {
    await profiles();
    $('custom-base').value = base || (latest?.profile.user_defined ? 'boston_fern' : latest?.profile.slug || 'boston_fern');
    document.querySelector('[name="custom-workflow"][value="template"]').checked = true;
    await fillCustom();
    $('custom-dialog').showModal();
}

$('create-custom').addEventListener('click', () => customForm().catch(error => message(error.message)));

$('derive-profile').addEventListener('click', () => {
    const slug = selected.slug;
    $('profile-dialog').close();
    customForm(slug).catch(error => message(error.message));
});

$('custom-base').addEventListener('change', () => fillCustom().catch(error => message(error.message)));
$('custom-form').querySelectorAll('[name="custom-workflow"]').forEach(radio => radio.addEventListener('change', () => fillCustom().catch(error => message(error.message))));

function clearFieldErrors() {
    for (const { input, error } of fields) {
        input.removeAttribute('aria-invalid');
        error.textContent = '';
    }

    for (const id of ['custom-name', 'custom-scientific']) {
        $(id).removeAttribute('aria-invalid');
        $(id).nextElementSibling.textContent = '';
    }
}

/** Mark an invalid field and reveal errors inside advanced settings. */
function invalid(input, error, text) {
    input.setAttribute('aria-invalid', 'true');
    error.textContent = text;

    if (input.closest('details')) {
        $('custom-advanced').open = true;
    }
}

// Client-side checks prevent malformed overrides before the device validates them.
$('custom-form').addEventListener('submit', async event => {
    event.preventDefault();
    clearFieldErrors();
    $('custom-error').hidden = true;
    const name = $('custom-name').value.trim(), scientific = $('custom-scientific').value.trim();
    let first = null;

    function report(input, error, text) {
        invalid(input, error, text);
        first ||= input;
    }

    if (!name || new TextEncoder().encode(name).length > 47) {
        report($('custom-name'), $('custom-name').nextElementSibling, 'Escribe un nombre de hasta 47 bytes.');
    }

    if (new TextEncoder().encode(scientific).length > 63) {
        report($('custom-scientific'), $('custom-scientific').nextElementSibling, 'Máximo 63 bytes.');
    }

    const overrides = {
        name,
        scientific_name: scientific
    };
    // Effective values include the template; overrides include only user changes.
    const effective = {};

    for (const field of fields) {
        const raw = field.input.value, numeric = raw === '' ? null : Number(raw), scaled = numeric === null ? null : numeric * field.factor;
        const temporal = field.path[0] === 'persistence';
        const value = scaled !== null && temporal && Math.abs(scaled - Math.round(scaled)) <= 1e-6 ? Math.round(scaled) : scaled;
        const parameter = field.path[0] === 'persistence' ? field.path[1] : field.path[0];

        if (field.input.validity.badInput || value !== null && !Number.isFinite(value)) {
            report(field.input, field.error, 'Introduce un número válido.');
        }
        else if (value !== null && temporal && (value <= 0 || !Number.isSafeInteger(value) || value > (parameter === 'daily_light' ? 49710 : 4294967295))) {
            report(field.input, field.error, 'Usa una duración positiva que equivalga a segundos enteros.');
        }
        else if (value !== null && !temporal && (parameter === 'soil_moisture' && (value < 0 || value > 100) || (parameter === 'light' || parameter === 'daily_light') && value < 0)) {
            report(field.input, field.error, parameter === 'soil_moisture' ? 'Porcentaje entre 0 y 100.' : 'El valor no puede ser negativo.');
        }

        setPath(effective, field.path, value);

        if (!baseProfile || value !== pathValue(baseProfile, field.path)) {
            setPath(overrides, field.path, value);
        }
    }

    for (const parameter of Object.keys(parameters)) {
        const entries = Object.keys(limits).map(key => ({
            key,
            value: effective[parameter][key]
        })).filter(item => item.value !== null);

        for (let i = 1; i < entries.length; i++) {
            if (entries[i].value < entries[i - 1].value || entries[i].value === entries[i - 1].value && (entries[i].key.startsWith('critical') || entries[i - 1].key.startsWith('critical'))) {
                const field = fields.find(item => item.path.join('.') === `${parameter}.${entries[i].key}`);
                report(field.input, field.error, 'Revisa el orden: crítico mín. < óptimo mín. ≤ óptimo máx. < crítico máx.');
            }
        }
    }

    if (first) {
        first.focus();
        return;
    }

    if (await perform('/custom-profiles', 'POST', {
        base_slug: baseProfile?.slug || null,
        overrides,
        confirm_new_monitoring_context: true
    }, name)) {
        $('custom-dialog').close();
        location.hash = '#plant';
    }
});

$('preferences-form').addEventListener('input', () => {
    preferencesDirty = true;
});

$('preferences-form').addEventListener('submit', async event => {
    event.preventDefault();
    const name = $('preference-name').value.trim();

    if (!name || new TextEncoder().encode(name).length > 47) {
        message('El nombre debe ocupar entre 1 y 47 bytes UTF-8.');
        return;
    }

    await perform('/preferences', 'PATCH', { plant_name: name });
});

window.addEventListener('monitoring-update', event => {
    const previous = latest;
    latest = event.detail;

    if (previous && previous.boot_id !== latest.boot_id) {
        preferencesDirty = false;
        cached.delete('custom');
        clearErrors();
    }

    if (!preferencesDirty) {
        $('preference-name').value = latest.preferences.plant_name;
    }

    if (!previous || previous.profile.generation !== latest.profile.generation || previous.boot_id !== latest.boot_id) {
        cached.delete('custom');
        renderCatalogue();
    }
});

function route() {
    clearErrors();

    if (location.hash === '#species') {
        profiles().catch(() => { });
    }
}

window.addEventListener('hashchange', route);
route();

// Device settings: separate persistent device preferences from volatile plant context.
// Epochs discard old replies when a new settings action starts.
let deviceSettingsData = null;
let settingsLoading = false;
let settingsSending = false;
let settingsPending = null;
let settingsZoneDirty = false;
let settingsClockBase = 0;
let settingsEpoch = 0;
let requestedTimezone = null;

function settingsNotice(text) {
    const el = $('settings-status');
    el.textContent = text;
    el.hidden = !text;
}

function settingsControls(enabled) {
    const available = enabled && !settingsSending && !settingsPending;

    for (const id of ['settings-wifi', 'settings-timezone', 'settings-save-time', 'settings-reset']) {
        $(id).disabled = !available;
    }
}

/** Advance the last reported device time locally until it needs refreshing. */
function settingsClock() {
    const utc = deviceSettingsData?.utc_ms;
    const elapsed = performance.now() - settingsClockBase;

    if (!utc || elapsed > 30000) {
        $('settings-clock').textContent = 'Hora no sincronizada';
        return;
    }

    const zone = deviceSettingsData.timezone;
    const fixed = /^UTC([+-])(\d{2}):(\d{2})$/.exec(zone);

    const offset = fixed
        ? (Number(fixed[2]) * 60 + Number(fixed[3])) * (fixed[1] === '-' ? -1 : 1)
        : 0;

    $('settings-clock').textContent = new Intl.DateTimeFormat('es-ES', {
        timeZone: fixed ? 'UTC' : zone,
        dateStyle: 'medium',
        timeStyle: 'short'
    }).format(new Date(utc + elapsed + offset * 60000));
}

/** Refresh real-device settings without overwriting an edited timezone. */
async function refreshDeviceSettings() {
    if (location.hash !== '#settings' || settingsLoading || settingsSending) {
        return;
    }

    if (!latest) {
        return;
    }

    if (latest.source === 'MOCK') {
        $('settings-ssid').textContent = 'Modo simulación';
        $('settings-clock').textContent = 'Hora del dispositivo no disponible';
        settingsControls(false);
        settingsNotice('Los ajustes de red y hora están disponibles en el dispositivo real.');
        return;
    }

    settingsLoading = true;
    const epoch = settingsEpoch;

    try {
        const data = await request('/settings');

        if (epoch !== settingsEpoch) {
            return;
        }

        const previousBoot = deviceSettingsData?.boot_id;
        deviceSettingsData = data;
        settingsClockBase = performance.now();
        $('settings-ssid').textContent = data.ssid ? `Red actual: ${data.ssid}` : 'Red no disponible';

        if (previousBoot && previousBoot !== data.boot_id) {
            settingsPending = null;
            settingsZoneDirty = false;
            settingsNotice('Dispositivo conectado.');
        }

        if (!settingsZoneDirty) {
            $('settings-timezone').value = data.timezone;
        }

        settingsClock();

        if (settingsPending && data.status === 'FAILED') {
            settingsPending = null;
            settingsZoneDirty = false;
            $('settings-timezone').value = data.timezone;
            settingsNotice('No se pudo completar la operación. Revisa la configuración antes de repetirla.');
        }
        else if (settingsPending === 'timezone' && data.status === 'SUCCEEDED') {
            settingsPending = null;
            settingsZoneDirty = false;
            $('settings-timezone').value = data.timezone;
            settingsNotice(data.timezone === requestedTimezone ? 'Zona horaria guardada.' : 'La zona horaria actual no coincide con la solicitada.');
        }

        settingsControls(!['QUEUED', 'RUNNING'].includes(data.status));
    }
    catch (error) {
        if (epoch !== settingsEpoch) {
            return;
        }

        settingsControls(false);

        if (!settingsPending) {
            settingsNotice('No se pudo consultar la configuración del dispositivo.');
        }
    }
    finally {
        settingsLoading = false;
    }
}

/** Submit a settings action once and wait for device-reported status. */
async function changeDeviceSettings(action, extra = {}) {
    if (!deviceSettingsData || settingsSending || settingsPending || latest?.source === 'MOCK') {
        return;
    }

    settingsSending = true;
    settingsEpoch++;
    requestedTimezone = extra.timezone || null;
    settingsControls(false);

    const instructions = action === 'wifi'
        ? 'Conéctate a TErraBuddy-Setup con la clave que aparece en el OLED y abre http://192.168.4.1/.'
        : 'El dispositivo se reiniciará. Conéctate a TErraBuddy-Setup siguiendo las instrucciones del OLED.';

    try {
        await request('/settings', {
            method: 'POST',
            body: {
                expected_boot_id: deviceSettingsData.boot_id,
                action,
                ...extra
            }
        });

        settingsPending = action;
        settingsNotice(action === 'timezone' ? 'Guardando zona horaria…' : `Solicitud aceptada. ${instructions}`);
    }
    catch (error) {
        settingsNotice(action === 'timezone' ? 'No se pudo confirmar el cambio. Consulta la zona horaria antes de repetirlo.'
            : `No se pudo confirmar la solicitud. Si aparece el portal, sigue estas instrucciones: ${instructions}`);
        // Do not automatically retry potentially destructive operations.
    }
    finally {
        settingsSending = false;
        refreshDeviceSettings();
    }
}

$('settings-timezone').addEventListener('change', () => {
    settingsZoneDirty = true;
});

$('settings-time-form').addEventListener('submit', event => {
    event.preventDefault();
    changeDeviceSettings('timezone', { timezone: $('settings-timezone').value });
});

$('settings-wifi').addEventListener('click', () => {
    if (window.confirm('Se perderá temporalmente la conexión. Podrás configurar otra red desde el portal WiFi del dispositivo. ¿Continuar?')) {
        changeDeviceSettings('wifi', { confirm: true });
    }
});

$('settings-reset').addEventListener('click', () => {
    if (window.confirm('Se borrarán la configuración WiFi, la zona horaria, el historial persistente y la personalización. Los registros experimentales se conservan. ¿Restablecer TErraBuddy?')) {
        changeDeviceSettings('reset', { confirm: true });
    }
});

window.addEventListener('hashchange', refreshDeviceSettings);

window.addEventListener('monitoring-update', () => {
    if (location.hash === '#settings' && (!deviceSettingsData || deviceSettingsData.boot_id !== latest.boot_id)) {
        refreshDeviceSettings();
    }
});

setInterval(refreshDeviceSettings, 3000);

setInterval(() => {
    if (location.hash === '#settings' && deviceSettingsData) {
        settingsClock();
    }
}, 1000);

refreshDeviceSettings();
