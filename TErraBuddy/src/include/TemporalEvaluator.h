// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file TemporalEvaluator.h
 * @brief Temporal assessment of environmental stress.
 *
 * Evaluates exposure durations against species-specific tolerances
 * without modifying instantaneous GPSAM risk scores.
 */

#pragma once

#include "HistoryManager.h"
#include "ProfileStore.h"

/** @brief Risk assessment extended with temporal information. */
struct TemporalAssessment {
    RiskAssessment instantaneous;

    uint64_t exposureSeconds;
    uint32_t toleranceSeconds;

    float persistenceRatio;  ///< Exposure-to-tolerance ratio.
    float trendPerHour;      ///< Measurement variation per hour.

    DataConfidence toleranceConfidence;

    bool persistenceKnown;
    bool attentionDue;  ///< True when the temporal tolerance is reached.
};

/** @brief Stateless evaluator of temporal environmental persistence. */
class TemporalEvaluator {
public:

    /** @brief Evaluates continuous exposure to environmental deviations. */
    static TemporalAssessment evaluate(
        const SensorReading& reading,
        const RiskAssessment& risk,
        const ParameterHistory& history,
        const ParameterLimits& limits,
        const PersistenceLimits& times
    );

    /** @brief Evaluates consecutive days of insufficient or excessive light. */
    static TemporalAssessment evaluateDaily(
        const DailyLightResult& day,
        const BotanicalProfile& profile
    );
};
