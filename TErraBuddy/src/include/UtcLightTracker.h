// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file UtcLightTracker.h
 * @brief UTC-aligned daily light integration.
 *
 * Tracks complete UTC days and consecutive daily deviations.
 */

#pragma once

#include "StorageManager.h"
#include "HistoryManager.h"

// UTC days of exactly 24h; only full coverage is accepted.
class UtcLightTracker {
public:
    void reset();
    uint32_t currentDay() const { return day; }

    /** @brief Returns integrated coverage of the current UTC day. */
    uint32_t coveredSeconds() const { return covered / 1000; }

    double partialLuxHours() const { return integral; }

    /** @brief Processes a sample; returns true when a new day is closed. */
    bool update(uint64_t utcMs, const SensorReading& reading, uint32_t maxGap,
                const ParameterLimits& limits, DailyCheckpoint& last);

    /** @brief Returns the previous completed day only if valid and current. */
    static bool result(const DailyCheckpoint& last, uint32_t today, DailyLightResult& out);
private:
    bool seen = false;
    uint64_t previousUtc = 0;
    SensorReading previous{};
    uint32_t day = 0, covered = 0;
    double integral = 0;
};
