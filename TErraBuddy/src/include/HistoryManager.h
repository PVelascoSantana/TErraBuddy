// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file HistoryManager.h
 * @brief Historical measurements and continuous threshold exposure.
 *
 * Maintains fixed-size measurement buffers, environmental trends,
 * and continuous exposure durations.
 */

#pragma once

#include "Types.h"

/** @brief Tracks historical measurements and threshold exposure. */
class HistoryManager {
public:
    static constexpr size_t CAPACITY = 16;  ///< Samples per parameter.

    /** @brief Clears all historical measurements and exposure counters. */
    void reset();

    /**
     * @brief Updates the history and continuous exposure durations.
     * @param reading Latest sensor measurement.
     * @param limits Botanical thresholds.
     * @param maxGapMs Maximum allowed sampling gap in milliseconds.
     * @return False for unsupported parameters or non-forward timestamps.
     */
    bool update(const SensorReading& reading, const ParameterLimits& limits,
                uint32_t maxGapMs);

    /** @brief Returns historical statistics and exposure durations. */
    ParameterHistory get(SensorType type) const;

    /** @brief Checks whether a historical trend is available. */
    bool trendKnown(SensorType type) const;

private:

    /** @brief Circular buffer and exposure counters for one parameter. */
    struct Track {
        SensorReading samples[CAPACITY]{};
        size_t next = 0, count = 0;

        SensorReading previous{};
        bool seen = false;

        uint8_t previousMask = 0;

        // Continuous exposure durations in milliseconds
        // Order: below optimal, above optimal,
        // below critical, above critical.
        uint64_t durationMs[4]{};
    };

    Track tracks[3]{};

    /** @brief Maps supported sensor types to history indices. */
    static int index(SensorType type);
};

/** @brief Daily light integration and consecutive-day statistics. */
struct DailyLightResult {
    float luxHours;
    uint32_t measuredSeconds;
    bool valid;
    Deviation deviation;
    uint32_t belowDays;
    uint32_t aboveDays;
};
