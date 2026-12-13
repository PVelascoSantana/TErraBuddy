// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceNeedMoreLight.h
 * @brief Animated expression for low-light alert (bulb pupils and sad droop).
 */

#ifndef FACE_NEED_MORE_LIGHT_H
#define FACE_NEED_MORE_LIGHT_H

#include "PlantExpression.h"

class FaceNeedMoreLight : public IPlantFace {
public:
    void onEnter(uint32_t nowMs) override;
    void update(uint32_t nowMs) override;
    void draw(U8G2 &u8g2) const override;

private:
    uint32_t startMs = 0;
    bool bulbLit = false;
    bool happyMouth = false;
    int rayLength = 0;   // Light ray length inside the eye frame (0..8 px)
    int faceOffsetY = 0; // Vertical droop offset during the sad phase (0..8 px)
};

#endif // FACE_NEED_MORE_LIGHT_H
