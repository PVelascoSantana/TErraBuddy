// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceSleeping.cpp
 * @brief Animated expression for sleeping state (gentle breathing eyes and floating Z animation).
 */

#include "FaceSleeping.h"
#include "FaceBase.h"
#include <math.h>

static void drawClosedSleepingEye(U8G2 &u8g2, int left, int top, int w, int h) {
    const int r = FaceGeo::EYE_CORNER_R;

    u8g2.setDrawColor(1);
    u8g2.drawRBox(left, top, w, h, r);

    // Closed eyelid crease near the bottom edge
    u8g2.setDrawColor(0);
    int lineY = top + h - 14;
    u8g2.drawBox(left + 7, lineY, w - 14, 3);

    FaceBase::maskOuterRoundedCorners(u8g2, left, top, w, h, r);
}

static void drawLetterZ(U8G2 &u8g2, int x, int y, int w, int h, int thick) {
    if (w < 3 || h < 4) return;
    if (thick < 1) thick = 1;

    u8g2.setDrawColor(1);
    u8g2.drawBox(x, y, w, thick);
    u8g2.drawBox(x, y + h - thick, w, thick);

    for (int t = 0; t < thick; t++) {
        u8g2.drawLine(x + w - 1 - t, y + thick - 1, x + t, y + h - thick);
    }
}

// Place the floating sleep symbol according to the current cycle progress.
static void drawFloatingZ(U8G2 &u8g2, int zProgressPct) {
    if (zProgressPct >= 96) return;

    constexpr int startX = 76;
    constexpr int startY = 26;
    constexpr int endX   = 118;
    constexpr int endY   = 2;

    int curX = startX + ((endX - startX) * zProgressPct) / 100;
    int curY = startY + ((endY - startY) * zProgressPct) / 100;

    int curW = 20 - (17 * zProgressPct) / 100;
    int curH = 22 - (18 * zProgressPct) / 100;
    int thick = (curW >= 14) ? 3 : ((curW >= 8) ? 2 : 1);

    drawLetterZ(u8g2, curX, curY, curW, curH, thick);
}

void FaceSleeping::onEnter(uint32_t nowMs) {
    startMs = nowMs;
    breathGrowW = 0;
    breathGrowH = 0;
    zProgressPct = 0;
}

void FaceSleeping::update(uint32_t nowMs) {
    uint32_t elapsed = nowMs - startMs;

    // Slow sinusoidal breathing cycle
    constexpr uint32_t BREATH_PERIOD_MS = 5600;
    float breathPhase = (2.0f * (float)M_PI * (float)(elapsed % BREATH_PERIOD_MS)) / (float)BREATH_PERIOD_MS;
    float breathNorm = 0.5f * (1.0f - cosf(breathPhase));

    breathGrowW = (int)roundf(breathNorm * 5.0f);
    breathGrowH = (int)roundf(breathNorm * 8.0f);

    // Floating Z travel cycle
    constexpr uint32_t Z_PERIOD_MS = 3800;
    zProgressPct = (int)(((elapsed % Z_PERIOD_MS) * 100) / Z_PERIOD_MS);
}

void FaceSleeping::draw(U8G2 &u8g2) const {
    int eyeW = FaceGeo::EYE_W + breathGrowW;
    int eyeH = FaceGeo::EYE_H + breathGrowH;
    int eyesTop = FaceGeo::H - eyeH;

    drawClosedSleepingEye(u8g2, 0, eyesTop, eyeW, eyeH);
    drawClosedSleepingEye(u8g2, eyeW - 2, eyesTop, eyeW, eyeH);

    // Vertical separator line between both eyes
    u8g2.setDrawColor(0);
    u8g2.drawVLine(eyeW - 1, eyesTop + 2, eyeH - 4);
    u8g2.setDrawColor(1);

    drawFloatingZ(u8g2, zProgressPct);
}
