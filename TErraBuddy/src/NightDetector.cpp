// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file NightDetector.cpp
 *  @brief Confirms nighttime from local time and sustained light samples.
 */

#include "include/NightDetector.h"
#include "include/Config.h"
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

void NightDetector::reset() {
    night = false;
    seen = false;
    candidate = Candidate::NONE;
    lastUtc = 0;
}

bool NightDetector::update(bool valid, float lux, uint32_t sampleMs, uint32_t nowMs, uint64_t utcMs,
                           const char* zoneRule) {
    if (!utcMs || !valid || !isfinite(lux) || lux < 0 ||
        uint32_t(nowMs - sampleMs) > Config::NIGHT_MAX_GAP_MS) {
        reset();

        return false;
    }

    // WiFi/SNTP configuration may overwrite TZ on reconnect.
    if (!zoneRule)
        zoneRule = Config::LOCAL_TIMEZONE;
    const char* zone = getenv("TZ");

    if (!zone || strcmp(zone, zoneRule) != 0) {
        if (setenv("TZ", zoneRule, 1) != 0) {
            reset();

            return false;
        }

        tzset();
    }

    const time_t seconds = static_cast<time_t>(utcMs / 1000);
    struct tm local{};

    if (!localtime_r(&seconds, &local)) {
        reset();

        return false;
    }

    if (!(local.tm_hour >= Config::NIGHT_START_HOUR || local.tm_hour < Config::NIGHT_END_HOUR)) {
        reset();

        return false;
    }

    // Discard accumulated evidence on wall-clock corrections or sampling gaps.
    if (lastUtc) {
        const int64_t drift = int64_t(utcMs) - int64_t(lastUtc) - uint32_t(nowMs - lastNow);

        if (drift > 2000 || drift < -2000)
            reset();
    }

    lastUtc = utcMs;
    lastNow = nowMs;

    if (seen && sampleMs == lastSample)
        return night;
    if (seen && uint32_t(sampleMs - lastSample) > Config::NIGHT_MAX_GAP_MS) {
        reset();
        lastUtc = utcMs;
        lastNow = nowMs;
    }

    seen = true;
    lastSample = sampleMs;

    const Candidate next = !night && lux < Config::NIGHT_ENTER_LUX ? Candidate::ENTER
                           : night && lux > Config::NIGHT_EXIT_LUX ? Candidate::EXIT
                                                                   : Candidate::NONE;
    if (next != candidate) {
        candidate = next;
        since = sampleMs;
    }

    if (candidate == Candidate::ENTER && uint32_t(sampleMs - since) >= Config::NIGHT_ENTER_MS) {
        night = true;
        candidate = Candidate::NONE;
    }
    else if (candidate == Candidate::EXIT && uint32_t(sampleMs - since) >= Config::NIGHT_EXIT_MS) {
        night = false;
        candidate = Candidate::NONE;
    }

    return night;
}
