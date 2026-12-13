// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file RiskEvaluator.h
 * @brief Instantaneous environmental risk evaluation using GPSAM.
 *
 * Provides stateless, hardware-independent risk assessment
 * based on sensor readings and botanical thresholds.
 */

#pragma once

#include "Types.h"

/** @brief Evaluates instantaneous environmental stress. */
class RiskEvaluator {
public:

    /**
     * @brief Evaluates a sensor reading against botanical limits.
     * @param reading Environmental sensor measurement.
     * @param limits Optimal and critical parameter thresholds.
     * @return Individual risk assessment, including validity and confidence.
     */
    static RiskAssessment evaluate(
        const SensorReading& reading,
        const ParameterLimits& limits
    );

    /**
     * @brief Maps a numerical risk score to a severity level.
     * @param score Normalised risk score (0-100).
     */
    static RiskLevel classify(uint8_t score);

private:

    /** @brief Checks whether a threshold is known and finite. */
    static bool isKnown(const Threshold& threshold);

    /** @brief Computes a bounded risk score using linear interpolation. */
    static uint8_t calculateScore(
        float value,
        float optimal,
        float critical
    );
};
