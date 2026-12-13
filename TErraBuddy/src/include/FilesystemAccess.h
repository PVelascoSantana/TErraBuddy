// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file FilesystemAccess.h
 *  @brief Serialises logger and HTTP filesystem operations.
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace FilesystemAccess {
    /** @brief Creates the shared filesystem mutex. */
    bool begin();
    bool ready();

    /** @brief Holds the filesystem mutex for one short operation. */
    class Guard {
    public:
        explicit Guard(TickType_t wait = portMAX_DELAY);
        ~Guard();

        explicit operator bool() const {
            return acquired;
        }

        Guard(const Guard&) = delete;
        Guard& operator=(const Guard&) = delete;

    private:
        bool acquired = false, locked = false;
    };
}
