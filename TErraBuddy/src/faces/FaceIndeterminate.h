// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceIndeterminate.h
 * @brief Animated expression for indeterminate/loading state (synchronized rotating gears).
 */

#ifndef FACE_INDETERMINATE_H
#define FACE_INDETERMINATE_H

#include "PlantExpression.h"

class FaceIndeterminate : public IPlantFace {
public:
    void onEnter(uint32_t nowMs) override;
    void update(uint32_t nowMs) override;
    void draw(U8G2 &u8g2) const override;

private:
    uint32_t startMs = 0;
    float gearAngleRad = 0.0f; // Synchronized rotation angle for both eye gears
};

#endif // FACE_INDETERMINATE_H
