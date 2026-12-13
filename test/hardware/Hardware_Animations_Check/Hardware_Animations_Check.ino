// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file Hardware_Animation_Check.ino
 * @brief Standalone visual check of all nine OLED expressions.
 *        Copy the production faces directory into this sketch's src/ directory.
 */

#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include "src/faces/PlantFaceController.h"

constexpr uint8_t SDA_PIN = 21;
constexpr uint8_t SCL_PIN = 22;
constexpr uint8_t OLED_ADDRESS = 0x3C;
constexpr uint32_t FRAME_PERIOD_MS = 40;       // Target: 25 FPS.
constexpr uint32_t EXPRESSION_PERIOD_MS = 10000;

U8G2_SH1107_SEEED_128X128_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
PlantFaceController controller;

struct ExpressionCase {
    PlantExpression expression;
    const char* name;
};

// Start with a different expression from the controller's default so
// setExpression() invokes onEnter() on the first frame as well.
const ExpressionCase cases[] = {
    {PlantExpression::FEELING_GREAT,   "HAPPY"},
    {PlantExpression::THIRSTY,         "THIRSTY"},
    {PlantExpression::OVERWATERED,     "OVERWATERED"},
    {PlantExpression::TOO_HOT,         "HOT"},
    {PlantExpression::TOO_COLD,        "COLD"},
    {PlantExpression::NEED_MORE_LIGHT, "LOW_LIGHT"},
    {PlantExpression::TOO_MUCH_LIGHT,  "EXCESS_LIGHT"},
    {PlantExpression::SLEEPING,        "SLEEPING"},
    {PlantExpression::INDETERMINATE,   "UNKNOWN"}
};

constexpr size_t CASE_COUNT = sizeof(cases) / sizeof(cases[0]);
size_t currentCase = 0;
uint32_t expressionStart = 0;
uint32_t lastFrame = 0;
uint32_t renderedFrames = 0;

void selectExpression(uint32_t now) {
    controller.setExpression(cases[currentCase].expression, now);
    expressionStart = now;
    renderedFrames = 0;
    Serial.printf("[%u/%u] %s\n", static_cast<unsigned>(currentCase + 1),
                  static_cast<unsigned>(CASE_COUNT), cases[currentCase].name);
}

void setup() {
    Serial.begin(115200);
    Wire.begin(SDA_PIN, SCL_PIN);
    // Faster bus for the standalone display test; no sensor tasks are running.
    oled.setBusClock(400000);
    oled.setI2CAddress(OLED_ADDRESS << 1);
    oled.begin();
    Serial.println("TErraBuddy - OLED animation check");
    const uint32_t now = millis();
    selectExpression(now);
    lastFrame = now - FRAME_PERIOD_MS;
}

void loop() {
    const uint32_t now = millis();

    if (now - expressionStart >= EXPRESSION_PERIOD_MS) {
        const float fps = renderedFrames * 1000.0f / (now - expressionStart);
        Serial.printf("  Average FPS: %.1f\n", fps);
        currentCase = (currentCase + 1) % CASE_COUNT;
        selectExpression(now);
    }

    if (now - lastFrame >= FRAME_PERIOD_MS) {
        lastFrame = now;
        controller.update(now);
        oled.clearBuffer();
        oled.setDrawColor(1);
        controller.draw(oled);
        oled.sendBuffer();
        ++renderedFrames;
    }

    yield();
}
