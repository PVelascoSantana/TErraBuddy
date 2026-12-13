// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file FaceTooHot.cpp
 * @brief Animated expression for high-temperature alert (rising mercury and blinking thermometers).
 */

#include "FaceTooHot.h"
#include "FaceBase.h"

static void drawThermometerCasing(U8G2 &u8g2, int cx, int stemTop, int bulbCY, int stemW, int bulbR) {
    int stemX = cx - (stemW / 2);
    int stemH = bulbCY - stemTop;

    // Outer white tube and bulb
    u8g2.setDrawColor(1);
    u8g2.drawRBox(stemX, stemTop, stemW, stemH + 3, stemW / 2);
    u8g2.drawDisc(cx, bulbCY, bulbR, U8G2_DRAW_ALL);

    // Hollow black interior
    int innerStemW = stemW - 4;
    int innerStemX = cx - (innerStemW / 2);
    u8g2.setDrawColor(0);
    u8g2.drawRBox(innerStemX, stemTop + 2, innerStemW, stemH - 2, innerStemW / 2);
    u8g2.drawDisc(cx, bulbCY, bulbR - 2, U8G2_DRAW_ALL);
}

// Scale the filled column within the thermometer pupil.
static void drawThermometerMercury(U8G2 &u8g2, int cx, int innerTop, int innerBottom, int bulbCY, int bulbR, int mercuryLevelPct) {
    u8g2.setDrawColor(1);
    u8g2.drawDisc(cx, bulbCY, bulbR - 4, U8G2_DRAW_ALL);

    if (mercuryLevelPct > 0) {
        int maxBarH = (innerBottom - innerTop) + 2;
        int barH = (mercuryLevelPct * maxBarH) / 100;
        if (barH > 0) {
            int barY = innerBottom - barH + 2;
            u8g2.drawBox(cx - 1, barY, 2, barH);
        }
    }
}

static void drawThermometerTicks(U8G2 &u8g2, int tickX, int stemTop) {
    u8g2.setDrawColor(1);
    u8g2.drawHLine(tickX, stemTop + 6, 4);
    u8g2.drawHLine(tickX, stemTop + 12, 3);
    u8g2.drawHLine(tickX, stemTop + 18, 4);
}

static void drawThermometerEye(U8G2 &u8g2, int cx, int mercuryLevelPct, bool showThermometer) {
    BaseEyeSpec spec;
    spec.drawStandardPupil = false;
    FaceBase::drawEye(u8g2, cx, spec, cx < FaceGeo::CX);

    if (!showThermometer) {
        return;
    }

    int visibleCenterY = FaceBase::getVisibleCenterY(FaceGeo::EYE_Y, spec.lowerLidH, 0);
    int bulbCY  = visibleCenterY + 11;
    int stemTop = visibleCenterY - 22;
    const int bulbR = 9;
    const int stemW = 8;

    drawThermometerCasing(u8g2, cx, stemTop, bulbCY, stemW, bulbR);
    drawThermometerMercury(u8g2, cx, stemTop + 2, bulbCY - 5, bulbCY, bulbR, mercuryLevelPct);
    drawThermometerTicks(u8g2, cx - (stemW / 2) + stemW + 2, stemTop);
}

void FaceTooHot::onEnter(uint32_t nowMs) {
    startMs = nowMs;
    mercuryLevelPct = 0;
    showThermometers = true;
}

void FaceTooHot::update(uint32_t nowMs) {
    uint32_t t = (nowMs - startMs) % 4200;

    if (t < 2000) {
        // Rise mercury column from bulb to top
        mercuryLevelPct = (int)((t * 100) / 2000);
        showThermometers = true;
    } else if (t < 3800) {
        // Blink inner thermometers 5 times
        mercuryLevelPct = 100;
        uint32_t phaseInBlink = (t - 2000) % 360;
        showThermometers = (phaseInBlink >= 180);
    } else {
        // Brief hold before next cycle
        mercuryLevelPct = 100;
        showThermometers = true;
    }
}

void FaceTooHot::draw(U8G2 &u8g2) const {
    drawThermometerEye(u8g2, FaceGeo::EYE_L_X, mercuryLevelPct, showThermometers);
    drawThermometerEye(u8g2, FaceGeo::EYE_R_X, mercuryLevelPct, showThermometers);

    FaceBase::drawZigzagMouth(u8g2, FaceGeo::CX, 102, 23, 5, 6, 2, 0);
}
