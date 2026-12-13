// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceTooCold.h
 * @brief Animated expression for low-temperature alert (rotating snowflakes and shivering mouth).
 */

#ifndef FACE_TOO_COLD_H
#define FACE_TOO_COLD_H

#include "PlantExpression.h"

class FaceTooCold : public IPlantFace {
public:
    void onEnter(uint32_t nowMs) override;
    void update(uint32_t nowMs) override;
    void draw(U8G2 &u8g2) const override;

private:
    uint32_t startMs = 0;
    float rotationRad = 0.0f; // Current snowflake rotation angle in radians
    int shiverX = 0;          // Horizontal mouth shiver offset (-1..+1 px)
};

#endif // FACE_TOO_COLD_H
