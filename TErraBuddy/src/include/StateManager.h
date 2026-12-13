// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file StateManager.h
 * @brief Plant state management and transition stabilisation.
 *
 * Converts ranked GPSAM assessments into stable plant states
 * using hysteresis and temporal transition confirmation.
 */

#pragma once

#include "PriorityManager.h"

/** @brief Consolidated plant state and transition information. */
struct StateAssessment {
    PlantState state;
    PlantState pendingState;

    bool transitionPending;  ///< A candidate is awaiting confirmation.
    bool changed;            ///< State changed during the current update.
    bool coverageAdequate;

    uint32_t sinceMs;        ///< Current state activation timestamp.
};

/** @brief Stateful plant state machine with hysteresis. */
class StateManager {
public:
    // Experimental state stabilisation parameters
    static constexpr uint8_t ENTER_SCORE = 20;
    static constexpr uint8_t EXIT_SCORE = 10;
    static constexpr uint8_t SWITCH_MARGIN = 10;
    static constexpr uint32_t CONFIRM_MS = 60000;

    /**
     * @brief Updates the consolidated plant state.
     * @param priorities Ranked environmental conditions.
     * @param nowMs Current monotonic timestamp in milliseconds.
     * @param coverageAdequate Whether sufficient monitoring data is available.
     * @param isNight Whether the current period is nighttime.
     * @return Current state and transition information.
     *
     * The caller must provide fresh assessments and reliable
     * coverage and nighttime indicators.
     */
    StateAssessment update(const PriorityAssessment& priorities,
                           uint32_t nowMs, bool coverageAdequate,
                           bool isNight = false);

    /** @brief Resets the state machine to its initial unknown state. */
    void reset();

private:
    // Current and candidate plant states
    PlantState current = PlantState::UNKNOWN;
    PlantState pending = PlantState::UNKNOWN;

    // State activation and transition confirmation timestamps
    uint32_t since = 0, pendingSince = 0;

    bool initialized = false, waiting = false;
};
