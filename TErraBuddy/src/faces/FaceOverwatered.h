// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceOverwatered.h
 * @brief Animated expression for overwatered alert (rising water waves, floating face, and surprise mouth).
 */

#ifndef FACE_OVERWATERED_H
#define FACE_OVERWATERED_H

#include "PlantExpression.h"

class FaceOverwatered : public IPlantFace {
public:
    void onEnter(uint32_t nowMs) override;
    void update(uint32_t nowMs) override;
    void draw(U8G2 &u8g2) const override;

private:
    enum class MouthMode : uint8_t {
        LINE = 0,
        CIRCLE,
        SUBMERGED
    };

    uint32_t startMs = 0;
    int waterTopY = 128;   // Top Y coordinate of the water waves (128 = empty)
    int faceOffsetY = 0;   // Upward floating vertical offset (0..-21 px)
    int waveShiftX = 0;    // Horizontal wave scroll offset
    int eyeOffsetX = 0;    // Horizontal eye look offset
    int pupilOffsetX = 0;  // Horizontal pupil look offset
    int pupilGrowPx = 0;   // Symmetric pupil expansion in pixels (0..6 px)
    MouthMode mouthMode = MouthMode::LINE;
};

#endif // FACE_OVERWATERED_H
