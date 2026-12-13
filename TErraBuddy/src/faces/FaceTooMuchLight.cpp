// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceTooMuchLight.cpp
 * @brief Animated expression for high-light alert (expanding sun rays, hiding face, and squinting eyes).
 */

#include "FaceTooMuchLight.h"
#include "FaceBase.h"
#include <math.h>

// Grow sun rays outward as the face squints away from bright light.
static void drawSunWithRaysAnimated(U8G2 &u8g2, int cx, int cy, int radius, int rayGrowPct) {
    u8g2.setDrawColor(1);
    u8g2.drawDisc(cx, cy, radius, U8G2_DRAW_ALL);

    const int numRays = 16;
    const int rStart = radius + 3;
    const int minLen = 4;
    const int maxLen = 135;

    int curLen = minLen + ((maxLen - minLen) * rayGrowPct) / 100;
    int rEnd = rStart + curLen;

    for (int i = 0; i < numRays; i++) {
        float angle = (2.0f * (float)M_PI * i) / (float)numRays;
        float cosA = cosf(angle);
        float sinA = sinf(angle);

        int x0 = cx + (int)roundf(cosA * rStart);
        int y0 = cy + (int)roundf(sinA * rStart);
        int x1 = cx + (int)roundf(cosA * rEnd);
        int y1 = cy + (int)roundf(sinA * rEnd);

        u8g2.drawLine(x0, y0, x1, y1);
    }
}

static void drawClosedSquintEye(U8G2 &u8g2, int left, int top, int w, int h, int r) {
    u8g2.setDrawColor(1);
    u8g2.drawRBox(left, top, w, h, r);

    int lidSeamY = (top + h) - 9;
    u8g2.setDrawColor(0);
    u8g2.drawHLine(left + 2, lidSeamY, w - 4);
    u8g2.setDrawColor(1);

    FaceBase::maskOuterRoundedCorners(u8g2, left, top, w, h, r);
}

static void drawSquintToSleepEye(U8G2 &u8g2, int baseCX, int baseCY, int offsetX, int offsetY, int pupilOffsetX, int closePct, bool isLeftEye) {
    const int w = FaceGeo::EYE_W;
    const int h = FaceGeo::EYE_H;
    const int r = FaceGeo::EYE_CORNER_R;
    int left = (baseCX + offsetX) - (w / 2);
    int top  = (baseCY + offsetY) - (h / 2);

    if (closePct >= 100) {
        drawClosedSquintEye(u8g2, left, top, w, h, r);
        return;
    }

    int upperH = (closePct * (h - 10)) / 100;

    BaseEyeSpec spec;
    spec.centerY       = baseCY + offsetY;
    spec.eyeOffsetX    = offsetX;
    spec.pupilOffsetX  = pupilOffsetX;
    spec.upperLidFlatH = upperH;
    spec.lowerLidH     = 9;
    FaceBase::drawEye(u8g2, baseCX, spec, isLeftEye);
}

static void drawTooMuchLightMouth(U8G2 &u8g2, int mouthCX, int faceOffsetY, bool happyMouth) {
    if (happyMouth) {
        FaceBase::drawFilledSemicircleDown(u8g2, mouthCX, FaceGeo::MOUTH_FLAT_Y + faceOffsetY, FaceGeo::MOUTH_RADIUS);
    } else {
        FaceBase::drawZigzagMouth(u8g2, mouthCX, 103 + faceOffsetY, 24, 4, 6, 2, 0);
    }
}

void FaceTooMuchLight::onEnter(uint32_t nowMs) {
    startMs = nowMs;
    rayGrowPct = 0;
    faceOffsetX = 0;
    faceOffsetY = 0;
    eyeClosePct = 0;
    pupilOffsetX = 0;
    happyMouth = true;
}

void FaceTooMuchLight::update(uint32_t nowMs) {
    uint32_t t = (nowMs - startMs) % 7400;

    constexpr int HIDE_X = -9;
    constexpr int HIDE_Y = 11;

    pupilOffsetX = 0;

    if (t < 1000) {
        // Happy idle state with short sun rays
        rayGrowPct = 0;
        faceOffsetX = 0;
        faceOffsetY = 0;
        eyeClosePct = 0;
        happyMouth = true;
    } else if (t < 2200) {
        // Expand sun rays and shift face down-left
        int dt = (int)(t - 1000);
        rayGrowPct  = (dt * 100) / 1200;
        faceOffsetX = (dt * HIDE_X) / 1200;
        faceOffsetY = (dt * HIDE_Y) / 1200;
        eyeClosePct = 0;
        happyMouth = false;
    } else if (t < 3000) {
        // Close eyelids progressively
        int dt = (int)(t - 2200);
        rayGrowPct  = 100;
        faceOffsetX = HIDE_X;
        faceOffsetY = HIDE_Y;
        eyeClosePct = (dt * 100) / 800;
        happyMouth = false;
    } else if (t < 3700) {
        // Hold eyes closed while hiding
        rayGrowPct  = 100;
        faceOffsetX = HIDE_X;
        faceOffsetY = HIDE_Y;
        eyeClosePct = 100;
        happyMouth = false;
    } else if (t < 4300) {
        // Retract sun rays and reopen eyes
        int dt = (int)(t - 3700);
        rayGrowPct  = 100 - (dt * 100) / 600;
        faceOffsetX = HIDE_X;
        faceOffsetY = HIDE_Y;
        eyeClosePct = 100 - (dt * 100) / 600;
        happyMouth = false;
    } else if (t < 5300) {
        // Peek pupils right toward the sun and back to center
        int dt = (int)(t - 4300);
        rayGrowPct  = 0;
        faceOffsetX = HIDE_X;
        faceOffsetY = HIDE_Y;
        eyeClosePct = 0;
        happyMouth = false;

        if (dt < 500) {
            pupilOffsetX = (dt * 6) / 500;
        } else {
            pupilOffsetX = ((1000 - dt) * 6) / 500;
        }
    } else if (t < 6500) {
        // Smile and return smoothly to center
        int dt = (int)(t - 5300);
        rayGrowPct  = 0;
        faceOffsetX = HIDE_X - (dt * HIDE_X) / 1200;
        faceOffsetY = HIDE_Y - (dt * HIDE_Y) / 1200;
        eyeClosePct = 0;
        happyMouth = true;
    } else {
        // Rest in happy center state before next cycle
        rayGrowPct = 0;
        faceOffsetX = 0;
        faceOffsetY = 0;
        eyeClosePct = 0;
        happyMouth = true;
    }
}

void FaceTooMuchLight::draw(U8G2 &u8g2) const {
    drawSunWithRaysAnimated(u8g2, 118, 8, 5, rayGrowPct);

    drawSquintToSleepEye(u8g2, FaceGeo::EYE_L_X, FaceGeo::EYE_Y, faceOffsetX, faceOffsetY, pupilOffsetX, eyeClosePct, true);
    drawSquintToSleepEye(u8g2, FaceGeo::EYE_R_X, FaceGeo::EYE_Y, faceOffsetX, faceOffsetY, pupilOffsetX, eyeClosePct, false);

    drawTooMuchLightMouth(u8g2, FaceGeo::CX + faceOffsetX, faceOffsetY, happyMouth);
}
