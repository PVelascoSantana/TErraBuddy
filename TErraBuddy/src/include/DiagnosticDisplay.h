// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file DiagnosticDisplay.h
 * @brief OLED animations, diagnostics and temporary network setup screens.
 *
 * Uses a shared I2C mutex for display transfers.
 */

#pragma once

#include <Arduino.h>
#include <U8g2lib.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "Types.h"
#include <freertos/task.h>
#include "../faces/PlantFaceController.h"

/** @brief Owns OLED rendering of animations, diagnostics and network screens. */
class DiagnosticDisplay {
public:
    /** @brief Initialises the OLED using the shared I2C mutex. */
    bool begin(SemaphoreHandle_t sharedMutex);

    /** @brief Displays sensor freshness and subsystem health. */
    void update(const SensorSnapshot& readings, uint32_t now,
                bool soilReady, bool wifiConnected, bool utcOK,
                bool fsMounted, const char* loggerStatus,
                bool storageOK);

    /** @brief Select the consolidated GPSAM state for animated rendering. */
    void showExpression(PlantState state);

    /** @brief Queue a temporary setup/address screen. */
    void showNetwork(const char* line1, const char* line2, const char* line3);

private:
    enum class Mode : uint8_t { Startup, Animation, Network, Diagnostic };

    // Only the main loop publishes requests; the OLED task owns rendering.
    struct Request {
        Mode mode = Mode::Startup;
        PlantState state = PlantState::UNKNOWN;
        SensorSnapshot readings{};
        uint32_t now = 0;
        bool soilReady = false, wifiConnected = false, utcOK = false;
        bool fsMounted = false, storageOK = false;
        char loggerStatus[22]{};
        char a[22]{}, b[22]{}, c[22]{};
        uint32_t revision = 0;
    };

    Request requested{};
    portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
    // The animation controller is accessed only by the OLED task.
    PlantFaceController controller;
    static void taskEntry(void* parameter);
    void run();
    void publish(Request& request);
    bool transfer();
    void renderDiagnostic(const Request& request);
    void renderNetwork(const Request& request);
    static PlantExpression expressionFor(PlantState state);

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

    U8G2_SH1107_SEEED_128X128_F_HW_I2C oled{U8G2_R3, U8X8_PIN_NONE};
    SemaphoreHandle_t mutex = nullptr;

    bool ready = false, seenT = false, seenRH = false, seenSoil = false, seenLight = false;
};
