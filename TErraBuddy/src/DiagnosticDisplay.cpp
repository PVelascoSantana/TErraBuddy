// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file DiagnosticDisplay.cpp
 * @brief Hardware display and independent animation task.
 *
 * Reports readings, subsystem status and temporary network setup information.
 */

#include "include/DiagnosticDisplay.h"
#include "include/Config.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

bool DiagnosticDisplay::begin(SemaphoreHandle_t sharedMutex) {
    mutex = sharedMutex;

    if (!mutex || xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) != pdTRUE)
        return false;

    // U8g2 expects the shifted I2C address.
    oled.setI2CAddress(Config::OLED_ADDRESS << 1);
    oled.setBusClock(Config::I2C_CLOCK_HZ);
    oled.begin();
    oled.setFont(u8g2_font_6x12_tf);
    oled.clearBuffer();
    oled.drawStr(0, 12, "TErrabuddy DIAG");
    oled.drawStr(0, 32, "Starting...");
    oled.sendBuffer();
    xSemaphoreGive(mutex);
    ready = xTaskCreate(taskEntry, "OLEDTask", Config::OLED_TASK_STACK_SIZE,
                        this, Config::OLED_TASK_PRIORITY, nullptr) == pdPASS;
    return ready;
}

// Evaluate enablement, initial acquisition, age and numerical validity.
DiagnosticDisplay::Health DiagnosticDisplay::health(const SensorReading& r, uint32_t now, uint32_t maxAge,
                                                    bool enabled, bool seen) {
    if (!enabled)
        return Health::OFF;
    if (!seen && !r.valid && r.timestamp == 0)
        return Health::WAIT;
    if (uint32_t(now - r.timestamp) > maxAge)
        return Health::STALE;
    if (!r.valid || !isfinite(r.value))
        return Health::ERR;

    return Health::OK;
}

const char* DiagnosticDisplay::label(Health status) {
    switch (status) {
        case Health::OK:
            return "OK";
        case Health::ERR:
            return "ERR";
        case Health::STALE:
            return "STALE";
        case Health::OFF:
            return "OFF";
        default:
            return "WAIT";
    }
}

void DiagnosticDisplay::update(const SensorSnapshot& readings, uint32_t now, bool soilReady,
                               bool wifiConnected, bool utcOK, bool fsMounted,
                               const char* loggerStatus, bool storageOK) {
    Request request;
    request.mode = Mode::Diagnostic;
    request.readings = readings;
    request.now = now;
    request.soilReady = soilReady;
    request.wifiConnected = wifiConnected;
    request.utcOK = utcOK;
    request.fsMounted = fsMounted;
    request.storageOK = storageOK;
    snprintf(request.loggerStatus, sizeof(request.loggerStatus), "%s", loggerStatus);
    publish(request);
}

void DiagnosticDisplay::renderDiagnostic(const Request& request) {
    const auto& r = request.readings;
    const uint32_t now = request.now;
    const bool soilReady = request.soilReady, wifiConnected = request.wifiConnected;
    const bool utcOK = request.utcOK, fsMounted = request.fsMounted, storageOK = request.storageOK;
    const char* loggerStatus = request.loggerStatus;

    seenT |= r.temperature.valid || r.temperature.timestamp != 0;
    seenRH |= r.airHumidity.valid || r.airHumidity.timestamp != 0;
    seenSoil |= r.soilMoisture.valid || r.soilMoisture.timestamp != 0;
    seenLight |= r.light.valid || r.light.timestamp != 0;

    // A reading becomes stale after 1.5 sampling periods.
    auto t = health(r.temperature, now, Config::SHT_PERIOD * 3 / 2, true, seenT);
    auto h = health(r.airHumidity, now, Config::SHT_PERIOD * 3 / 2, true, seenRH);
    auto s = health(r.soilMoisture, now, Config::SOIL_PERIOD * 3 / 2, soilReady, seenSoil);
    auto l = health(r.light, now, Config::LIGHT_PERIOD * 3 / 2, true, seenLight);

    if (h == Health::OK && (r.airHumidity.value < 0 || r.airHumidity.value > 100))
        h = Health::ERR;
    if (s == Health::OK && (r.soilMoisture.value < 0 || r.soilMoisture.value > 100))
        s = Health::ERR;
    if (l == Health::OK && r.light.value < 0)
        l = Health::ERR;

    // Buffer rendering does not access I2C; lock only the transfer.
    oled.clearBuffer();
    oled.drawStr(0, 10, "TErrabuddy DIAG");
    oled.drawHLine(0, 13, 128);
    char line[32];

    auto drawReading = [&](int y, const char* name, Health status, float value, const char* unit) {
        if (status == Health::OK)
            snprintf(line, sizeof(line), "%-4s %-5s %.1f%s", name, label(status), value, unit);
        else
            snprintf(line, sizeof(line), "%-4s %s", name, label(status));
        line[21] = 0;
        oled.drawStr(0, y, line);
    };

    drawReading(25, "TEMP", t, r.temperature.value, "C");
    drawReading(37, "RH", h, r.airHumidity.value, "%");
    drawReading(49, "LUX", l, r.light.value, "lx");

    // '*' indicates that ADC validity does not prove physical presence.
    drawReading(61, "ADC*", s, r.soilMoisture.value, "%");

    oled.drawHLine(0, 65, 128);

    snprintf(line, sizeof(line), "WiFi:%s UTC:%s", wifiConnected ? "OK" : "OFF", utcOK ? "OK" : "WAIT");
    oled.drawStr(0, 77, line);
    snprintf(line, sizeof(line), "FS:%s NVS:%s", fsMounted ? "OK" : "ERR", storageOK ? "OK" : "ERR");
    oled.drawStr(0, 89, line);
    snprintf(line, sizeof(line), "LOG: %s", loggerStatus);
    oled.drawStr(0, 101, line);
    snprintf(line, sizeof(line), "Up: %luh %02lum", (unsigned long)(now / 3600000UL),
             (unsigned long)((now / 60000UL) % 60));
    oled.drawStr(0, 113, line);

    oled.drawStr(0, 125, "*ADC not presence");

}

void DiagnosticDisplay::renderNetwork(const Request& request) {
    oled.clearBuffer();
    oled.drawStr(0, 12, "TErraBuddy WiFi");
    oled.drawHLine(0, 16, 128);
    oled.drawStr(0, 40, request.a);
    oled.drawStr(0, 64, request.b);
    oled.drawStr(0, 88, request.c);
}

void DiagnosticDisplay::publish(Request& request) {
    if (!ready)
        return;

    portENTER_CRITICAL(&requestLock);
    request.revision = requested.revision + 1;
    requested = request;
    portEXIT_CRITICAL(&requestLock);
}

// Copy setup text into the request so the OLED task never borrows caller buffers.
void DiagnosticDisplay::showNetwork(const char* a, const char* b, const char* c) {
    Request request;
    request.mode = Mode::Network;
    snprintf(request.a, sizeof(request.a), "%s", a);
    snprintf(request.b, sizeof(request.b), "%s", b);
    snprintf(request.c, sizeof(request.c), "%s", c);
    publish(request);
}

void DiagnosticDisplay::showExpression(PlantState state) {
    Request request;
    request.mode = Mode::Animation;
    request.state = state;
    publish(request);
}

// Map consolidated GPSAM state to the corresponding face implementation.
PlantExpression DiagnosticDisplay::expressionFor(PlantState state) {
    switch (state) {
        case PlantState::HAPPY:        return PlantExpression::FEELING_GREAT;
        case PlantState::THIRSTY:      return PlantExpression::THIRSTY;
        case PlantState::OVERWATERED: return PlantExpression::OVERWATERED;
        case PlantState::HOT:          return PlantExpression::TOO_HOT;
        case PlantState::COLD:         return PlantExpression::TOO_COLD;
        case PlantState::LOW_LIGHT:    return PlantExpression::NEED_MORE_LIGHT;
        case PlantState::EXCESS_LIGHT:return PlantExpression::TOO_MUCH_LIGHT;
        case PlantState::SLEEPING:     return PlantExpression::SLEEPING;
        case PlantState::UNKNOWN:
        default:                       return PlantExpression::INDETERMINATE;
    }
}

bool DiagnosticDisplay::transfer() {
    // Do not wait behind a sensor transaction; retry on the next frame.
    if (xSemaphoreTake(mutex, 0) != pdTRUE)
        return false;
    oled.sendBuffer();
    xSemaphoreGive(mutex);
    return true;
}

void DiagnosticDisplay::taskEntry(void* parameter) {
    static_cast<DiagnosticDisplay*>(parameter)->run();
}

void DiagnosticDisplay::run() {
    uint32_t renderedRevision = 0;
    for (;;) {
        const uint32_t started = millis();
        Request request;
        portENTER_CRITICAL(&requestLock);
        request = requested;
        portEXIT_CRITICAL(&requestLock);

        // Startup was rendered by begin(). Static screens need only one
        // successful transfer per request; animations use monotonic time.
        if (request.mode != Mode::Startup &&
            (request.mode == Mode::Animation || request.revision != renderedRevision)) {
            oled.setDrawColor(1);
            if (request.mode == Mode::Animation) {
                controller.setExpression(expressionFor(request.state), started);
                controller.update(started);
                oled.clearBuffer();
                controller.draw(oled);
            } else if (request.mode == Mode::Network) {
                renderNetwork(request);
            } else {
                renderDiagnostic(request);
            }
            if (transfer())
                renderedRevision = request.revision;
        }

        // Never catch up with back-to-back frames after a slow transfer.
        // Always yield at least one RTOS tick to other tasks.
        const uint32_t elapsed = millis() - started;
        const TickType_t wait = elapsed < Config::OLED_FRAME_PERIOD_MS
            ? pdMS_TO_TICKS(Config::OLED_FRAME_PERIOD_MS - elapsed) : 0;
        vTaskDelay(wait > 0 ? wait : 1);
    }
}
