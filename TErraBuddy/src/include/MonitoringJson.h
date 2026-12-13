// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file MonitoringJson.h
 *  @brief Bounded JSON projection of existing backend assessments.
 */

#pragma once

#include "MonitoringPublisher.h"

namespace MonitoringJson {
    constexpr size_t CAPACITY = 8192;

    /** @brief Writes one coherent monitoring response; returns zero on overflow. */
    size_t monitoring(const MonitoringSnapshot& s, uint32_t responseMs, char* out, size_t capacity);

    /** @brief Reports the existing physical display's availability and mode. */
    size_t display(const MonitoringSnapshot& s, char* out, size_t capacity);

    /** @brief Reports device capabilities and resource measurements. */
    size_t device(const MonitoringSnapshot& s, const char* coreVersion, const char* sdkVersion,
                  const char* board, unsigned httpStackFree, char* out, size_t capacity);
}
