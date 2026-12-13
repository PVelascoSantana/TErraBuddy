// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceThirsty.cpp
 * @brief Animated expression for low-moisture alert (falling sweat drop, heavy eyelids, and panting tongue).
 */

#include "FaceThirsty.h"
#include "FaceBase.h"
#include <math.h>

// Join a pointed tip to the round sweat drop without a bitmap.
static void drawWaterDrop(U8G2 &u8g2, int tipX, int tipY, int radius, int tipHeight) {
    int discCY = tipY + tipHeight;
    u8g2.drawDisc(tipX, discCY, radius, U8G2_DRAW_ALL);

    int dyTan = (radius * radius) / tipHeight;
    int tanY  = discCY - dyTan;
    int tanDX = (int)roundf(sqrtf((float)(radius * radius - dyTan * dyTan)));

    u8g2.drawTriangle(tipX, tipY, tipX - tanDX, tanY, tipX + tanDX, tanY);
}

static void drawSlantedUpperLid(U8G2 &u8g2, int eyeCX, int eyeCY, int lidDropH, bool isLeftEye) {
    int left = eyeCX - (FaceGeo::EYE_W / 2);
    int top  = eyeCY - (FaceGeo::EYE_H / 2);
    int baseY = top + 1 + lidDropH;

    u8g2.setDrawColor(1);
    if (lidDropH > 0) {
        u8g2.drawBox(left + 1, top + 1, FaceGeo::EYE_W - 2, lidDropH);
    }

    const int slantW = 35;
    const int slantH = 26;
    if (isLeftEye) {
        u8g2.drawTriangle(
            left + 1, baseY,
            left + 1 + slantW, baseY,
            left + 1, baseY + slantH
        );
    } else {
        int rightX = left + FaceGeo::EYE_W - 2;
        u8g2.drawTriangle(
            rightX, baseY,
            rightX - slantW, baseY,
            rightX, baseY + slantH
        );
    }
}

static void maskEyeCorners(U8G2 &u8g2, int eyeCX, int eyeCY) {
    FaceBase::maskOuterRoundedCorners(
        u8g2,
        eyeCX - (FaceGeo::EYE_W / 2),
                                      eyeCY - (FaceGeo::EYE_H / 2),
                                      FaceGeo::EYE_W,
                                      FaceGeo::EYE_H,
                                      FaceGeo::EYE_CORNER_R
    );
}

static void drawPantingMouth(U8G2 &u8g2, int mouthCX, int mouthY, int tongueStretch) {
    u8g2.setDrawColor(1);
    int mouthLeft = mouthCX - 23;
    int mouthRight = mouthCX + 23;
    u8g2.drawBox(mouthLeft, mouthY, mouthRight - mouthLeft + 1, 2);

    // Panting tongue outline
    int tongueCX = mouthCX + 9;
    const int tongueR = 8;
    int arcJoinY = mouthY + 10 + tongueStretch;
    int cylHeight = (arcJoinY - mouthY) + 1;

    u8g2.drawBox(tongueCX - tongueR, mouthY, 2, cylHeight);
    u8g2.drawBox(tongueCX + tongueR - 1, mouthY, 2, cylHeight);
    u8g2.drawCircle(tongueCX, arcJoinY, tongueR, U8G2_DRAW_LOWER_LEFT | U8G2_DRAW_LOWER_RIGHT);
    u8g2.drawCircle(tongueCX, arcJoinY, tongueR - 1, U8G2_DRAW_LOWER_LEFT | U8G2_DRAW_LOWER_RIGHT);
}

void FaceThirsty::onEnter(uint32_t nowMs) {
    startMs = nowMs;
    dropOffsetY = 0;
    tongueStretch = 0;
    lidDropH = 0;
    faceOffsetY = 0;
}

void FaceThirsty::update(uint32_t nowMs) {
    uint32_t elapsed = nowMs - startMs;

    // Independent sweat drop and tongue panting rhythms
    dropOffsetY = (int)(((elapsed % 1800) * 12) / 1800);
    tongueStretch = ((elapsed / 450) % 2 == 0) ? 0 : 2;

    constexpr int MAX_LID_DROP = 14;
    constexpr int MAX_NOD_Y    = 8;
    uint32_t t = elapsed % 4400;

    if (t < 900) {
        // Tired idle state
        lidDropH = 0;
        faceOffsetY = 0;
    } else if (t < 1700) {
        // Lower slanted upper eyelids
        lidDropH = (int)(((t - 900) * MAX_LID_DROP) / 800);
        faceOffsetY = 0;
    } else if (t < 2100) {
        // Nod head downward
        lidDropH = MAX_LID_DROP;
        faceOffsetY = (int)(((t - 1700) * MAX_NOD_Y) / 400);
    } else if (t < 2400) {
        // Hold lowered head
        lidDropH = MAX_LID_DROP;
        faceOffsetY = MAX_NOD_Y;
    } else if (t < 2800) {
        // Raise head back up
        lidDropH = MAX_LID_DROP;
        faceOffsetY = MAX_NOD_Y - (int)(((t - 2400) * MAX_NOD_Y) / 400);
    } else if (t < 3600) {
        // Reopen slanted upper eyelids
        lidDropH = MAX_LID_DROP - (int)(((t - 2800) * MAX_LID_DROP) / 800);
        faceOffsetY = 0;
    } else {
        // Rest before next cycle
        lidDropH = 0;
        faceOffsetY = 0;
    }
}

void FaceThirsty::draw(U8G2 &u8g2) const {
    int currentEyeY = FaceGeo::EYE_Y + faceOffsetY;

    BaseEyeSpec spec;
    spec.centerY        = currentEyeY;
    spec.pupilSlantW    = 21;
    spec.pupilSlantH    = 27;
    spec.upperLidSlantW = 0;
    spec.upperLidSlantH = 0;
    FaceBase::drawEyes(u8g2, spec);

    drawSlantedUpperLid(u8g2, FaceGeo::EYE_L_X, currentEyeY, lidDropH, true);
    drawSlantedUpperLid(u8g2, FaceGeo::EYE_R_X, currentEyeY, lidDropH, false);
    maskEyeCorners(u8g2, FaceGeo::EYE_L_X, currentEyeY);
    maskEyeCorners(u8g2, FaceGeo::EYE_R_X, currentEyeY);

    drawWaterDrop(u8g2, 118, 1 + dropOffsetY, 7, 13);
    drawPantingMouth(u8g2, FaceGeo::CX, 96 + faceOffsetY, tongueStretch);
}
