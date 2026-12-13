// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceOverwatered.cpp
 * @brief Animated expression for overwatered alert (rising water waves, floating face, and surprise mouth).
 */

#include "FaceOverwatered.h"
#include "FaceBase.h"

static void drawExpandedPupil(U8G2 &u8g2, int eyeCX, int cy, int innerW, int lidTopY, int pupilOffsetX, int pupilGrowPx) {
    u8g2.setDrawColor(1);
    int basePupilW = innerW - (FaceGeo::PUPIL_SIDE_GAP * 2);
    int pupilW = basePupilW + (pupilGrowPx * 2);
    int pupilY = cy - (9 + pupilGrowPx);
    int pupilH = lidTopY - pupilY;
    int pupilX = (eyeCX + pupilOffsetX) - (pupilW / 2);

    if (pupilH > 4) {
        int cornerR = (pupilH < 10) ? (pupilH / 2) : 5;
        u8g2.drawRBox(pupilX, pupilY, pupilW, pupilH, cornerR);
        u8g2.drawBox(pupilX, lidTopY - cornerR, pupilW, cornerR);
    }
}

static void drawEyeWithPupilGrow(U8G2 &u8g2, int cx, int cy, int eyeOffsetX, int pupilOffsetX, int lowerLidH, int pupilGrowPx) {
    const int w = FaceGeo::EYE_W;
    const int h = FaceGeo::EYE_H;
    const int r = FaceGeo::EYE_CORNER_R;
    const int border = FaceGeo::EYE_BORDER;

    int eyeCX = cx + eyeOffsetX;
    int left  = eyeCX - (w / 2);
    int top   = cy - (h / 2);

    // Outer white frame
    u8g2.setDrawColor(1);
    u8g2.drawRBox(left, top, w, h, r);

    // Black interior
    int innerW = w - (border * 2);
    int innerH = h - (border * 2);
    int innerR = (r > border) ? (r - border) : 1;
    u8g2.setDrawColor(0);
    u8g2.drawRBox(left + border, top + border, innerW, innerH, innerR);

    // Expanded pupil and lower eyelid
    int lidTopY = (top + h) - lowerLidH;
    drawExpandedPupil(u8g2, eyeCX, cy, innerW, lidTopY, pupilOffsetX, pupilGrowPx);

    if (lowerLidH > 0) {
        u8g2.drawBox(left + 1, lidTopY, w - 2, lowerLidH);
    }

    FaceBase::maskOuterRoundedCorners(u8g2, left, top, w, h, r);
}

// Stagger wave rows so horizontal motion reads as rising water.
static void drawWaterWaves(U8G2 &u8g2, int waterTopY, int waveShiftX) {
    if (waterTopY >= FaceGeo::H) return;

    const int rowPatterns[5][7] = {
        { 0, 26, 34, 44, 86, 38, -1 },
        { 6, 18, 30, 32, 70, 24, 102 },
        { 0, 38, 48, 28, 84, 44, -1 },
        { 10, 22, 40, 42, 90, 30, -1 },
        { 2, 16, 26, 36, 72, 20, 100 }
    };

    const int rowStep = 5;
    const int lineThickness = 2;
    int rowIdx = 0;

    u8g2.setDrawColor(1);
    for (int y = waterTopY; y + lineThickness <= FaceGeo::H; y += rowStep) {
        const int *pat = rowPatterns[rowIdx % 5];
        int dir = (rowIdx % 2 == 0) ? waveShiftX : (FaceGeo::W - waveShiftX);

        for (int i = 0; i < 6; i += 2) {
            int startX = pat[i];
            int len = pat[i + 1];
            if (startX >= 0 && len > 0) {
                int x = (startX + dir) % FaceGeo::W;
                if (x + len <= FaceGeo::W) {
                    u8g2.drawBox(x, y, len, lineThickness);
                } else {
                    int part1 = FaceGeo::W - x;
                    u8g2.drawBox(x, y, part1, lineThickness);
                    u8g2.drawBox(0, y, len - part1, lineThickness);
                }
            }
        }
        rowIdx++;
    }
}

void FaceOverwatered::onEnter(uint32_t nowMs) {
    startMs = nowMs;
    waterTopY = FaceGeo::H;
    faceOffsetY = 0;
    waveShiftX = 0;
    eyeOffsetX = 0;
    pupilOffsetX = 0;
    pupilGrowPx = 0;
    mouthMode = MouthMode::LINE;
}

void FaceOverwatered::update(uint32_t nowMs) {
    uint32_t elapsed = nowMs - startMs;
    waveShiftX = (int)((elapsed / 55) % FaceGeo::W);

    uint32_t t = elapsed % 7600;

    constexpr int MAX_FLOAT_UP = 21;
    constexpr int WATER_EMPTY  = 128;
    constexpr int WATER_START  = 109;
    constexpr int WATER_HIGH   = 48;

    eyeOffsetX = 0;
    pupilOffsetX = 0;
    pupilGrowPx = 0;

    if (t < 800) {
        // Dry idle state with line mouth
        waterTopY = WATER_EMPTY;
        faceOffsetY = 0;
        mouthMode = MouthMode::LINE;
    } else if (t < 1600) {
        // Rising water triggers surprise mouth and wide pupils
        int dt = (int)(t - 800);
        waterTopY = WATER_EMPTY - (dt * (WATER_EMPTY - WATER_START)) / 800;
        faceOffsetY = 0;
        mouthMode = MouthMode::CIRCLE;

        if (dt < 360) {
            pupilGrowPx = (dt * 6) / 360;
        } else {
            pupilGrowPx = ((800 - dt) * 6) / 440;
        }
    } else if (t < 3500) {
        // Float upward as water submerges the mouth
        int dt = (int)(t - 1600);
        int upPx = (dt * MAX_FLOAT_UP) / 1900;
        faceOffsetY = -upPx;
        waterTopY = WATER_START - (dt * (WATER_START - WATER_HIGH)) / 1900;

        int currentMouthY = 100 + faceOffsetY;
        mouthMode = (waterTopY <= currentMouthY + 5) ? MouthMode::SUBMERGED : MouthMode::CIRCLE;
    } else if (t < 4600) {
        // Look left at top water level
        faceOffsetY = -MAX_FLOAT_UP;
        waterTopY = WATER_HIGH;
        mouthMode = MouthMode::SUBMERGED;
        eyeOffsetX = -7;
        pupilOffsetX = -5;
    } else if (t < 5700) {
        // Look right at top water level
        faceOffsetY = -MAX_FLOAT_UP;
        waterTopY = WATER_HIGH;
        mouthMode = MouthMode::SUBMERGED;
        eyeOffsetX = 7;
        pupilOffsetX = 5;
    } else if (t < 6900) {
        // Drain water and descend back to center
        int dt = (int)(t - 5700);
        int remainingUp = MAX_FLOAT_UP - (dt * MAX_FLOAT_UP) / 1200;
        faceOffsetY = -remainingUp;
        waterTopY = WATER_HIGH + (dt * (WATER_EMPTY - WATER_HIGH)) / 1200;

        int currentMouthY = 100 + faceOffsetY;
        mouthMode = (waterTopY > currentMouthY + 4) ? MouthMode::LINE : MouthMode::SUBMERGED;
    } else {
        // Rest in dry idle state
        waterTopY = WATER_EMPTY;
        faceOffsetY = 0;
        mouthMode = MouthMode::LINE;
    }
}

void FaceOverwatered::draw(U8G2 &u8g2) const {
    int currentEyeY = FaceGeo::EYE_Y + faceOffsetY;
    int eyeBottomY  = currentEyeY + (FaceGeo::EYE_H / 2);

    int lowerLidH = 9;
    int defaultLidTopY = eyeBottomY - 9;
    if (waterTopY < defaultLidTopY) {
        lowerLidH = eyeBottomY - waterTopY;
        if (lowerLidH > 20) lowerLidH = 20;
    }

    drawEyeWithPupilGrow(u8g2, FaceGeo::EYE_L_X, currentEyeY, eyeOffsetX, pupilOffsetX, lowerLidH, pupilGrowPx);
    drawEyeWithPupilGrow(u8g2, FaceGeo::EYE_R_X, currentEyeY, eyeOffsetX, pupilOffsetX, lowerLidH, pupilGrowPx);

    // Mouth shifts vertically with the face until submerged
    int mouthCX = FaceGeo::CX + (eyeOffsetX / 2);
    int mouthY  = 100 + faceOffsetY;
    u8g2.setDrawColor(1);
    if (mouthMode == MouthMode::LINE) {
        u8g2.drawBox(mouthCX - 18, mouthY, 36, 2);
    } else if (mouthMode == MouthMode::CIRCLE) {
        u8g2.drawCircle(mouthCX, mouthY, 7, U8G2_DRAW_ALL);
        u8g2.drawCircle(mouthCX, mouthY, 6, U8G2_DRAW_ALL);
    }

    drawWaterWaves(u8g2, waterTopY, waveShiftX);
}
