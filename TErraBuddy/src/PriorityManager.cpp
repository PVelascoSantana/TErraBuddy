// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file PriorityManager.cpp
 * @brief Implementation of dynamic GPSAM risk prioritisation.
 *
 * Uses lexicographic comparison and insertion sort to rank
 * environmental conditions without weighted scores or dynamic allocation.
 *
 * Prioritisation criteria are experimental engineering heuristics.
 */

#include "include/PriorityManager.h"
#include <math.h>

namespace {

/** @brief Assigns a condition to its priority group. */
int group(const PriorityEntry& e) {

    // Priority groups, from highest to lowest:
    // 2: Quantified risks with scores >= 20.
    // 1: Unquantified deviations with exceeded or reached tolerance.
    // 0: Minor quantified deviations.
    if (!e.risk.valid) return 1;

    return e.risk.score >= 20 ? 2 : 0;
}

/** @brief Provides deterministic ordering when other criteria are equal. */
int fallback(SensorType type) {
    switch (type) {
        case SensorType::SOIL_MOISTURE: return 3;
        case SensorType::TEMPERATURE: return 2;
        case SensorType::LIGHT: return 1;
        default: return 0;
    }
}

/** @brief Determines whether condition a has higher priority than b. */
bool before(const PriorityEntry& a, const PriorityEntry& b) {

    const auto& x = a.risk.individual;
    const auto& y = b.risk.individual;

    // Compare priority groups before numerical severity
    if (group(a) != group(b)) return group(a) > group(b);

    // Higher adjusted risk scores take precedence
    if (a.risk.valid && b.risk.valid && a.risk.score != b.risk.score)
        return a.risk.score > b.risk.score;

    // Conditions requiring attention take precedence
    if (x.attentionDue != y.attentionDue) return x.attentionDue;

    // Prefer conditions with known temporal information
    if (a.timingKnown != b.timingKnown) return a.timingKnown;

    if (a.timingKnown && b.timingKnown) {

        // Shorter remaining tolerance indicates higher urgency
        if (a.remainingSeconds != b.remainingSeconds)
            return a.remainingSeconds < b.remainingSeconds;

        // Tolerance duration is a provisional proxy for damage speed
        if (x.toleranceSeconds != y.toleranceSeconds)
            return x.toleranceSeconds < y.toleranceSeconds;

        // Compare persistence ratios using original durations
        const double px = double(x.exposureSeconds) / x.toleranceSeconds;
        const double py = double(y.exposureSeconds) / y.toleranceSeconds;

        if (px != py) return px > py;
    }

    // Prioritise conditions with unfavourable trends
    if (a.worsening != b.worsening) return a.worsening;

    // Apply deterministic fallback ordering
    if (a.type != b.type) return fallback(a.type) > fallback(b.type);

    // Prefer instantaneous assessments when all other criteria are equal
    return a.source == PrioritySource::INSTANTANEOUS &&
           b.source == PrioritySource::DAILY_LIGHT;
}

/** @brief Validates and inserts a condition into the ranked array. */
void add(PriorityAssessment& out, const AdjustedRisk& risk,
         SensorType type, PrioritySource source) {

    const auto& a = risk.individual;
    const auto& r = a.instantaneous;

    // Only actual environmental deviations participate in prioritisation
    if (r.type != type || (r.deviation != Deviation::ABOVE &&
                           r.deviation != Deviation::BELOW)) return;

    // Temporal information requires a known, positive tolerance
    const bool timing = a.persistenceKnown && a.toleranceSeconds > 0 &&
        a.toleranceConfidence != DataConfidence::UNKNOWN;

    // Admit unquantified deviations only when their tolerance is reached
    if (!risk.valid && !(timing && a.attentionDue &&
                         a.exposureSeconds >= a.toleranceSeconds)) return;

    // Instantaneous low light is handled only by the daily evaluator
    if (source == PrioritySource::INSTANTANEOUS && type == SensorType::LIGHT &&
        r.deviation == Deviation::BELOW) return;

    PriorityEntry e{};

    e.type = type; e.source = source; e.deviation = r.deviation;
    e.risk = risk; e.timingKnown = timing;

    // Remaining tolerance: U = max(0, tolerance - exposure)
    e.remainingSeconds = timing && a.exposureSeconds < a.toleranceSeconds
        ? a.toleranceSeconds - a.exposureSeconds : 0;

    // A trend is unfavourable when it increases the current deviation
    e.worsening = source == PrioritySource::INSTANTANEOUS &&
        isfinite(a.trendPerHour) &&
        ((r.deviation == Deviation::BELOW && a.trendPerHour < 0) ||
         (r.deviation == Deviation::ABOVE && a.trendPerHour > 0));

    // Insert the condition while preserving descending priority order
    size_t i = out.count++;

    while (i > 0 && before(e, out.ranked[i-1])) {
        out.ranked[i] = out.ranked[i-1]; --i;
    }

    out.ranked[i] = e;
}

}

PriorityAssessment PriorityManager::evaluate(
        const CombinedAssessment& c,
        const TemporalAssessment* daily) {

    PriorityAssessment out{};

    // Rank the three instantaneous environmental assessments
    add(out, c.temperature, SensorType::TEMPERATURE, PrioritySource::INSTANTANEOUS);
    add(out, c.soil, SensorType::SOIL_MOISTURE, PrioritySource::INSTANTANEOUS);
    add(out, c.light, SensorType::LIGHT, PrioritySource::INSTANTANEOUS);

    // Include the optional daily light assessment
    if (daily) {
        AdjustedRisk r{};

        r.individual = *daily;

        // Preserve unknown daily risk scores without fabricating severity
        r.valid = daily->instantaneous.valid && daily->instantaneous.score <= 100 &&
            daily->instantaneous.level != RiskLevel::UNKNOWN &&
            daily->instantaneous.confidence != DataConfidence::UNKNOWN;

        r.score = r.valid ? daily->instantaneous.score : 0;
        r.level = r.valid ? daily->instantaneous.level : RiskLevel::UNKNOWN;

        add(out, r, SensorType::LIGHT, PrioritySource::DAILY_LIGHT);
    }

    return out;
}
