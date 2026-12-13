// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file ProfileStore.h
 * @brief Botanical profile storage and loading interface.
 *
 * Extends the core plant profile with temporal tolerances,
 * daily light limits and botanical metadata.
 */

#pragma once

#include <Arduino.h>
#include "Types.h"

/** @brief Exposure duration with confidence and availability indicators. */
struct ProfileDuration {
    uint32_t seconds;
    DataConfidence confidence;
    bool known;
};

/** @brief Exposure tolerances associated with environmental thresholds. */
struct PersistenceLimits {
    ProfileDuration criticalMin, optimalMin, optimalMax, criticalMax;
};

/** @brief Extended botanical profile loaded from JSON. */
struct BotanicalProfile {
    PlantProfile plant;

    ParameterLimits dailyLight;  ///< Daily light limits (lux-hours).

    PersistenceLimits temperatureTime, soilTime, lightTime;

    // Daily light persistence durations converted to seconds
    ProfileDuration dailyLightBelow, dailyLightAbove;

    // Botanical metadata
    char slug[48];
    char scientificName[64];
    bool provisional;  ///< Indicates whether further validation is required.
};

/** @brief Loads and validates botanical profiles from LittleFS. */
class ProfileStore {
public:

    /**
     * @brief Mounts the LittleFS filesystem without automatic formatting.
     * @return True if the filesystem is mounted successfully.
     */
    bool begin();

    /**
     * @brief Loads and validates a botanical profile by its slug.
     * @param slug Profile identifier matching the JSON filename.
     * @param out Destination profile, updated only on success.
     * @return True if the profile is successfully loaded and validated.
     */
    bool load(const char* slug, BotanicalProfile& out);
};
