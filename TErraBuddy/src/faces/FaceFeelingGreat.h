// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceFeelingGreat.h
 * @brief Animated expression for optimal plant state (smile, side glances, and winking sparkle).
 */

#ifndef FACE_FEELING_GREAT_H
#define FACE_FEELING_GREAT_H

#include "PlantExpression.h"

class FaceFeelingGreat : public IPlantFace {
public:
    void onEnter(uint32_t nowMs) override;
    void update(uint32_t nowMs) override;
    void draw(U8G2 &u8g2) const override;

private:
    uint32_t startMs = 0;
    int eyeOffsetX = 0;     // Horizontal eye look offset (-7..+7 px)
    int pupilOffsetX = 0;   // Horizontal pupil look offset (-5..+5 px)
    int rightUpperLidH = 0; // Right eye upper eyelid height during wink
    int rightLowerLidH = 9; // Right eye lower eyelid height during wink
    int starRadius = 0;     // Negative sparkle star radius (0..26 px)
    bool flatMouth = false; // True for flat glance mouth, false for smile
};

#endif // FACE_FEELING_GREAT_H
