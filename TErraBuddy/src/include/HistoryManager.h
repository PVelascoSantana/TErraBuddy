// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file HistoryManager.h
 * @brief Historical measurements and explicit-boundary daily light tracking.
 *
 * Maintains fixed-size measurement buffers, environmental trends,
 * continuous exposure durations and accumulated daily light.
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

/**
 * @brief Integrates light exposure over explicit daily boundaries.
 *
 * The caller is responsible for opening and closing each day.
 */
class DailyLightTracker {
public:

    /** @brief Clears integration state and consecutive-day counters. */
    void reset();

    /** @brief Starts a new daily integration period. */
    void beginDay(uint32_t boundaryMs);

    /** @brief Integrates a light measurement when continuity is preserved. */
    bool update(const SensorReading& reading, uint32_t maxGapMs);

    /** @brief Finalises the day and evaluates accumulated light exposure. */
    DailyLightResult finishDay(uint32_t boundaryMs, const ParameterLimits& limits);

private:
    // Daily integration state
    bool active = false, seen = false, finished = false;

    uint32_t start = 0, coveredMs = 0, lastBoundary = 0;
    SensorReading previous{};

    double luxHours = 0;

    // Consecutive complete days outside optimal daily light limits
    uint32_t belowDays = 0, aboveDays = 0;
};
