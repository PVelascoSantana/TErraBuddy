// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file Catalogue.h
 *  @brief Built-in profiles and RAM-only candidate construction.
 */

#pragma once

#include "ProfileCodec.h"
#include "SessionContext.h"

namespace Catalogue {
    /** @brief Distinguishes filesystem contention from missing or invalid profiles. */
    enum class ReadFailure {
        None,
        Busy,
        Missing,
        Invalid
    };

    constexpr unsigned COUNT = 10;

    extern const char* const SLUGS[COUNT];

    bool builtin(const char* slug);
    uint32_t hash(const char* text);

    /** @brief Reads one built-in JSON profile and its content fingerprint. */
    bool read(const char* slug, JsonDocument& document, uint32_t& fingerprint, ReadFailure* failure = nullptr);
    /** @brief Prepares a validated built-in profile for a context change. */
    bool candidate(const char* slug, ContextCommand& command, ReadFailure* failure = nullptr);

    /** @brief Validates and constructs a provisional custom profile in RAM. */
    bool custom(JsonVariantConst request, ContextCommand& command);
    bool only(JsonVariantConst object, const char* const* names, size_t count);
}
