// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file PlantFaceController.h
 * @brief State controller managing active plant expressions and frame updates on U8g2.
 */

#ifndef PLANT_FACE_CONTROLLER_H
#define PLANT_FACE_CONTROLLER_H

#include <stdint.h>
#include <U8g2lib.h>
#include "PlantExpression.h"
#include "FaceFeelingGreat.h"
#include "FaceThirsty.h"
#include "FaceOverwatered.h"
#include "FaceTooHot.h"
#include "FaceTooCold.h"
#include "FaceNeedMoreLight.h"
#include "FaceTooMuchLight.h"
#include "FaceSleeping.h"
#include "FaceIndeterminate.h"

class PlantFaceController {
public:
    PlantFaceController();

    // Switch active expression and reset its animation cycle
    void setExpression(PlantExpression expr, uint32_t nowMs = 0);
    PlantExpression getExpression() const { return currentExpr; }

    // Advance active animation state using current millisecond timestamp
    void update(uint32_t nowMs);

    // Render active expression frame into the U8g2 buffer
    void draw(U8G2 &u8g2) const;

private:
    PlantExpression currentExpr;
    IPlantFace *activeFace;

    FaceFeelingGreat   faceGreat;
    FaceThirsty        faceThirsty;
    FaceOverwatered    faceOverwatered;
    FaceTooHot         faceTooHot;
    FaceTooCold        faceTooCold;
    FaceNeedMoreLight  faceNeedMoreLight;
    FaceTooMuchLight   faceTooMuchLight;
    FaceSleeping       faceSleeping;
    FaceIndeterminate  faceIndeterminate;
};

#endif // PLANT_FACE_CONTROLLER_H
