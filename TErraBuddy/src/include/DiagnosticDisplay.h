// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file DiagnosticDisplay.h
 * @brief OLED diagnostics and temporary network setup screen.
 *
 * Uses a shared I2C mutex for display transfers.
 */

#pragma once

#include <Arduino.h>
#include <U8g2lib.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "Types.h"

/** @brief Shares the I2C bus while rendering diagnostics and setup information. */
class DiagnosticDisplay {
public:
    /** @brief Initialises the OLED using the shared I2C mutex. */
    bool begin(SemaphoreHandle_t sharedMutex);

    /** @brief Displays sensor freshness and subsystem health. */
    void update(const SensorSnapshot& readings, uint32_t now,
                bool soilReady, bool wifiConnected, bool utcOK,
                bool fsMounted, const char* loggerStatus,
                bool storageOK);

    /** @brief Temporary setup/address screen, using the existing OLED owner. */
    void showNetwork(const char* line1, const char* line2, const char* line3);

private:
    /** @brief Sensor acquisition health indicators. */
    enum class Health : uint8_t {
        WAIT,
        OK,
        ERR,
        STALE,
        OFF
    };

    static Health health(const SensorReading& r, uint32_t now,
                         uint32_t maxAge, bool enabled, bool seen);
    static const char* label(Health status);

    U8G2_SH1107_SEEED_128X128_F_HW_I2C oled{U8G2_R0, U8X8_PIN_NONE};
    SemaphoreHandle_t mutex = nullptr;

    bool ready = false, seenT = false, seenRH = false, seenSoil = false, seenLight = false;
};
