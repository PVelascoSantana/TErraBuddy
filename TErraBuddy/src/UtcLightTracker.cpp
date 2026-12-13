// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file UtcLightTracker.cpp
 * @brief Daily light integration across UTC boundaries.
 *
 * Uses trapezoidal integration and linear interpolation at midnight.
 */

#include "include/UtcLightTracker.h"
#include <math.h>

namespace {
    constexpr uint64_t DAY = 86400000ULL;

    bool usable(const SensorReading& r) {
        return r.valid && r.type == SensorType::LIGHT && isfinite(r.value) && r.value >= 0;
    }

    bool known(const Threshold& t) {
        return t.confidence != DataConfidence::UNKNOWN && isfinite(t.value);
    }
}

void UtcLightTracker::reset() {
    *this = UtcLightTracker{};
}

bool UtcLightTracker::update(uint64_t utc, const SensorReading& r, uint32_t gap, const ParameterLimits& l,
                             DailyCheckpoint& last) {
    const uint32_t today = utc / DAY;

    if (!today) {
        reset();

        return false;
    }

    if (seen && r.timestamp == previous.timestamp)
        return false;

    // Restart integration after discontinuous or backward UTC changes.
    if (!seen || utc <= previousUtc || today < day || today - day > 1) {
        reset();
        seen = true;
        previousUtc = utc;
        previous = r;
        day = today;

        return false;
    }

    uint64_t dt = utc - previousUtc;
    uint32_t mono = r.timestamp - previous.timestamp;

    // Require agreement between UTC and monotonic sample intervals.
    bool continuous = dt <= gap && mono <= gap && mono > 0 && fabs(double(dt) - double(mono)) <= 2000 &&
                      usable(previous) && usable(r);

    // Interpolate both interval endpoints and integrate in lux-hours.
    auto add = [&](uint64_t a, uint64_t b) {
        if (!continuous || b <= a)
            return;

        double va = previous.value + (r.value - previous.value) * double(a - previousUtc) / dt;
        double vb = previous.value + (r.value - previous.value) * double(b - previousUtc) / dt;
        integral += (va + vb) * 0.5 * double(b - a) / 3600000.0;
        covered += uint32_t(b - a);
    };

    bool closed = false;

    // Split a measurement interval at the UTC midnight boundary.
    if (today != day) {
        uint64_t boundary = uint64_t(today) * DAY;
        add(previousUtc, boundary);
        DailyCheckpoint next{};
        next.day = day;
        next.luxHours = integral;
        // Accept only full-day coverage and known ordered optimal limits.
        next.valid = covered == DAY && known(l.optimalMin) && known(l.optimalMax) &&
                     l.optimalMin.value <= l.optimalMax.value;

        if (next.valid) {
            // Extend a streak only if the previous valid day is adjacent.
            bool consecutive = last.valid && last.day + 1 == day;

            if (integral < l.optimalMin.value)
                next.belowDays = consecutive && last.belowDays
                                     ? (last.belowDays == UINT32_MAX ? UINT32_MAX : last.belowDays + 1)
                                     : 1;
            else if (integral > l.optimalMax.value)
                next.aboveDays = consecutive && last.aboveDays
                                     ? (last.aboveDays == UINT32_MAX ? UINT32_MAX : last.aboveDays + 1)
                                     : 1;
        }

        // Never overwrite a completed day with a second evaluation of that day.
        if (next.day > last.day) {
            last = next;
            closed = true;
        }

        day = today;
        covered = 0;
        integral = 0;
        add(boundary, utc);
    }
    else
        add(previousUtc, utc);

    previousUtc = utc;
    previous = r;

    return closed;
}

bool UtcLightTracker::result(const DailyCheckpoint& last, uint32_t today, DailyLightResult& out) {
    out = DailyLightResult{};
    out.deviation = Deviation::UNKNOWN;

    if (!last.valid || !today || last.day != today - 1)
        return false;

    out.valid = true;
    out.luxHours = last.luxHours;
    out.measuredSeconds = 86400;
    out.belowDays = last.belowDays;
    out.aboveDays = last.aboveDays;
    out.deviation = last.belowDays ? Deviation::BELOW : last.aboveDays ? Deviation::ABOVE : Deviation::NONE;

    return true;
}
