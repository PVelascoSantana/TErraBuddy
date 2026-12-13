// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceFeelingGreat.cpp
 * @brief Animated expression for optimal plant state (smile, side glances, and winking sparkle).
 */

#include "FaceFeelingGreat.h"
#include "FaceBase.h"
#include <math.h>

static bool isInsideRightEyeWhite(int x, int y, int rightUpperLidH, int rightLowerLidH) {
    const int halfW = FaceGeo::EYE_W / 2;
    const int halfH = FaceGeo::EYE_H / 2;
    const int r = FaceGeo::EYE_CORNER_R;

    int left   = FaceGeo::EYE_R_X - halfW;
    int right  = FaceGeo::EYE_R_X + halfW - 1;
    int top    = FaceGeo::EYE_Y - halfH;
    int bottom = FaceGeo::EYE_Y + halfH - 1;

    if (x < left || x > right || y < top || y > bottom) {
        return false;
    }

    // Exclude rounded outer corners
    int dx = 0;
    if (x < left + r) dx = (left + r) - x;
    else if (x > right - r) dx = x - (right - r);

    int dy = 0;
    if (y < top + r) dy = (top + r) - y;
    else if (y > bottom - r) dy = y - (bottom - r);

    if (dx > 0 && dy > 0 && (dx * dx + dy * dy > r * r)) {
        return false;
    }

    // Match white frame border, upper eyelid, or lower eyelid
    const int border = FaceGeo::EYE_BORDER;
    if (x < left + border || x > right - border ||
        y < top + border + rightUpperLidH ||
        y >= (top + FaceGeo::EYE_H) - rightLowerLidH) {
        return true;
        }

        return false;
}

static bool isInsideStarShape(float adx, float ady, float rF, float waist) {
    if (adx == 0.0f && ady <= rF) return true;
    if (ady == 0.0f && adx <= rF) return true;
    if (adx < rF && ady < rF) {
        float nx = adx / rF;
        float ny = ady / rF;
        float limit = sqrtf(waist / rF) * 1.28f;
        return (sqrtf(nx) + sqrtf(ny) <= limit);
    }
    return false;
}

// Invert sparkle pixels over the white eye so the star remains visible.
static void drawNegativeSparkleStar(U8G2 &u8g2, int cx, int cy, int radius, int rightUpperLidH, int rightLowerLidH) {
    if (radius <= 1) return;

    float waist = radius * 0.24f;
    float rF = (float)radius;

    for (int dy = -radius; dy <= radius; dy++) {
        float ady = fabsf((float)dy);
        for (int dx = -radius; dx <= radius; dx++) {
            float adx = fabsf((float)dx);

            if (isInsideStarShape(adx, ady, rF, waist)) {
                int px = cx + dx;
                int py = cy + dy;
                if (px >= 0 && px < FaceGeo::W && py >= 0 && py < FaceGeo::H) {
                    bool onWhite = isInsideRightEyeWhite(px, py, rightUpperLidH, rightLowerLidH);
                    u8g2.setDrawColor(onWhite ? 0 : 1);
                    u8g2.drawPixel(px, py);
                }
            }
        }
    }
    u8g2.setDrawColor(1);
}

static void drawFeelingGreatMouth(U8G2 &u8g2, int eyeOffsetX, bool flatMouth) {
    if (flatMouth) {
        int mouthCX = FaceGeo::CX + (eyeOffsetX / 2);
        u8g2.drawBox(mouthCX - 18, 98, 36, 2);
    } else {
        FaceBase::drawFilledSemicircleDown(u8g2, FaceGeo::CX, FaceGeo::MOUTH_FLAT_Y, FaceGeo::MOUTH_RADIUS);
    }
}

void FaceFeelingGreat::onEnter(uint32_t nowMs) {
    startMs = nowMs;
    eyeOffsetX = 0;
    pupilOffsetX = 0;
    rightUpperLidH = 0;
    rightLowerLidH = 9;
    starRadius = 0;
    flatMouth = false;
}

void FaceFeelingGreat::update(uint32_t nowMs) {
    uint32_t t = (nowMs - startMs) % 5500;
    starRadius = 0;

    constexpr int CLOSED_LOWER_H = 24;
    constexpr int CLOSED_UPPER_H = FaceGeo::EYE_H - CLOSED_LOWER_H;

    if (t < 1200) {
        // Centered happy smile
        eyeOffsetX = 0;
        pupilOffsetX = 0;
        rightUpperLidH = 0;
        rightLowerLidH = 9;
        flatMouth = false;
    } else if (t < 2200) {
        // Look left with flat mouth
        eyeOffsetX = -7;
        pupilOffsetX = -5;
        rightUpperLidH = 0;
        rightLowerLidH = 9;
        flatMouth = true;
    } else if (t < 3200) {
        // Look right with flat mouth
        eyeOffsetX = 7;
        pupilOffsetX = 5;
        rightUpperLidH = 0;
        rightLowerLidH = 9;
        flatMouth = true;
    } else if (t < 3550) {
        // Return to center smile
        eyeOffsetX = 0;
        pupilOffsetX = 0;
        rightUpperLidH = 0;
        rightLowerLidH = 9;
        flatMouth = false;
    } else if (t < 3630) {
        // Fast right eyelid close
        eyeOffsetX = 0;
        pupilOffsetX = 0;
        flatMouth = false;

        uint32_t closeT = t - 3550;
        rightUpperLidH = (int)((closeT * CLOSED_UPPER_H) / 80);
        rightLowerLidH = 9 + (int)((closeT * (CLOSED_LOWER_H - 9)) / 80);
    } else if (t < 4150) {
        // Hold wink while expanding negative sparkle star
        eyeOffsetX = 0;
        pupilOffsetX = 0;
        rightUpperLidH = CLOSED_UPPER_H;
        rightLowerLidH = CLOSED_LOWER_H;
        flatMouth = false;

        uint32_t holdT = t - 3630;
        if (holdT >= 50 && holdT < 330) {
            uint32_t growT = holdT - 50;
            starRadius = 3 + (int)((growT * 23) / 280);
        } else {
            starRadius = 0;
        }
    } else if (t < 4230) {
        // Fast right eyelid open
        eyeOffsetX = 0;
        pupilOffsetX = 0;
        flatMouth = false;

        uint32_t openT = 4230 - t;
        rightUpperLidH = (int)((openT * CLOSED_UPPER_H) / 80);
        rightLowerLidH = 9 + (int)((openT * (CLOSED_LOWER_H - 9)) / 80);
    } else {
        // Rest in happy smile before next cycle
        eyeOffsetX = 0;
        pupilOffsetX = 0;
        rightUpperLidH = 0;
        rightLowerLidH = 9;
        flatMouth = false;
    }
}

void FaceFeelingGreat::draw(U8G2 &u8g2) const {
    BaseEyeSpec spec;
    spec.eyeOffsetX = eyeOffsetX;
    spec.pupilOffsetX = pupilOffsetX;
    spec.upperLidFlatH = 0;
    spec.rightUpperLidFlatH = rightUpperLidH;
    spec.rightLowerLidH = rightLowerLidH;
    FaceBase::drawEyes(u8g2, spec);

    drawFeelingGreatMouth(u8g2, eyeOffsetX, flatMouth);

    if (starRadius > 0) {
        int seamY = (FaceGeo::EYE_Y + FaceGeo::EYE_H / 2) - rightLowerLidH;
        int rightEdgeX = FaceGeo::EYE_R_X + (FaceGeo::EYE_W / 2) - 3;
        drawNegativeSparkleStar(u8g2, rightEdgeX, seamY, starRadius, rightUpperLidH, rightLowerLidH);
    }
}
