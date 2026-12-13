// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceNeedMoreLight.cpp
 * @brief Animated expression for low-light alert (bulb pupils, blink sequence, and sad droop).
 */

#include "FaceNeedMoreLight.h"
#include "FaceBase.h"
#include <math.h>

static void drawBulbBase(U8G2 &u8g2, int cx, int bulbCY, int bulbR) {
    const int baseW = 12;
    int baseX = cx - (baseW / 2);
    int baseY = bulbCY + bulbR - 2;

    u8g2.setDrawColor(1);
    u8g2.drawBox(baseX, baseY, baseW, 5);
    u8g2.setDrawColor(0);
    u8g2.drawHLine(baseX + 1, baseY + 2, baseW - 2);
    u8g2.setDrawColor(1);
    u8g2.drawBox(baseX + 2, baseY + 5, baseW - 4, 2);
}

static void drawBulbGlobe(U8G2 &u8g2, int cx, int bulbCY, int bulbR, bool bulbLit) {
    u8g2.drawDisc(cx, bulbCY, bulbR, U8G2_DRAW_ALL);

    // Draw hollow glass and filament when unlit
    if (!bulbLit) {
        u8g2.setDrawColor(0);
        u8g2.drawDisc(cx, bulbCY, bulbR - 2, U8G2_DRAW_ALL);
        u8g2.setDrawColor(1);
        u8g2.drawVLine(cx - 2, bulbCY + 2, 6);
        u8g2.drawVLine(cx + 2, bulbCY + 2, 6);
        u8g2.drawHLine(cx - 2, bulbCY + 2, 5);
    }
}

static void drawBulbRays(U8G2 &u8g2, int cx, int bulbCY, int bulbR, int rayLength) {
    if (rayLength <= 0) return;

    u8g2.setDrawColor(1);
    const int numRays = 7;
    const float startAngleDeg = -205.0f;
    const float endAngleDeg   = 25.0f;

    int rStart = bulbR + 2;
    int rEnd   = rStart + rayLength;

    for (int i = 0; i < numRays; i++) {
        float deg = startAngleDeg + (endAngleDeg - startAngleDeg) * (float)i / (float)(numRays - 1);
        float rad = deg * (float)M_PI / 180.0f;
        float cosA = cosf(rad);
        float sinA = sinf(rad);

        int x0 = cx + (int)roundf(cosA * rStart);
        int y0 = bulbCY + (int)roundf(sinA * rStart);
        int x1 = cx + (int)roundf(cosA * rEnd);
        int y1 = bulbCY + (int)roundf(sinA * rEnd);

        u8g2.drawLine(x0, y0, x1, y1);
    }
}

// Replace the standard pupil with a bulb inside the shared eye frame.
static void drawLightbulbEye(U8G2 &u8g2, int cx, int eyeCY, bool bulbLit, int rayLength) {
    BaseEyeSpec spec;
    spec.centerY = eyeCY;
    spec.drawStandardPupil = false;
    FaceBase::drawEye(u8g2, cx, spec, cx < FaceGeo::CX);

    int visibleCenterY = FaceBase::getVisibleCenterY(eyeCY, spec.lowerLidH, 0);
    int bulbCY = visibleCenterY - 2;
    const int bulbR = 13;

    drawBulbBase(u8g2, cx, bulbCY, bulbR);
    drawBulbGlobe(u8g2, cx, bulbCY, bulbR, bulbLit);
    if (bulbLit) {
        drawBulbRays(u8g2, cx, bulbCY, bulbR, rayLength);
    }
}

void FaceNeedMoreLight::onEnter(uint32_t nowMs) {
    startMs = nowMs;
    bulbLit = false;
    happyMouth = false;
    rayLength = 0;
    faceOffsetY = 0;
}

void FaceNeedMoreLight::update(uint32_t nowMs) {
    uint32_t t = (nowMs - startMs) % 6200;

    constexpr int MAX_RAY_LEN = 8;
    constexpr int MAX_NOD_Y   = 8;

    faceOffsetY = 0;

    if (t < 800) {
        // Initial unlit state
        bulbLit = false;
        happyMouth = false;
        rayLength = 0;
    } else if (t < 2400) {
        // Lit bulb with smile and expanding rays
        bulbLit = true;
        happyMouth = true;
        int dt = (int)(t - 800);
        rayLength = 1 + (dt * (MAX_RAY_LEN - 1)) / 1600;
    } else if (t < 3000) {
        // Hold full brightness
        bulbLit = true;
        happyMouth = true;
        rayLength = MAX_RAY_LEN;
    } else if (t < 3300) {
        // Retract rays before blinking
        bulbLit = true;
        happyMouth = true;
        rayLength = 0;
    } else if (t < 4100) {
        // Blink bulb twice
        rayLength = 0;
        happyMouth = true;
        uint32_t phaseInBlink = (t - 3300) % 400;
        bulbLit = (phaseInBlink >= 200);
    } else if (t < 4300) {
        // Power off and switch to zigzag mouth
        bulbLit = false;
        happyMouth = false;
        rayLength = 0;
    } else if (t < 5800) {
        // Sad vertical head droop
        bulbLit = false;
        happyMouth = false;
        rayLength = 0;
        int dt = (int)(t - 4300);
        if (dt < 650) {
            faceOffsetY = (dt * MAX_NOD_Y) / 650;
        } else if (dt < 850) {
            faceOffsetY = MAX_NOD_Y;
        } else {
            faceOffsetY = MAX_NOD_Y - ((dt - 850) * MAX_NOD_Y) / 650;
        }
    } else {
        // Rest unlit before next cycle
        bulbLit = false;
        happyMouth = false;
        rayLength = 0;
        faceOffsetY = 0;
    }
}

void FaceNeedMoreLight::draw(U8G2 &u8g2) const {
    int currentEyeY = FaceGeo::EYE_Y + faceOffsetY;

    drawLightbulbEye(u8g2, FaceGeo::EYE_L_X, currentEyeY, bulbLit, rayLength);
    drawLightbulbEye(u8g2, FaceGeo::EYE_R_X, currentEyeY, bulbLit, rayLength);

    if (happyMouth) {
        FaceBase::drawFilledSemicircleDown(u8g2, FaceGeo::CX, FaceGeo::MOUTH_FLAT_Y + faceOffsetY, FaceGeo::MOUTH_RADIUS);
    } else {
        FaceBase::drawZigzagMouth(u8g2, FaceGeo::CX, 103 + faceOffsetY, 24, 4, 6, 2, 0);
    }
}
