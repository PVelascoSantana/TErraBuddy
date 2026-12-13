// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file api.js @brief Validate device responses and poll monitoring data without deriving assessments. */

import { STATES } from './expressions.js';

// Allowed backend enums; unknown values must not silently become valid readings.
const LEVELS = new Set(['OPTIMAL', 'MILD', 'MODERATE', 'SEVERE', 'CRITICAL', 'UNKNOWN']);
const STATUS = new Set(['OK', 'WAIT', 'ERROR', 'STALE', 'DISABLED']);
const DEVIATIONS = new Set(['NONE', 'ABOVE', 'BELOW', 'UNKNOWN']);
const numeric = value => typeof value === 'number' && Number.isFinite(value);
const nullableNumber = value => value === null || numeric(value);
const text = value => typeof value === 'string';
const object = value => value !== null && typeof value === 'object' && !Array.isArray(value);

function require(condition) {
    if (!condition) {
        throw new Error('INVALID_RESPONSE');
    }
}

/** Reject malformed monitoring snapshots before they reach the UI. */
export function validateSnapshot(data) {
    require(object(data) && data.api_version === 1 && text(data.boot_id) && numeric(data.sequence) && numeric(data.uptime_ms));
    require(['MOCK', 'DEVICE'].includes(data.source));
    require(object(data.profile) && ['slug', 'name', 'scientific_name', 'hash'].every(key => text(data.profile[key])) && numeric(data.profile.generation));
    require(object(data.preferences) && text(data.preferences.plant_name));
    require(object(data.plant) && Object.hasOwn(STATES, data.plant.state) && typeof data.plant.coverage_adequate === 'boolean' && Array.isArray(data.plant.coverage_reasons));
    require(data.plant.pending_state === null || Object.hasOwn(STATES, data.plant.pending_state));
    require(object(data.clock) && typeof data.clock.available === 'boolean' && nullableNumber(data.clock.utc_s));

    for (const key of ['temperature', 'air_humidity', 'soil_moisture', 'light']) {
        const reading = data.measurements?.[key];
        require(object(reading) && STATUS.has(reading.status) && nullableNumber(reading.value) && nullableNumber(reading.sample_age_ms) && numeric(reading.max_age_ms) && reading.max_age_ms > 0);
        require(reading.status === 'OK' ? numeric(reading.value) && numeric(reading.sample_age_ms) : reading.value === null);

        if (key !== 'air_humidity') {
            const risk = data.assessments?.[key];
            require(object(risk) && LEVELS.has(risk.adjusted_level) && LEVELS.has(risk.level) && DEVIATIONS.has(risk.deviation));
            require(nullableNumber(risk.score) && nullableNumber(risk.adjusted_score));
            require(risk.adjusted_level === 'UNKNOWN' ? risk.adjusted_score === null : numeric(risk.adjusted_score));
        }
    }

    require(object(data.daily_light) && typeof data.daily_light.clock_available === 'boolean');
    const current = data.daily_light.current;
    require(current === null || (object(current) && numeric(current.lux_hours) && numeric(current.covered_s)));
    const previous = data.daily_light.previous;
    require(object(previous) && typeof previous.available === 'boolean' && nullableNumber(previous.lux_hours) && DEVIATIONS.has(previous.deviation));
    require(previous.available ? numeric(previous.lux_hours) : previous.lux_hours === null);
    require(typeof previous.attention_due === 'boolean');
    require(Array.isArray(data.alerts) && data.alerts.length <= 7);

    for (const alert of data.alerts) {
        require(object(alert) && text(alert.condition) && typeof alert.active === 'boolean' && typeof alert.data_known === 'boolean' && typeof alert.recovering === 'boolean' && nullableNumber(alert.score));
    }

    require(object(data.display) && ['COMPANION', 'DIAGNOSTIC'].includes(data.display.mode));
    return data;
}

/** Fetch same-origin JSON, reporting unsuccessful HTTP responses as errors. */
export async function fetchJSON(path, { signal, headers = {} } = {}) {
    const response = await fetch(path, {
        signal,
        headers,
        cache: 'no-store',
        credentials: 'same-origin'
    });

    if (!response.ok) {
        throw new Error(`HTTP_${response.status}`);
    }

    return response.json();
}

/** Poll monitoring with a timeout, retry delay and generation-based cancellation. */
export class MonitorClient {
    constructor(onSnapshot, onError) {
        this.onSnapshot = onSnapshot;
        this.onError = onError;
        this.scenario = null;
        this.generation = 0;
        this.failures = 0;
    }

    /** Restart polling, optionally selecting a local mock scenario. */
    refresh(scenario = this.scenario) {
        this.scenario = scenario;
        this.generation += 1;
        this.controller?.abort();
        clearTimeout(this.timer);
        this.failures = 0;
        this.poll(this.generation);
    }

    /** Ignore replies from a superseded request before notifying the view. */
    async poll(generation) {
        const controller = new AbortController();
        this.controller = controller;
        const timeout = setTimeout(() => controller.abort(), 4500);

        try {
            const headers = this.scenario ? { 'X-Mock-Scenario': this.scenario } : {};
            const data = validateSnapshot(await fetchJSON('/api/v1/monitoring', {
                signal: controller.signal,
                headers
            }));

            if (generation !== this.generation) {
                return;
            }

            this.failures = 0;
            this.onSnapshot(data);
        }
        catch (error) {
            if (generation !== this.generation) {
                return;
            }

            this.failures += 1;
            this.onError(error);
        }
        finally {
            clearTimeout(timeout);

            if (generation === this.generation) {
                const delay = document.hidden ? 15000 : Math.min(15000, 2000 * 2 ** Math.min(this.failures, 3));
                this.timer = setTimeout(() => this.poll(generation), delay);
            }
        }
    }
}
