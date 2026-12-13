// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceThirsty.h
 * @brief Animated expression for low-moisture alert (sweat drop, heavy eyelids, and panting tongue).
 */

#ifndef FACE_THIRSTY_H
#define FACE_THIRSTY_H

#include "PlantExpression.h"

class FaceThirsty : public IPlantFace {
public:
    void onEnter(uint32_t nowMs) override;
    void update(uint32_t nowMs) override;
    void draw(U8G2 &u8g2) const override;

private:
    uint32_t startMs = 0;
    int dropOffsetY = 0;   // Vertical drop offset (0..12 px)
    int tongueStretch = 0; // Panting tongue extension (0..2 px)
    int lidDropH = 0;      // Slanted upper eyelid drop (0..14 px)
    int faceOffsetY = 0;   // Vertical head nod offset (0..8 px)
};

#endif // FACE_THIRSTY_H
