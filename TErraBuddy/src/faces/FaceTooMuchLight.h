// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceTooMuchLight.h
 * @brief Animated expression for high-light alert (expanding sun rays and squinting eyes).
 */

#ifndef FACE_TOO_MUCH_LIGHT_H
#define FACE_TOO_MUCH_LIGHT_H

#include "PlantExpression.h"

class FaceTooMuchLight : public IPlantFace {
public:
    void onEnter(uint32_t nowMs) override;
    void update(uint32_t nowMs) override;
    void draw(U8G2 &u8g2) const override;

private:
    uint32_t startMs = 0;
    int rayGrowPct = 0;     // Sun ray growth percentage (0..100%)
    int faceOffsetX = 0;    // Horizontal hide offset (0..-9 px)
    int faceOffsetY = 0;    // Vertical hide offset (0..+11 px)
    int eyeClosePct = 0;    // Eyelid closure percentage (0..100%)
    int pupilOffsetX = 0;   // Horizontal pupil peek offset (0..+6 px)
    bool happyMouth = true; // True for smile, false for zigzag mouth
};

#endif // FACE_TOO_MUCH_LIGHT_H
