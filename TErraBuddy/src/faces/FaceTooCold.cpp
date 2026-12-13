// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceTooCold.cpp
 * @brief Animated expression for low-temperature alert (rotating snowflakes and shivering mouth).
 */

#include "FaceTooCold.h"
#include "FaceBase.h"
#include <math.h>

static void drawSnowflakeArm(U8G2 &u8g2, int cx, int cy, int radius, float angle) {
    const float branchDist = radius * 0.62f;
    const float branchLen  = radius * 0.36f;
    const float branchAng  = 0.62f;

    float cosA = cosf(angle);
    float sinA = sinf(angle);

    int tipX = cx + (int)roundf(radius * cosA);
    int tipY = cy + (int)roundf(radius * sinA);
    FaceBase::drawSegmentThick(u8g2, cx, cy, tipX, tipY, 2);

    int nodeX = cx + (int)roundf(branchDist * cosA);
    int nodeY = cy + (int)roundf(branchDist * sinA);

    u8g2.drawLine(nodeX, nodeY,
                  nodeX + (int)roundf(branchLen * cosf(angle + branchAng)),
                  nodeY + (int)roundf(branchLen * sinf(angle + branchAng)));
    u8g2.drawLine(nodeX, nodeY,
                  nodeX + (int)roundf(branchLen * cosf(angle - branchAng)),
                  nodeY + (int)roundf(branchLen * sinf(angle - branchAng)));
}

// Rotate each six-arm snowflake pupil about its eye centre.
static void drawSnowflakePupil(U8G2 &u8g2, int cx, int cy, int radius, float rotOffset) {
    for (int i = 0; i < 6; i++) {
        float angle = rotOffset + (float)M_PI / 6.0f + (i * (float)M_PI / 3.0f);
        drawSnowflakeArm(u8g2, cx, cy, radius, angle);
    }

    // Center crystal hub
    u8g2.drawBox(cx - 1, cy - 1, 3, 3);
}

void FaceTooCold::onEnter(uint32_t nowMs) {
    startMs = nowMs;
}

void FaceTooCold::update(uint32_t nowMs) {
    uint32_t elapsed = nowMs - startMs;
    rotationRad = (float)(elapsed % 6000) * (2.0f * (float)M_PI / 6000.0f);
    shiverX = ((elapsed / 70) % 2 == 0) ? -1 : 1;
}

void FaceTooCold::draw(U8G2 &u8g2) const {
    BaseEyeSpec spec;
    spec.drawStandardPupil = false;
    FaceBase::drawEyes(u8g2, spec);

    int visCY = FaceBase::getVisibleCenterY();
    drawSnowflakePupil(u8g2, FaceGeo::EYE_L_X, visCY, 17, rotationRad);
    drawSnowflakePupil(u8g2, FaceGeo::EYE_R_X, visCY, 17, -rotationRad);

    FaceBase::drawZigzagMouth(u8g2, FaceGeo::CX, 103, 24, 4, 6, 2, shiverX);
}
