// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file CombinedRiskEvaluator.cpp
 * @brief Implementation of combined GPSAM risk evaluation.
 *
 * Applies bounded interaction bonuses to individual risk scores.
 * Multiple interactions affecting the same parameter do not accumulate.
 *
 * Interaction coefficients are experimental engineering heuristics,
 * not scientifically validated botanical coefficients.
 */

#include "include/CombinedRiskEvaluator.h"
#include "include/RiskEvaluator.h"
#include <math.h>

namespace {

/** @brief Initialises an adjusted risk from an individual assessment. */
AdjustedRisk initial(const TemporalAssessment& a, SensorType type) {
    AdjustedRisk out{};

    // Preserve the original instantaneous and temporal information
    out.individual = a;

    const auto& r = a.instantaneous;

    // Validate parameter identity and risk assessment metadata
    out.valid = r.valid && r.type == type && r.score <= 100 &&
        r.level != RiskLevel::UNKNOWN &&
        r.confidence != DataConfidence::UNKNOWN &&
        r.deviation != Deviation::UNKNOWN;

    out.score = out.valid ? r.score : 0;
    out.level = out.valid ? RiskEvaluator::classify(out.score) : RiskLevel::UNKNOWN;

    return out;
}

/** @brief Evaluates an interaction rule and updates applicable bonuses. */
CombinedInteraction apply(CombinedRiskType type,
        AdjustedRisk& a, Deviation da, AdjustedRisk& b, Deviation db) {

    // Interactions remain inactive until all conditions are satisfied
    CombinedInteraction rule{type, false, 0, DataConfidence::UNKNOWN};

    const auto& ra = a.individual.instantaneous;
    const auto& rb = b.individual.instantaneous;

    // Require valid risks, matching deviations and minimum severity
    if (!a.valid || !b.valid || ra.deviation != da || rb.deviation != db ||
        ra.score < CombinedRiskEvaluator::MIN_SCORE ||
        rb.score < CombinedRiskEvaluator::MIN_SCORE) return rule;

    // Interaction bonus is proportional to the lower individual risk
    const uint8_t weaker = ra.score < rb.score ? ra.score : rb.score;

    const float raw = CombinedRiskEvaluator::BONUS_FACTOR * weaker;

    // Delta R = round(min(MAX_BONUS, BONUS_FACTOR * min(Ra, Rb)))
    rule.bonus = static_cast<uint8_t>(roundf(raw > CombinedRiskEvaluator::MAX_BONUS
        ? CombinedRiskEvaluator::MAX_BONUS : raw));

    rule.active = true;

    // Interaction coefficients are experimental estimates
    rule.confidence = DataConfidence::ESTIMATED;

    // Retain the highest applicable bonus without accumulating interactions
    if (rule.bonus > a.bonus) a.bonus = rule.bonus;
    if (rule.bonus > b.bonus) b.bonus = rule.bonus;

    return rule;
}

/** @brief Calculates and classifies the final adjusted risk score. */
void finalize(AdjustedRisk& r) {
    if (!r.valid) return;

    // R' = min(100, R + maximum applicable bonus)
    const unsigned sum = r.individual.instantaneous.score + r.bonus;

    r.score = sum > 100 ? 100 : static_cast<uint8_t>(sum);
    r.level = RiskEvaluator::classify(r.score);
}

}

CombinedAssessment CombinedRiskEvaluator::evaluate(
    const TemporalAssessment& temperature,
    const TemporalAssessment& soil,
    const TemporalAssessment& light) {

    CombinedAssessment out{};

    // Initialise independent assessments before evaluating interactions
    out.temperature = initial(temperature, SensorType::TEMPERATURE);
    out.soil = initial(soil, SensorType::SOIL_MOISTURE);
    out.light = initial(light, SensorType::LIGHT);

    // High temperature and dry soil
    out.interactions[0] = apply(CombinedRiskType::DEHYDRATION,
        out.temperature, Deviation::ABOVE, out.soil, Deviation::BELOW);

    // High temperature and excessive illumination
    out.interactions[1] = apply(CombinedRiskType::HEAT_LIGHT_STRESS,
        out.temperature, Deviation::ABOVE, out.light, Deviation::ABOVE);

    // Low temperature and excessive soil moisture
    out.interactions[2] = apply(CombinedRiskType::ROOT_STRESS,
        out.temperature, Deviation::BELOW, out.soil, Deviation::ABOVE);

    // Apply bonuses only after all interaction rules have been evaluated
    finalize(out.temperature);
    finalize(out.soil);
    finalize(out.light);

    return out;
}
