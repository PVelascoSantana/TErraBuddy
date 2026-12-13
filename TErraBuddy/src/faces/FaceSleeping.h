// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceSleeping.h
 * @brief Animated expression for sleeping state (gentle breathing eyes and floating Z animation).
 */

#ifndef FACE_SLEEPING_H
#define FACE_SLEEPING_H

#include "PlantExpression.h"

class FaceSleeping : public IPlantFace {
public:
    void onEnter(uint32_t nowMs) override;
    void update(uint32_t nowMs) override;
    void draw(U8G2 &u8g2) const override;

private:
    uint32_t startMs = 0;
    int breathGrowW = 0;  // Gentle eye width expansion during inhale (0..6 px)
    int breathGrowH = 0;  // Gentle eye height expansion during inhale (0..8 px)
    int zProgressPct = 0; // Floating Z travel progress (0..100%)
};

#endif // FACE_SLEEPING_H
