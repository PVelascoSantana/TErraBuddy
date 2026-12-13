// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceBase.h
 * @brief Shared OLED display geometry constants, eye specifications, and drawing primitives.
 */

#ifndef FACE_BASE_H
#define FACE_BASE_H

#include <stdint.h>
#include <U8g2lib.h>

namespace FaceGeo {
    // Shared 128×128 coordinates keep every expression aligned.
    constexpr int W = 128;
    constexpr int H = 128;
    constexpr int CX = 64;

    constexpr int EYE_W = 50;
    constexpr int EYE_H = 68;
    constexpr int EYE_GAP = 10;
    constexpr int EYE_CORNER_R = 8;
    constexpr int EYE_BORDER = 2;
    constexpr int PUPIL_SIDE_GAP = 9;

    constexpr int EYE_L_X = CX - (EYE_W + EYE_GAP) / 2;
    constexpr int EYE_R_X = CX + (EYE_W + EYE_GAP) / 2;
    constexpr int EYE_Y   = 55;

    constexpr int MOUTH_RADIUS = 23;
    constexpr int MOUTH_FLAT_Y = 92;
}

// Configurable eye frame and eyelid parameters
struct BaseEyeSpec {
    int centerY = FaceGeo::EYE_Y;
    int eyeOffsetX = 0;          // Horizontal offset applied to both eye frames
    int lowerLidH = 9;           // Default lower eyelid height
    int rightLowerLidH = -1;     // Right eye lower eyelid height override (>= 0)
    int upperLidFlatH = 0;       // Default flat upper eyelid height
    int rightUpperLidFlatH = -1; // Right eye flat upper eyelid override (>= 0)
    int upperLidSlantW = 0;
    int upperLidSlantH = 0;

    bool drawStandardPupil = true;
    int pupilTopOffset = 9;
    int pupilOffsetX = 0;
    int pupilSlantW = 0;
    int pupilSlantH = 0;
};

namespace FaceBase {
    void drawEye(U8G2 &u8g2, int cx, const BaseEyeSpec &spec, bool isLeftEye);
    void drawEyes(U8G2 &u8g2, const BaseEyeSpec &spec = BaseEyeSpec{});

    inline int getLidTopY(int centerY = FaceGeo::EYE_Y, int lowerLidH = 9) {
        return (centerY + FaceGeo::EYE_H / 2) - lowerLidH;
    }

    inline int getVisibleCenterY(int centerY = FaceGeo::EYE_Y, int lowerLidH = 9, int upperLidFlatH = 0) {
        int topInner = (centerY - FaceGeo::EYE_H / 2) + FaceGeo::EYE_BORDER + upperLidFlatH;
        int lidTopY = getLidTopY(centerY, lowerLidH);
        return (topInner + lidTopY) / 2;
    }

    void drawFilledSemicircleDown(U8G2 &u8g2, int cx, int flatY, int radius);
    void drawZigzagMouth(U8G2 &u8g2, int cx, int cy, int halfWidth, int amplitude, int segments, int thickness, int phaseShiftX = 0);
    void drawSegmentThick(U8G2 &u8g2, int x0, int y0, int x1, int y1, int thickness);
    void fillQuad(U8G2 &u8g2, int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3);
    void maskOuterRoundedCorners(U8G2 &u8g2, int left, int top, int w, int h, int r);
}

#endif // FACE_BASE_H
