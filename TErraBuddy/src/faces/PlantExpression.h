// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file PlantExpression.h
 * @brief Plant expression identifiers and lightweight polymorphic face rendering interface.
 */

#ifndef PLANT_EXPRESSION_H
#define PLANT_EXPRESSION_H

#include <stdint.h>
#include <U8g2lib.h>

enum class PlantExpression : uint8_t {
    FEELING_GREAT = 0,
    THIRSTY,
    OVERWATERED,
    TOO_HOT,
    TOO_COLD,
    NEED_MORE_LIGHT,
    TOO_MUCH_LIGHT,
    SLEEPING,
    INDETERMINATE
};

// Each face updates its own timing state; drawing only uses the current frame.
class IPlantFace {
public:
    virtual ~IPlantFace() = default;
    virtual void onEnter(uint32_t nowMs) { (void)nowMs; }
    virtual void update(uint32_t nowMs) = 0;
    virtual void draw(U8G2 &u8g2) const = 0;
};

#endif // PLANT_EXPRESSION_H
