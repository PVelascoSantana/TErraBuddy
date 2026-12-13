// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file PriorityManager.h
 * @brief Dynamic environmental risk prioritisation.
 *
 * Ranks environmental conditions using GPSAM severity,
 * temporal urgency, persistence and historical trends.
 */

#pragma once
#include "CombinedRiskEvaluator.h"

/** @brief Identifies the origin of a priority assessment. */
enum class PrioritySource : uint8_t {
    INSTANTANEOUS,
    DAILY_LIGHT
};

/** @brief Environmental condition and its prioritisation criteria. */
struct PriorityEntry {
    SensorType type;
    PrioritySource source;
    Deviation deviation;
    AdjustedRisk risk;

    bool timingKnown;
    uint64_t remainingSeconds;  ///< Remaining time before tolerance is reached.
    bool worsening;             ///< Indicates an unfavourable trend.
};

/** @brief Environmental conditions ranked by intervention priority. */
struct PriorityAssessment {
    PriorityEntry ranked[4];  ///< Highest-priority condition first.
    uint8_t count;

    /** @brief Checks whether a dominant condition exists, even if unquantified. */
    bool hasDominant() const { return count != 0; }
};

/** @brief Stateless evaluator of dynamic environmental priorities. */
class PriorityManager {
public:

    /**
     * @brief Ranks environmental conditions by intervention priority.
     * @param combined Combined instantaneous and temporal assessments.
     * @param daily Latest valid daily light assessment, or nullptr.
     * @return Up to four conditions ordered by decreasing priority.
     */
    static PriorityAssessment evaluate(
        const CombinedAssessment& combined,
        const TemporalAssessment* daily = nullptr);
};
