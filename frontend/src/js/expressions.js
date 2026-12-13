// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file expressions.js @brief Map device states to labels and shared OLED SVG expressions. */

/** Device state copy shared by live monitoring and browser-only previews. */
export const STATES = {
    HAPPY: {
        label: '¡Estoy genial!',
        message: '¡Estoy genial!',
        detail: ''
    },
    THIRSTY: {
        label: 'Tengo sed',
        message: 'Tengo sed',
        detail: 'Comprueba el suelo antes de regar.'
    },
    OVERWATERED: {
        label: 'Demasiada agua',
        message: 'Demasiada agua',
        detail: 'Deja que el suelo se seque antes de volver a regar.'
    },
    HOT: {
        label: 'Tengo calor',
        message: 'Tengo calor',
        detail: 'Revisa la temperatura y las fuentes de calor cercanas.'
    },
    COLD: {
        label: 'Tengo frío',
        message: 'Tengo frío',
        detail: 'Revisa la temperatura y las corrientes de aire frío.'
    },
    LOW_LIGHT: {
        label: 'Necesito más luz',
        message: 'Necesito más luz',
        detail: 'Revisa la ubicación: la falta de luz diaria persiste.'
    },
    EXCESS_LIGHT: {
        label: 'Demasiada luz',
        message: 'Demasiada luz',
        detail: 'Busca una ubicación menos iluminada.'
    },
    SLEEPING: {
        label: 'Zzz...',
        message: 'Zzz...',
        detail: 'Es de noche. La monitorización continúa.'
    },
    UNKNOWN: {
        label: 'Estado indeterminado',
        message: 'Estado indeterminado',
        detail: ''
    },
};

/** Point an SVG at the matching face symbol, falling back to UNKNOWN. */
export function renderExpression(svg, state) {
    const safeState = Object.hasOwn(STATES, state) ? state : 'UNKNOWN';

    if (svg.dataset.state === safeState) {
        return;
    }

    svg.dataset.state = safeState;
    svg.setAttribute('aria-label', STATES[safeState].label);
    const use = document.createElementNS('http://www.w3.org/2000/svg', 'use');
    use.setAttribute('href', `assets/icons.svg#face-${safeState.toLowerCase().replaceAll('_', '-')}`);
    use.setAttribute('width', '128');
    use.setAttribute('height', '128');
    svg.replaceChildren(use);
}
