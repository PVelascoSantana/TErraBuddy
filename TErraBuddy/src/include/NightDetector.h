// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file NightDetector.h
 *  @brief Nighttime indication from local time and sustained light samples.
 */

#pragma once

#include <stdint.h>

/** @brief Determines the nighttime flag without modifying GPSAM risk scores. */
class NightDetector {
public:
    /** @brief Updates the flag from fresh light and a valid UTC clock. */
    bool update(bool valid, float lux, uint32_t sampleMs, uint32_t nowMs, uint64_t utcMs, const char* zoneRule = nullptr);
    /** @brief Clears accumulated nighttime evidence. */
    void reset();

private:
    enum class Candidate : uint8_t { NONE, ENTER, EXIT };
    bool night = false;
    bool seen = false;
    uint32_t lastSample = 0;
    uint32_t lastNow = 0;
    uint64_t lastUtc = 0;
    uint32_t since = 0;
    Candidate candidate = Candidate::NONE;
};
