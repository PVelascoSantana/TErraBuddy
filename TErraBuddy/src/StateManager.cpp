// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file StateManager.cpp
 * @brief Implementation of the plant state machine.
 *
 * Stabilises plant states through entry and exit hysteresis,
 * switching margins and temporal confirmation.
 *
 * Critical conditions and transitions to UNKNOWN may bypass
 * the confirmation period.
 */

#include "include/StateManager.h"

namespace {

    /** @brief Maps an environmental deviation to a plant state. */
    PlantState stateFor(const PriorityEntry& e) {
        const bool below = e.deviation == Deviation::BELOW;

        if (!below && e.deviation != Deviation::ABOVE)
            return PlantState::UNKNOWN;

        switch (e.type) {
            case SensorType::TEMPERATURE:
                return below ? PlantState::COLD : PlantState::HOT;

            case SensorType::SOIL_MOISTURE:
                return below ? PlantState::THIRSTY : PlantState::OVERWATERED;

            case SensorType::LIGHT:
                // Light deficiency requires a daily exposure assessment
                if (below && e.source != PrioritySource::DAILY_LIGHT)
                    return PlantState::UNKNOWN;

                return below ? PlantState::LOW_LIGHT : PlantState::EXCESS_LIGHT;

            default:
                return PlantState::UNKNOWN;
        }
    }

    /** @brief Checks whether a condition qualifies for entry or retention. */
    bool eligible(const PriorityEntry& e, uint8_t threshold, bool retaining) {

        // Entry includes the threshold; retention requires exceeding it.
        // Reached temporal tolerances qualify independently of numerical risk.
        return stateFor(e) != PlantState::UNKNOWN &&
            (e.risk.individual.attentionDue || (e.risk.valid &&
            (retaining ? e.risk.score > threshold : e.risk.score >= threshold)));
    }

    /** @brief Checks whether a condition has a quantified critical risk. */
    bool critical(const PriorityEntry* e) {
        return e && e->risk.valid && e->risk.score >= 80;
    }

}

void StateManager::reset() {
    *this = StateManager{};
}

StateAssessment StateManager::update(const PriorityAssessment& p,
        uint32_t nowMs, bool coverageAdequate, bool isNight) {

    // Initialise the activation timestamp on the first update
    if (!initialized) {
        since = nowMs;
        initialized = true;
    }

    const PriorityEntry* candidate = nullptr;
    const PriorityEntry* incumbent = nullptr;

    // Find the highest-priority eligible candidate and the
    // highest-ranked condition supporting the current state
    for (uint8_t i = 0; i < p.count && i < 4; ++i) {
        const auto& e = p.ranked[i];

        if (!candidate && eligible(e, ENTER_SCORE, false))
            candidate = &e;

        if (!incumbent && stateFor(e) == current &&
            eligible(e, EXIT_SCORE, true))
            incumbent = &e;
    }

    // Select a default state according to coverage and nighttime
    // when no adverse candidate is eligible
    PlantState target = candidate ? stateFor(*candidate) :
        coverageAdequate ? (isNight ? PlantState::SLEEPING : PlantState::HAPPY)
                         : PlantState::UNKNOWN;

    // Apply hysteresis when the current adverse state remains eligible
    if (incumbent) {
        if (!candidate || stateFor(*candidate) == current)
            target = current;

        else if (!(critical(candidate) && !critical(incumbent))) {

            // Require a minimum switching margin when both risks
            // are quantified and no critical override applies
            if (incumbent->risk.valid && candidate->risk.valid &&
                int(candidate->risk.score) - int(incumbent->risk.score) < SWITCH_MARGIN)
                target = current;
        }
    }

    // UNKNOWN and newly dominant critical conditions bypass confirmation
    bool immediate = target == PlantState::UNKNOWN ||
        (candidate && target == stateFor(*candidate) &&
         critical(candidate) && !critical(incumbent));

    bool changed = false;

    if (target == current) {

        // Cancel pending transitions when the current state remains selected
        waiting = false;

    } else if (immediate) {

        // Apply an immediate state transition
        current = target;
        since = nowMs;
        waiting = false;
        changed = true;

    } else {

        // Start or restart confirmation when the candidate state changes
        if (!waiting || pending != target) {
            pending = target;
            pendingSince = nowMs;
            waiting = true;
        }

        // Unsigned subtraction supports millisecond counter rollover
        if (uint32_t(nowMs - pendingSince) >= CONFIRM_MS) {
            current = target;
            since = nowMs;
            waiting = false;
            changed = true;
        }
    }

    // Expose the consolidated state and any pending transition
    return {current, waiting ? pending : current, waiting,
            changed, coverageAdequate, since};
}
