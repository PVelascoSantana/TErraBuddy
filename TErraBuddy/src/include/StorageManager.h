// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file StorageManager.h
 * @brief Versioned persistent storage interface.
 *
 * Stores hourly records, daily light and alerts; retains a legacy profile key.
 */

#pragma once

#include <stdint.h>
#include <stddef.h>
#include <Preferences.h>

// Invalid clock: epoch=0. Invalid sensor: corresponding mask bit unset.
/** @brief Hourly snapshot with per-sensor validity bits. */
struct HourlyRecord {
    uint32_t epoch;
    uint32_t validMask;
    float temperature, humidity, soil, light;
};

/** @brief Latest completed UTC day and consecutive deviation counts. */
struct DailyCheckpoint {
    uint32_t day; // UTC day number since Unix epoch; zero = absent
    uint32_t valid;
    float luxHours;
    uint32_t belowDays, aboveDays;
};

/** @brief Versioned binary checkpoint protected by CRC32. */
struct PersistentData {
    uint32_t magic, version, profileHash, alertBits;
    DailyCheckpoint daily;
    uint32_t next, count;
    HourlyRecord hourly[24];
    uint32_t crc;
};

/** @brief Manages ESP32 NVS persistence through Preferences. */
class StorageManager {
public:
    bool begin(const char* name = "terrabuddy");

    /** @brief Loads a validated checkpoint matching the profile hash. */
    bool load(PersistentData& out, uint32_t profileHash);

    /** @brief Updates the CRC and writes the checkpoint to NVS. */
    bool save(PersistentData& data);
    /** @brief Remove only the GPSAM checkpoint and verify absence before a hot reset. */
    bool invalidateCheckpoint();
    // Clear only the dedicated GPSAM NVS namespace; never format LittleFS.
    bool factoryReset() {
        return ready && prefs.clear() && !prefs.isKey("checkpoint") && !prefs.isKey("profile");
    }

    bool loadProfile(char (&slug)[48]);
    bool saveProfile(const char* slug);
    static void initialize(PersistentData& data, uint32_t profileHash);

    /** @brief Appends an hourly record, replacing the oldest when full. */
    static void append(PersistentData& data, const HourlyRecord& record);
    
    static bool valid(const PersistentData& data, uint32_t profileHash);
private:
    Preferences prefs;
    bool ready = false;
    static uint32_t checksum(const PersistentData& data);
};
