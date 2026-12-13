// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceBase.cpp
 * @brief Implementation of shared OLED drawing primitives, eye frames, eyelids, and mouth shapes.
 */

#include "FaceBase.h"
#include <math.h>
#include <stdlib.h>

static void drawEyeEyelids(U8G2 &u8g2, int left, int top, int w, int lidTopY, int lowerH, int upperH, const BaseEyeSpec &spec, bool isLeftEye) {
    u8g2.setDrawColor(1);

    if (lowerH > 0) {
        u8g2.drawBox(left + 1, lidTopY, w - 2, lowerH);
    }

    if (upperH > 0) {
        u8g2.drawBox(left + 1, top + 1, w - 2, upperH);
    }

    if (spec.upperLidSlantW > 0 && spec.upperLidSlantH > 0) {
        if (isLeftEye) {
            u8g2.drawTriangle(
                left + 1, top + 1,
                left + 1 + spec.upperLidSlantW, top + 1,
                left + 1, top + 1 + spec.upperLidSlantH
            );
        } else {
            int rightX = left + w - 2;
            u8g2.drawTriangle(
                rightX, top + 1,
                rightX - spec.upperLidSlantW, top + 1,
                rightX, top + 1 + spec.upperLidSlantH
            );
        }
    }
}

static void drawEyeStandardPupil(U8G2 &u8g2, int eyeCX, int cy, int innerW, int lidTopY, const BaseEyeSpec &spec, bool isLeftEye) {
    int pupilW = innerW - (FaceGeo::PUPIL_SIDE_GAP * 2);
    int pupilY = cy - spec.pupilTopOffset;
    int pupilH = lidTopY - pupilY;
    int pupilX = (eyeCX + spec.pupilOffsetX) - (pupilW / 2);

    if (pupilH <= 4) {
        return;
    }

    u8g2.setDrawColor(1);
    int cornerR = (pupilH < 10) ? (pupilH / 2) : 5;
    u8g2.drawRBox(pupilX, pupilY, pupilW, pupilH, cornerR);
    u8g2.drawBox(pupilX, lidTopY - cornerR, pupilW, cornerR);

    // Optional upper slant cutout on pupil
    if (spec.pupilSlantW > 0 && spec.pupilSlantH > 0) {
        u8g2.setDrawColor(0);
        if (isLeftEye) {
            u8g2.drawTriangle(
                pupilX - 1, pupilY - 1,
                pupilX + spec.pupilSlantW, pupilY - 1,
                pupilX - 1, pupilY + spec.pupilSlantH
            );
        } else {
            int rightEdge = pupilX + pupilW;
            u8g2.drawTriangle(
                rightEdge + 1, pupilY - 1,
                rightEdge - spec.pupilSlantW, pupilY - 1,
                rightEdge + 1, pupilY + spec.pupilSlantH
            );
        }
        u8g2.setDrawColor(1);
    }
}

void FaceBase::drawSegmentThick(U8G2 &u8g2, int x0, int y0, int x1, int y1, int thickness) {
    int offset = thickness / 2;
    for (int i = -offset; i <= offset; i++) {
        u8g2.drawLine(x0, y0 + i, x1, y1 + i);
        if (abs(y1 - y0) > abs(x1 - x0)) {
            u8g2.drawLine(x0 + i, y0, x1 + i, y1);
        }
    }
}

void FaceBase::fillQuad(U8G2 &u8g2, int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3) {
    u8g2.drawTriangle(x0, y0, x1, y1, x2, y2);
    u8g2.drawTriangle(x0, y0, x2, y2, x3, y3);
}

// Clear square-edge pixels left by layered eyelids and pupils.
void FaceBase::maskOuterRoundedCorners(U8G2 &u8g2, int left, int top, int w, int h, int r) {
    u8g2.setDrawColor(0);
    int r2 = r * r;
    for (int dy = 0; dy < r; dy++) {
        for (int dx = 0; dx < r; dx++) {
            int distX = r - dx;
            int distY = r - dy;
            if (distX * distX + distY * distY > r2) {
                u8g2.drawPixel(left + dx, top + dy);
                u8g2.drawPixel(left + w - 1 - dx, top + dy);
                u8g2.drawPixel(left + dx, top + h - 1 - dy);
                u8g2.drawPixel(left + w - 1 - dx, top + h - 1 - dy);
            }
        }
    }
    u8g2.setDrawColor(1);
}

void FaceBase::drawEye(U8G2 &u8g2, int cx, const BaseEyeSpec &spec, bool isLeftEye) {
    const int w = FaceGeo::EYE_W;
    const int h = FaceGeo::EYE_H;
    const int r = FaceGeo::EYE_CORNER_R;
    const int border = FaceGeo::EYE_BORDER;

    int eyeCX = cx + spec.eyeOffsetX;
    int cy    = spec.centerY;
    int left  = eyeCX - (w / 2);
    int top   = cy - (h / 2);

    // Outer white frame
    u8g2.setDrawColor(1);
    u8g2.drawRBox(left, top, w, h, r);

    // Inner black background
    int innerW = w - (border * 2);
    int innerH = h - (border * 2);
    int innerR = (r > border) ? (r - border) : 1;
    u8g2.setDrawColor(0);
    u8g2.drawRBox(left + border, top + border, innerW, innerH, innerR);

    int lowerH = (!isLeftEye && spec.rightLowerLidH >= 0) ? spec.rightLowerLidH : spec.lowerLidH;
    int upperH = (!isLeftEye && spec.rightUpperLidFlatH >= 0) ? spec.rightUpperLidFlatH : spec.upperLidFlatH;
    int lidTopY = (top + h) - lowerH;

    drawEyeEyelids(u8g2, left, top, w, lidTopY, lowerH, upperH, spec, isLeftEye);

    if (spec.drawStandardPupil) {
        drawEyeStandardPupil(u8g2, eyeCX, cy, innerW, lidTopY, spec, isLeftEye);
    }

    maskOuterRoundedCorners(u8g2, left, top, w, h, r);
}

void FaceBase::drawEyes(U8G2 &u8g2, const BaseEyeSpec &spec) {
    drawEye(u8g2, FaceGeo::EYE_L_X, spec, true);
    drawEye(u8g2, FaceGeo::EYE_R_X, spec, false);
}

void FaceBase::drawFilledSemicircleDown(U8G2 &u8g2, int cx, int flatY, int radius) {
    int r2 = radius * radius;
    for (int dx = -radius; dx <= radius; dx++) {
        int dy = (int)roundf(sqrtf((float)(r2 - dx * dx)));
        u8g2.drawVLine(cx + dx, flatY, dy + 1);
    }
}

void FaceBase::drawZigzagMouth(U8G2 &u8g2, int cx, int cy, int halfWidth, int amplitude, int segments, int thickness, int phaseShiftX) {
    int totalW = halfWidth * 2;
    int prevX = cx - halfWidth + phaseShiftX;
    int prevY = cy;

    for (int i = 1; i <= segments; i++) {
        int x = (cx - halfWidth) + (totalW * i) / segments + phaseShiftX;
        int y = cy;
        if (i < segments) {
            y = (i % 2 == 1) ? (cy - amplitude) : (cy + amplitude);
        }
        drawSegmentThick(u8g2, prevX, prevY, x, y, thickness);
        prevX = x;
        prevY = y;
    }
}
