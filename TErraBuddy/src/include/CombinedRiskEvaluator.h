// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file CombinedRiskEvaluator.h
 * @brief Combined environmental risk evaluation using GPSAM.
 *
 * Evaluates interactions between adverse environmental conditions
 * while preserving individual risk and temporal assessments.
 */

#pragma once

#include "TemporalEvaluator.h"

/** @brief Supported environmental stress interactions. */
enum class CombinedRiskType : uint8_t {
    DEHYDRATION,
    HEAT_LIGHT_STRESS,
    ROOT_STRESS
};

/** @brief Individual assessment extended with an interaction bonus. */
struct AdjustedRisk {
    TemporalAssessment individual;

    uint8_t bonus;  ///< Maximum applicable interaction bonus.
    uint8_t score;  ///< Adjusted risk score (0-100).
    RiskLevel level;
    bool valid;
};

/** @brief Result of an individual environmental interaction rule. */
struct CombinedInteraction {
    CombinedRiskType type;
    bool active;
    uint8_t bonus;
    DataConfidence confidence;
};

/** @brief Adjusted environmental risks and interaction results. */
struct CombinedAssessment {
    AdjustedRisk temperature;
    AdjustedRisk soil;
    AdjustedRisk light;

    CombinedInteraction interactions[3];
};

/** @brief Stateless evaluator of combined environmental stress. */
class CombinedRiskEvaluator {
public:
    // Experimental interaction model coefficients
    static constexpr uint8_t MIN_SCORE = 20;
    static constexpr uint8_t MAX_BONUS = 20;
    static constexpr float BONUS_FACTOR = 0.25f;

    /**
     * @brief Evaluates environmental interactions and adjusts risk scores.
     * @param temperature Temperature assessment.
     * @param soil Soil moisture assessment.
     * @param light Instantaneous light assessment.
     * @return Adjusted risks and interaction results.
     *
     * Inputs must describe current, fresh sensor measurements.
     * Daily light assessments must not replace instantaneous light input.
     */
    static CombinedAssessment evaluate(
        const TemporalAssessment& temperature,
        const TemporalAssessment& soil,
        const TemporalAssessment& light);
};
