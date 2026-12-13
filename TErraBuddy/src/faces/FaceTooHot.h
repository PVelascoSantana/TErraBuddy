// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceTooHot.h
 * @brief Animated expression for high-temperature alert (rising mercury and blinking thermometers).
 */

#ifndef FACE_TOO_HOT_H
#define FACE_TOO_HOT_H

#include "PlantExpression.h"

class FaceTooHot : public IPlantFace {
public:
    void onEnter(uint32_t nowMs) override;
    void update(uint32_t nowMs) override;
    void draw(U8G2 &u8g2) const override;

private:
    uint32_t startMs = 0;
    int mercuryLevelPct = 0; // Mercury column fill percentage (0..100%)
    bool showThermometers = true;
};

#endif // FACE_TOO_HOT_H
