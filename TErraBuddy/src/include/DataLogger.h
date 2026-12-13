// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file DataLogger.h
 * @brief Autonomous LittleFS logging interface.
 *
 * Provides bounded append-only logs and serial extraction commands.
 */

#pragma once

#include <Arduino.h>
#include <LittleFS.h>

/** @brief Owner-loop logger for bounded LittleFS records and serial export. */
class DataLogger {
public:
    static constexpr uint32_t PERIOD_MS = 60000UL;
    static constexpr size_t CSV_LIMIT = 1024UL * 1024;
    static constexpr size_t EVENT_LIMIT = 96UL * 1024;

    /** @brief Initialises the logger; idle mode performs no filesystem writes. */
    bool begin(bool startLogging = true);

    /** @brief Appends a periodic monitoring record. */
    bool record(const char* line);

    /** @brief Appends an operational or environmental event. */
    bool event(const char* line);

    /** @brief Records the complete profile definition before accepting v2 samples. */
    bool context(uint32_t boot, uint32_t generation, uint32_t hash, const char* canonical);

    /** @brief Processes bounded serial command input. */
    void poll();

    // Optional maintenance dispatch, using the same serial input owner.
    void setCommandHandler(bool (*handler)(const char*)) {
        commandHandler = handler;
    }

    // Register current profile metadata before accepting a serial LOG_START.
    void setStartHandler(bool (*handler)()) {
        startHandler = handler;
    }

    // Enabled and initialised; individual streams may still be blocked.
    bool active() const {
        return ready && enabled;
    }

    bool isReady() const {
        return ready;
    }

    bool blocked() const {
        return active() && (csvBlocked || eventBlocked || contextBlocked || !contextReady);
    }

    void info();

private:
    bool ready = false, enabled = false, csvBlocked = false, eventBlocked = false;

    bool contextBlocked = false, contextReady = false;

    char command[40]{};
    size_t used = 0;
    bool overflow = false;

    bool (*commandHandler)(const char*) = nullptr;
    bool (*startHandler)() = nullptr;

    bool append(const char* path, const char* line, size_t limit, bool& blocked);
    void dump(const char* path, const char* label);
    void execute();
    size_t sizeOf(const char* path);
};
