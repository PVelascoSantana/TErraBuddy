// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file TemporalEvaluator.cpp
 * @brief Implementation of GPSAM temporal persistence evaluation.
 *
 * Calculates exposure-to-tolerance ratios and determines whether
 * environmental conditions require attention based on their duration.
 */

#include "include/TemporalEvaluator.h"
#include <math.h>

namespace {

    /** @brief Checks whether a botanical threshold is known and finite. */
    bool known(const Threshold& t) {
        return t.confidence != DataConfidence::UNKNOWN && isfinite(t.value);
    }

    /** @brief Applies a botanical tolerance to an observed exposure duration. */
    void apply(TemporalAssessment& out, uint64_t elapsed, const ProfileDuration& t) {
        out.exposureSeconds = elapsed;

        // Unknown tolerances cannot produce a persistence ratio
        if (!t.known || !t.seconds || t.confidence == DataConfidence::UNKNOWN)
            return;

        out.toleranceSeconds = t.seconds;
        out.toleranceConfidence = t.confidence;

        // Temporal persistence: P = exposure time / tolerance time
        out.persistenceRatio = static_cast<float>(elapsed) / t.seconds;

        out.persistenceKnown = true;
        out.attentionDue = elapsed >= t.seconds;
    }

    /** @brief Initialises a temporal assessment with unknown persistence. */
    TemporalAssessment initial(const RiskAssessment& risk) {
        TemporalAssessment a{};

        // Preserve the original instantaneous risk assessment
        a.instantaneous = risk;

        a.persistenceRatio = a.trendPerHour = NAN;
        a.toleranceConfidence = DataConfidence::UNKNOWN;

        return a;
    }

}

TemporalAssessment TemporalEvaluator::evaluate(const SensorReading& r, const RiskAssessment& risk,
                                               const ParameterHistory& h, const ParameterLimits& l,
                                               const PersistenceLimits& t) {
    TemporalAssessment a = initial(risk);

    // Validate measurement, history and parameter consistency
    if (!r.valid || !isfinite(r.value) || !h.valid || r.type != h.type || r.type != risk.type)
        return a;

    a.trendPerHour = h.trend;

    // Air humidity is excluded from the current GPSAM model
    if (r.type == SensorType::AIR_HUMIDITY)
        return a;

    // Select the tolerance using actual thresholds rather than
    // rounded instantaneous risk scores
    if (known(l.optimalMin) && r.value < l.optimalMin.value) {

        // Light deficiency is evaluated through daily exposure
        if (r.type == SensorType::LIGHT)
            return a;

        // Critical exposure takes precedence over optimal deviation
        if (known(l.criticalMin) && r.value <= l.criticalMin.value)
            apply(a, h.belowCriticalSeconds, t.criticalMin);
        else
            apply(a, h.belowOptimalSeconds, t.optimalMin);
    }
    else if (known(l.optimalMax) && r.value > l.optimalMax.value) {

        if (known(l.criticalMax) && r.value >= l.criticalMax.value)
            apply(a, h.aboveCriticalSeconds, t.criticalMax);
        else
            apply(a, h.aboveOptimalSeconds, t.optimalMax);
    }

    return a;
}

TemporalAssessment TemporalEvaluator::evaluateDaily(const DailyLightResult& d, const BotanicalProfile& p) {
    // Daily light persistence does not provide an instantaneous score
    RiskAssessment risk{};

    risk.type = SensorType::LIGHT;
    risk.level = RiskLevel::UNKNOWN;
    risk.deviation = d.valid ? d.deviation : Deviation::UNKNOWN;
    risk.confidence = DataConfidence::UNKNOWN;
    risk.valid = false;

    TemporalAssessment a = initial(risk);

    // Only complete and valid daily records contribute to persistence
    if (!d.valid)
        return a;

    // Convert consecutive days to seconds for tolerance comparison
    if (d.deviation == Deviation::BELOW)
        apply(a, static_cast<uint64_t>(d.belowDays) * 86400, p.dailyLightBelow);

    else if (d.deviation == Deviation::ABOVE)
        apply(a, static_cast<uint64_t>(d.aboveDays) * 86400, p.dailyLightAbove);

    return a;
}
