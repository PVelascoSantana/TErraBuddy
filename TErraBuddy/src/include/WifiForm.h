// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file WifiForm.h
 *  @brief Bounded parsing and validation of WiFi provisioning forms.
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

namespace WifiForm {
    /** @brief Fixed-size WiFi record held in RAM or the WiFi NVS namespace. */
    struct Credentials {
        uint8_t version = 1;
        char ssid[33]{};
        char password[64]{};
    };

    static_assert(sizeof(Credentials) == 98, "Unexpected WiFi record layout");

    /** @brief Validates an SSID and an 8–63-byte personal-network passphrase. */
    bool valid(const Credentials& value);

    /** @brief Parses a bounded URL-encoded body with three required fields. */
    bool parse(const char* body, size_t length, const char* token, Credentials& out);

    /** @brief Overwrites credentials with zeroes after use. */
    void wipe(void* data, size_t length);
}
