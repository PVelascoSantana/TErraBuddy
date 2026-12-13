// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file PlantFaceController.cpp
 * @brief State machine implementation routing updates and rendering to the active plant face.
 */

#include "PlantFaceController.h"

PlantFaceController::PlantFaceController()
: currentExpr(PlantExpression::INDETERMINATE),
activeFace(nullptr) {}

// Keep the current animation phase until the expression actually changes.
void PlantFaceController::setExpression(PlantExpression expr, uint32_t nowMs) {
    if (expr == currentExpr && activeFace != nullptr) return;
    currentExpr = expr;

    switch (expr) {
        case PlantExpression::FEELING_GREAT:   activeFace = &faceGreat;         break;
        case PlantExpression::THIRSTY:         activeFace = &faceThirsty;       break;
        case PlantExpression::OVERWATERED:     activeFace = &faceOverwatered;   break;
        case PlantExpression::TOO_HOT:         activeFace = &faceTooHot;        break;
        case PlantExpression::TOO_COLD:        activeFace = &faceTooCold;       break;
        case PlantExpression::NEED_MORE_LIGHT: activeFace = &faceNeedMoreLight; break;
        case PlantExpression::TOO_MUCH_LIGHT:  activeFace = &faceTooMuchLight;  break;
        case PlantExpression::SLEEPING:        activeFace = &faceSleeping;      break;
        case PlantExpression::INDETERMINATE:
        default:                               activeFace = &faceIndeterminate; break;
    }

    activeFace->onEnter(nowMs);
}

void PlantFaceController::update(uint32_t nowMs) {
    if (activeFace) {
        activeFace->update(nowMs);
    }
}

void PlantFaceController::draw(U8G2 &u8g2) const {
    if (activeFace) {
        activeFace->draw(u8g2);
    }
}
