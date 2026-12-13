// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceIndeterminate.cpp
 * @brief Animated expression for indeterminate/loading state (synchronized rotating gears).
 */

#include "FaceIndeterminate.h"
#include "FaceBase.h"
#include <math.h>

static void drawGearTooth(U8G2 &u8g2, int cx, int cy, float angle, float halfBaseAng, float halfTipAng, float rIn, float rOut) {
    int dx0 = (int)roundf(rIn  * cosf(angle - halfBaseAng));
    int dy0 = (int)roundf(rIn  * sinf(angle - halfBaseAng));
    int dx1 = (int)roundf(rOut * cosf(angle - halfTipAng));
    int dy1 = (int)roundf(rOut * sinf(angle - halfTipAng));
    int dx2 = (int)roundf(rOut * cosf(angle + halfTipAng));
    int dy2 = (int)roundf(rOut * sinf(angle + halfTipAng));
    int dx3 = (int)roundf(rIn  * cosf(angle + halfBaseAng));
    int dy3 = (int)roundf(rIn  * sinf(angle + halfBaseAng));

    FaceBase::fillQuad(u8g2, cx + dx0, cy + dy0, cx + dx1, cy + dy1, cx + dx2, cy + dy2, cx + dx3, cy + dy3);
}

static void drawGearEye(U8G2 &u8g2, int cx, float angleOffset, bool isLeftEye) {
    BaseEyeSpec spec;
    spec.drawStandardPupil = false;
    FaceBase::drawEye(u8g2, cx, spec, isLeftEye);

    int cy = FaceBase::getVisibleCenterY(FaceGeo::EYE_Y, spec.lowerLidH, 0);

    constexpr int OUTER_R = 16;
    constexpr int TEETH   = 8;
    constexpr int BASE_R  = OUTER_R - 4;
    constexpr int HOLE_R  = 5;

    float step = (2.0f * (float)M_PI) / (float)TEETH;
    float halfBaseAng = step * 0.25f;
    float halfTipAng  = step * 0.16f;

    // Outer trapezoidal gear teeth
    u8g2.setDrawColor(1);
    for (int i = 0; i < TEETH; i++) {
        float angle = angleOffset + (i * step);
        drawGearTooth(u8g2, cx, cy, angle, halfBaseAng, halfTipAng, (float)(BASE_R - 1), (float)OUTER_R);
    }

    // Main circular gear hub and hollow center axle
    u8g2.drawDisc(cx, cy, BASE_R, U8G2_DRAW_ALL);
    u8g2.setDrawColor(0);
    u8g2.drawDisc(cx, cy, HOLE_R, U8G2_DRAW_ALL);
    u8g2.setDrawColor(1);
}

void FaceIndeterminate::onEnter(uint32_t nowMs) {
    startMs = nowMs;
    gearAngleRad = 0.0f;
}

// Both gear pupils share one repeating rotation phase.
void FaceIndeterminate::update(uint32_t nowMs) {
    constexpr uint32_t GEAR_PERIOD_MS = 9500;
    uint32_t phaseMs = (nowMs - startMs) % GEAR_PERIOD_MS;

    gearAngleRad = (2.0f * (float)M_PI * (float)phaseMs) / (float)GEAR_PERIOD_MS;
}

void FaceIndeterminate::draw(U8G2 &u8g2) const {
    drawGearEye(u8g2, FaceGeo::EYE_L_X, gearAngleRad, true);
    drawGearEye(u8g2, FaceGeo::EYE_R_X, gearAngleRad, false);

    // Neutral flat mouth for processing/calibrating state
    u8g2.setDrawColor(1);
    u8g2.drawBox(FaceGeo::CX - 18, 102, 36, 2);
}
