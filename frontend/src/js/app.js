// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file app.js @brief Render monitoring views and connection states from backend snapshots. */

import { MonitorClient, fetchJSON } from './api.js';
import { STATES, renderExpression } from './expressions.js';
import { plantArtwork } from './manage.js';

const $ = id => document.getElementById(id);
const number = new Intl.NumberFormat('es-ES', { maximumFractionDigits: 0 });
const decimal = new Intl.NumberFormat('es-ES', {
    minimumFractionDigits: 1,
    maximumFractionDigits: 1
});
const severity = {
    OPTIMAL: 'En buen rango',
    MILD: 'Desviación leve',
    MODERATE: 'Riesgo moderado',
    SEVERE: 'Riesgo elevado',
    CRITICAL: 'Riesgo crítico',
    UNKNOWN: 'Sin evaluación'
};

const metrics = [
    {
        key: 'temperature',
        label: 'Temperatura',
        unit: '°C',
        icon: 'temperature',
        column: 'left',
        detail: ''
    },
    {
        key: 'soil_moisture',
        label: 'Humedad del suelo',
        unit: '%',
        icon: 'drop',
        column: 'left',
        detail: 'Índice relativo, no volumétrico.'
    },
    {
        key: 'light',
        label: 'Luz instantánea',
        unit: 'lux',
        icon: 'sun',
        column: 'right',
        detail: ''
    },
    {
        key: 'air_humidity',
        label: 'Humedad del aire',
        unit: '%',
        icon: 'air',
        column: 'right',
        detail: 'Fuera de la evaluación GPSAM.'
    },
];

const alertLabels = {
    COLD: 'Temperatura baja',
    HOT: 'Temperatura elevada',
    DRY_SOIL: 'El suelo necesita atención',
    WET_SOIL: 'Exceso de humedad en el suelo',
    EXCESS_LIGHT: 'Luz instantánea excesiva',
    DAILY_LOW_LIGHT: 'Exposición diaria insuficiente',
    DAILY_EXCESS_LIGHT: 'Exposición diaria excesiva'
};
// Concise care excerpts from the reviewed, separately retained frontend/care/*.json files.
// Education is static and never changes GPSAM or real-time recommendations.
const CARE = {
    aloe: [
        'Ventanas luminosas y terrazas protegidas del frío.',
        'Cuando el sustrato esté completamente seco; dejar escurrir.',
        'Iluminación abundante; sol directo tras adaptación.\n\n Temperaturas cálidas y ambiente seco.',
        'Tóxica para perros y gatos.',
        'El gel del interior de sus hojas se utiliza habitualmente en productos cosméticos y para el cuidado de la piel.'
    ],
    boston_fern: [
        'Interiores luminosos o exteriores protegidos.',
        'Cuando la superficie del sustrato comience a secarse, sin encharcar.',
        'Luz indirecta.\n\n Temperaturas suaves y ambiente húmedo; evitar corrientes frías.',
        'No es tóxico para perros ni gatos.',
        'Los helechos no producen flores ni semillas. Se reproducen mediante esporas, visibles como pequeños puntos marrones en el reverso de sus frondas.'
    ],
    jade: [
        'Espacios luminosos y terrazas protegidas de las heladas.',
        'Dejar secar el sustrato entre riegos; reducir en meses fríos.',
        'Iluminación abundante; sol directo tras adaptación.\n\n Temperaturas suaves y ambiente seco.',
        'Tóxica para perros y gatos.',
        'También se conoce como planta del dinero y, en algunas culturas, se considera un símbolo de prosperidad y buena suerte.'
    ],
    monstera: [
        'Salones luminosos y espacios amplios.',
        'Dejar secar la capa superficial; evitar agua estancada.',
        'Luz indirecta abundante.\n\n Temperaturas cálidas y humedad ambiental moderada o alta.',
        'Tóxica para perros y gatos.',
        'En su hábitat natural utiliza sus raíces aéreas para trepar por los troncos de los árboles en busca de luz.'
    ],
    peace_lily: [
        'Dormitorios, salones o baños con luz natural.',
        'Sustrato ligeramente húmedo; dejar secar la superficie entre riegos.',
        'Luz indirecta; con poca luz florece menos.\n\n Ambientes cálidos y humedad elevada.',
        'Tóxico para perros y gatos.',
        'Lo que parece una gran flor blanca es en realidad una hoja modificada llamada espata, que rodea sus pequeñas flores.'
    ],
    philodendron: [
        'Estanterías, macetas colgantes o con tutor.',
        'Dejar secar la superficie; evitar sequedad prolongada y encharcamiento.',
        'Luz indirecta; tolera menor iluminación.\n\n Temperaturas cálidas y ambientes moderadamente húmedos.',
        'Tóxico para perros y gatos.',
        'Su nombre procede del griego y significa «amante de los árboles», haciendo referencia a su naturaleza trepadora.'
    ],
    pothos: [
        'Estanterías, macetas colgantes o con tutor.',
        'Dejar secar la superficie; evitar el exceso de agua.',
        'Luz indirecta.\n\n Temperaturas suaves; se adapta a ambientes del hogar.',
        'Tóxico para perros y gatos.',
        'Es muy fácil de reproducir mediante esquejes. Un fragmento de tallo con un nudo puede desarrollar raíces en agua.'
    ],
    rubber_plant: [
        'Salones luminosos y espacios amplios.',
        'Dejar secar parcialmente; evitar tierra constantemente mojada.',
        'Luz indirecta abundante.\n\n Temperaturas cálidas y humedad moderada; condiciones estables.',
        'Tóxico para perros y gatos.',
        'Su nombre hace referencia al látex que produce, utilizado antiguamente para obtener caucho natural.'
    ],
    snake_plant: [
        'Dormitorios, oficinas y salones.',
        'Dejar secar completamente; necesita poca agua en invierno.',
        'Luz indirecta; tolera iluminación reducida.\n\n Temperaturas cálidas y ambiente seco.',
        'Tóxica para perros y gatos.',
        'Puede captar dióxido de carbono durante la noche, una adaptación que le permite reducir la pérdida de agua.'
    ],
    spider_plant: [
        'Macetas colgantes y espacios luminosos.',
        'Cuando la superficie comience a secarse; tolera sequías cortas.',
        'Luz indirecta.\n\n Temperaturas suaves y humedad ambiental moderada.',
        'No es tóxica para perros ni gatos.',
        'Produce pequeñas plantas hijas en los extremos de sus tallos, que pueden separarse y plantar en nuevas macetas.'
    ],
};

const careTopics = [
    ['Ubicación', 'plant'],
    ['Riego', 'drop'],
    ['Luz y ambiente', 'sun'],
    ['Mascotas', 'leaf'],
    ['¿Sabías que...?', 'spark']
];
// Last accepted snapshot and its receipt times drive offline and stale displays.
let snapshot = null;
let receivedAt = null;
let receivedMonotonic = null;
let connected = false;
let mock = false;
let transportError = '';
let previewState = 'HAPPY';
let lastAnnouncement = '';
let scenarioId = 'happy';
// Browser-local watering records are scoped to a boot and profile generation.
const WATERING_KEY = 'terrabuddy.last-watering.v1';
let lastWatering = null;

/** Identify the current monitoring context for local watering records. */
function contextId(data) {
    return `${data.boot_id}:${data.profile.generation}`;
}

function wateringLabel(timestamp) {
    if (!Number.isFinite(timestamp) || timestamp > Date.now()) {
        return 'Sin registro de riego';
    }

    const date = new Date(timestamp), now = new Date();
    const day = value => Date.UTC(value.getFullYear(), value.getMonth(), value.getDate());
    const days = Math.round((day(now) - day(date)) / 86400000);
    return days === 0 ? 'Regada hoy' : days === 1 ? 'Regada hace 1 día' : `Regada hace ${days} días`;
}

function renderWatering() {
    $('watering-last').textContent = lastWatering ? wateringLabel(lastWatering.timestamp) : 'Sin registro de riego';
}

/** Restore only a watering record belonging to the current context. */
function syncWatering(data) {
    try {
        const saved = JSON.parse(localStorage.getItem(WATERING_KEY));

        if (saved && saved.context === contextId(data) && Number.isFinite(saved.timestamp)) {
            lastWatering = saved;
        }
        else {
            lastWatering = null;

            if (saved) {
                localStorage.removeItem(WATERING_KEY);
            }
        }
    }
    catch {
        lastWatering = null;
    }

    renderWatering();
}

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

/** Avoid repeating identical screen-reader announcements on each poll. */
function announce(message) {
    if (lastAnnouncement !== message) {
        $('announcer').textContent = message;
        lastAnnouncement = message;
    }
}

function timeAgo(ms) {
    if (ms === null) {
        return 'Sin lectura';
    }

    const seconds = Math.max(0, Math.floor(ms / 1000));

    if (seconds < 5) {
        return 'ahora';
    }

    if (seconds < 60) {
        return `hace ${seconds} s`;
    }

    return `hace ${Math.floor(seconds / 60)} min`;
}

// Keep references to metric cards so each snapshot can update them in place.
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
    cards.set(metric.key, {
        card,
        digits,
        label,
        badgeIcon,
        age,
        detail
    });
}

/** Display reading freshness and backend risk labels without recalculating risk. */
function renderMeasurements() {
    const elapsed = receivedMonotonic === null ? 0 : performance.now() - receivedMonotonic;

    for (const metric of metrics) {
        const { card, digits, label, badgeIcon, age, detail } = cards.get(metric.key);
        const reading = snapshot?.measurements[metric.key];
        const risk = snapshot?.assessments[metric.key];
        const sampleAge = reading?.sample_age_ms === null || !reading ? null : reading.sample_age_ms + elapsed;
        const expired = reading?.status === 'OK' && sampleAge > reading.max_age_ms;
        const status = !connected ? 'OFFLINE' : expired ? 'STALE' : reading?.status;
        const usable = status === 'OK';
        let level = 'UNKNOWN';
        let text = {
            OFFLINE: receivedAt ? 'Sin conexión' : 'Esperando datos',
            WAIT: 'Primera lectura',
            ERROR: 'No disponible',
            STALE: 'Lectura antigua',
            DISABLED: 'Desactivado'
        }[status] || 'Sin evaluación';
        let mark = ['ERROR', 'STALE'].includes(status) ? 'alert' : 'clock';

        if (usable) {
            if (metric.key === 'air_humidity') {
                level = 'NEUTRAL';
                text = 'Solo observación';
                mark = 'air';
            }
            else {
                level = risk.adjusted_level;
                text = severity[level];

                if (level === 'OPTIMAL' && risk.deviation !== 'NONE')
                    {
                    text = 'Desviación pequeña';
                }

                if (risk.reason === 'DAILY_ASSESSMENT_REQUIRED') {
                    text = 'Ver exposición diaria';
                }
                else if (level === 'UNKNOWN' &&
                    risk.reason === 'THRESHOLD_UNKNOWN' &&
                    ['BELOW', 'ABOVE'].includes(risk.deviation)) {

                    level = risk.attention_due ? 'UNQUANTIFIED_DUE' : 'UNQUANTIFIED';

                    text = risk.attention_due
                        ? 'Necesita atención'
                        : risk.deviation === 'BELOW'
                            ? 'Por debajo del óptimo'
                            : 'Por encima del óptimo';
                }

                mark = level === 'OPTIMAL'
                    ? 'check'
                    : level === 'UNKNOWN'
                        ? 'clock'
                        : 'alert';
            }
        }

        card.dataset.level = level;
        card.dataset.status = status;
        digits.textContent = usable ? (metric.key === 'temperature' ? decimal : number).format(reading.value) : '—';
        label.textContent = text;
        badgeIcon.firstElementChild.setAttribute('href', `assets/icons.svg#${mark}`);
        age.textContent = sampleAge === null ? 'Sin muestra' : timeAgo(sampleAge);
        detail.textContent = status === 'STALE' ? 'Esperando una muestra reciente.' : status === 'ERROR' ? 'Lectura del sensor no válida.' : usable && risk?.reason === 'DAILY_ASSESSMENT_REQUIRED' ? 'El déficit depende de la exposición diaria.' : metric.detail;
        card.dataset.baseDetail = detail.textContent;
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
    notice.textContent = 'Sin conexión, revisa los ajustes y la conectividad de la red';
}

/** Present the device state or explain missing coverage and disconnection. */
function renderState() {
    const state = snapshot?.plant.state || 'UNKNOWN';
    const copy = STATES[state];
    renderExpression($('plant-face'), state);
    $('state-badge').parentElement.dataset.state = state;
    $('state-badge').hidden = connected || !snapshot;

    if (snapshot) {
        $('plant-name').textContent = snapshot.preferences.plant_name;
        $('species-name').textContent = snapshot.profile.name;
        $('species-name').title = snapshot.profile.scientific_name;

        const art = plantArtwork(
            snapshot.profile.user_defined
                ? 'custom'
                : snapshot.profile.slug
        );

        for (const prefix of ['plant', 'preview']) {
            const svg = $(`${prefix}-species-illustration`);

            svg.querySelector('use').setAttribute('href', art.symbol);

            svg.setAttribute(
                'aria-label',
                `Ilustración de ${snapshot.profile.name} en una maceta`
            );
        }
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

        if (reasons.includes('MEASUREMENT_UNAVAILABLE')) {
            message = 'Datos insuficientes.';
            detail = 'Comprueba los sensores.';
        }
        else if (reasons.includes('MEASUREMENT_STALE')) {
            message = 'Esperando nuevas mediciones.';
            detail = 'Las alertas activas se conservan.';
        }
        else if (reasons.includes('CLOCK_UNAVAILABLE')) {
            detail = 'Sin reloj UTC: exposición diaria no disponible.';
        }
        else if (reasons.includes('INITIAL_ACQUISITION')) {
            message = 'Recopilando datos.';
            detail = '';
        }
        else if (reasons.includes('DAILY_HISTORY_UNAVAILABLE')) {
            message = 'Evaluando el entorno.';
            detail = 'Se necesita un día completo de luz válido.';
        }
        else if (reasons.includes('THRESHOLD_UNKNOWN')) {
            detail = 'Faltan límites conocidos en el perfil.';
        }
    }

    if (snapshot.plant.transition_pending) {
        detail += ' Cambio de estado en confirmación.';
    }

    $('state-badge').textContent = '';
    $('state-message').textContent = message;
    $('state-description').textContent = detail.trim();
    $('state-description').hidden = !detail.trim();
}

/** Show only backend-confirmed daily light totals and attention status. */
function renderDaily() {
    const day = snapshot?.daily_light;
    $('daily-current').textContent = connected && day?.current ? number.format(day.current.lux_hours) : '—';
    $('daily-previous').textContent = connected && day?.previous.available ? number.format(day.previous.lux_hours) : '—';
    $('daily-coverage').textContent = !connected ? 'Sin conexión' : day.previous.available ? '24 h de cobertura válida' : 'Sin día completo válido';
    let summary = 'Esperando información de exposición.';

    if (!connected) {
        summary = 'La exposición no se actualiza sin conexión.';
    }
    else if (!day.clock_available) {
        summary = 'Esperando un reloj UTC válido. No es un fallo del sensor de luz.';
    }
    else if (!day.previous.available) {
        summary = 'Recogiendo historial. Un día incompleto no confirma falta de luz.';
    }
    else if (day.previous.attention_due) {
        summary = day.previous.deviation === 'BELOW' ? 'La falta de luz diaria persiste: necesita atención.' : 'El exceso de luz diaria persiste: necesita atención.';
    }
    else if (day.previous.deviation === 'BELOW') {
        summary = 'Ayer hubo menos luz de la prevista. El backend sigue observando su persistencia.';
    }
    else if (day.previous.deviation === 'ABOVE') {
        summary = 'Ayer hubo más luz de la prevista. El backend sigue observando su persistencia.';
    }
    else {
        summary = 'Ayer: exposición en buen rango.';
    }

    $('daily-summary').textContent = summary;
}

/** Preserve active-alert context when current measurements are unavailable. */
function renderAlerts() {
    const list = $('alerts-list');
    const active = snapshot?.alerts.filter(item => item.active) || [];
    list.replaceChildren();

    for (const [key, conditions] of Object.entries({
        temperature: ['COLD', 'HOT'],
        soil_moisture: ['DRY_SOIL', 'WET_SOIL'],
        light: ['EXCESS_LIGHT']
    })) {
        const { card, detail } = cards.get(key);
        const related = active.filter(alert => conditions.includes(alert.condition));
        const description = related.map(alert => `${alertLabels[alert.condition]} · ${!connected ? 'Última alerta activa, sin conexión.' : !alert.data_known ? 'Alerta activa; datos actuales no disponibles, no resuelta.' : alert.recovering ? 'Recuperación en confirmación.' : 'Alerta activa.'}`).join(' ');
        detail.textContent = [card.dataset.baseDetail || '', description].filter(Boolean).join(' ');
        detail.hidden = !detail.textContent;
        card.classList.toggle('has-alert', related.length > 0);
    }

    const dailyAlerts = active.filter(alert => alert.source === 'DAILY_LIGHT');
    $('daily-title').textContent = dailyAlerts.length ? 'Exposición diaria · alerta activa' : 'Exposición diaria';
    $('daily-title').closest('.daily-strip').classList.toggle('has-alert', dailyAlerts.length > 0);

    if (!active.length) {
        const row = element('div', `alert-row ${connected ? 'quiet' : 'neutral'}`);
        row.append(icon(connected ? 'check' : 'clock'), element('span', '', connected ? 'Sin alertas ambientales activas.' : 'No se pueden confirmar nuevas alertas sin datos actuales.'));
        list.append(row);
        return;
    }

    if (!connected) {
        list.append(element('p', 'alert-summary', 'Las alertas corresponden a la última actualización.'));
    }
}

/** Show static species care notes separately from live assessment. */
function renderCare() {
    const section = $('care-section'), advice = connected && snapshot && CARE[snapshot.profile.slug];
    section.hidden = !advice;

    if (!advice) {
        return;
    }

    if (section.dataset.slug === snapshot.profile.slug) {
        return;
    }

    section.dataset.slug = snapshot.profile.slug;
    $('care-title').textContent = `Cuidados de ${snapshot.profile.name}`;
    $('care-items').replaceChildren();

    advice.forEach((value, index) => {
        if (!value) {
            return;
        }

        const item = element('article', 'care-item');
        const heading = element('h3', '', careTopics[index][0]);
        heading.prepend(icon(careTopics[index][1]));
        item.append(heading, element('p', '', value));
        $('care-items').append(item);
    });
}

function render() {
    renderConnection();
    renderMeasurements();
    renderState();
    renderDaily();
    renderAlerts();
    renderCare();
}

// One polling client distributes validated updates to monitoring and management.
const client = new MonitorClient(data => {
    // An older result from the same boot must not replace a newer snapshot.
    if (snapshot && snapshot.boot_id === data.boot_id && data.sequence < snapshot.sequence) {
        return;
    }

    const wasConnected = connected;
    const previousState = snapshot?.plant.state;
    snapshot = data;
    mock = data.source === 'MOCK';
    $('demo-button').hidden = !mock;
    $('demo-button').disabled = mock && !$('scenario-select').options.length;
    connected = true;
    transportError = '';
    receivedAt = Date.now();
    receivedMonotonic = performance.now();
    render();
    syncWatering(data);
    window.dispatchEvent(new CustomEvent('monitoring-update', { detail: data }));

    if (!wasConnected || previousState !== data.plant.state) {
        announce(`Datos ${mock ? 'simulados ' : ''}actualizados. ${STATES[data.plant.state].label}.`);
    }
}, error => {
    connected = false;
    transportError = error.message;
    render();
    announce('No se puede actualizar la monitorización. Reintentando conexión.');
});

/** Switch hash-based views and keep navigation state accessible. */
function route() {
    const routeName = location.hash.slice(1);
    const name = ['plant', 'species', 'personalise', 'settings', 'about'].includes(routeName) ? routeName : 'plant';

    document.querySelectorAll('.view').forEach(view => {
        view.hidden = view.id !== `${name}-view`;
    });

    document.querySelectorAll('.navigation a').forEach(link => {
        if (link.hash === `#${name}`) {
            link.setAttribute('aria-current', 'page');
        }
        else {
            link.removeAttribute('aria-current');
        }
    });

    const titles = {
        plant: 'Mi planta',
        species: 'Especies',
        personalise: 'Vista previa',
        settings: 'Ajustes',
        about: 'Acerca de'
    };
    document.title = `${titles[name]} · TErraBuddy`;

    if (name === 'personalise') {
        renderPreview();
    }

    if (name === 'about') {
        document.querySelectorAll('[data-about-expression]').forEach(svg => {
            renderExpression(svg, svg.dataset.aboutExpression);
        });
    }

    if (name === 'about') {
        $('about-button').setAttribute('aria-current', 'page');
    }
    else {
        $('about-button').removeAttribute('aria-current');
    }
}

window.addEventListener('hashchange', () => {
    route();
    $('main').focus({ preventScroll: true });
    window.scrollTo(0, 0);
});

/** Update the browser-only expression preview without changing device state. */
function renderPreview() {
    renderExpression($('preview-face'), previewState);
    $('preview-message').textContent = STATES[previewState].message;
    $('preview-description').textContent = STATES[previewState].detail;
    $('preview-description').hidden = !STATES[previewState].detail;

    document.querySelectorAll('[data-preview-state]').forEach(button => {
        button.setAttribute('aria-pressed', String(button.dataset.previewState === previewState));
        renderExpression(button.querySelector('svg'), button.dataset.previewState);
    });
}

for (const [state, copy] of Object.entries(STATES)) {
    const button = element('button', 'state-option');
    button.type = 'button';
    button.dataset.previewState = state;
    const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
    svg.setAttribute('viewBox', '0 0 128 128');
    svg.setAttribute('aria-hidden', 'true');
    button.append(svg, document.createTextNode(copy.label));

    button.addEventListener('click', () => {
        previewState = state;
        renderPreview();
    });

    $('preview-states').append(button);
}

document.querySelectorAll('[data-close]').forEach(button => button.addEventListener('click', () => button.closest('dialog').close()));

function showInfo(title, content) {
    $('info-title').textContent = title;
    $('info-content').textContent = content;
    $('info-dialog').showModal();
}

$('water-button').addEventListener('click', () => {
    if (!connected || !snapshot) {
        showInfo('Sin conexión', 'Espera a que se actualice el contexto de la planta antes de registrar un riego.');
        return;
    }

    $('watering-dialog').showModal();
});

$('cancel-watering').addEventListener('click', () => $('watering-dialog').close());

$('confirm-watering').addEventListener('click', () => {
    if (!connected || !snapshot) {
        $('watering-dialog').close();
        return;
    }

    const record = {
        context: contextId(snapshot),
        timestamp: Date.now()
    };

    try {
        localStorage.setItem(WATERING_KEY, JSON.stringify(record));
        lastWatering = record;
        renderWatering();
        $('watering-dialog').close();
        announce('Riego registrado en este navegador.');
    }
    catch {
        $('watering-dialog').close();
        showInfo('No se pudo guardar el riego', 'El navegador no permite almacenar el registro local.');
    }
});

for (const id of ['demo-button']) {
    $(id).addEventListener('click', () => {
        $('scenario-select').value = scenarioId;
        $('scenario-dialog').showModal();
    });
}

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

document.addEventListener('visibilitychange', () => {
    if (!document.hidden) {
        client.refresh();
    }
});

window.addEventListener('online', () => client.refresh());

window.addEventListener('offline', () => {
    connected = false;
    transportError = 'OFFLINE';
    render();
});

/** Detect mock mode, populate scenarios and start monitoring. */
async function start() {
    render();
    renderPreview();
    route();

    try {
        const device = await fetchJSON('/api/v1/device', { signal: AbortSignal.timeout(4500) });
        mock = device.mode === 'MOCK';
        $('demo-button').hidden = !mock;
        $('demo-button').disabled = true;

        if (mock) {
            const data = await fetchJSON('/dev/scenarios', { signal: AbortSignal.timeout(4500) });

            for (const scenario of data.scenarios) {
                const option = element('option', '', scenario.label);
                option.value = scenario.id;
                $('scenario-select').append(option);
            }

            const requested = new URL(location.href).searchParams.get('scenario');

            if (data.scenarios.some(item => item.id === requested)) {
                scenarioId = requested;
            }

            $('demo-button').hidden = false;
            $('demo-button').disabled = false;
        }
    }
    catch {
    }

    client.refresh(mock ? scenarioId : null);

    setInterval(() => {
        renderConnection();
        renderMeasurements();
        renderAlerts();
        renderWatering();
    }, 1000);
}

start();
