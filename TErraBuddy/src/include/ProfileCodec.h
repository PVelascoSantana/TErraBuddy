// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file ProfileCodec.h
 *  @brief Shared botanical schema validation for built-in and custom profiles.
 */

#pragma once
#include "ProfileStore.h"
#include "BoundedJson.h"

namespace ProfileCodec {
    /** @brief Decodes a complete profile without publishing partial results. */
    bool decode(JsonVariantConst document, const char* slug, BotanicalProfile& out, bool custom = false);
    /** @brief Copies validated bounded text into a fixed-size buffer. */
    bool text(JsonVariantConst value, char* out, size_t capacity, bool emptyAllowed = false);
}
