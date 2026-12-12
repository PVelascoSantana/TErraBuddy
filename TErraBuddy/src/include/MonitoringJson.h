/** @brief Bounded allocation-free JSON projection; never evaluates GPSAM. */
#pragma once

#include "MonitoringPublisher.h"

namespace MonitoringJson {
    constexpr size_t CAPACITY = 8192;

    // Return bytes written, or zero on overflow. Partial JSON must never be sent.
    size_t monitoring(const MonitoringSnapshot& s, uint32_t responseMs, char* out, size_t capacity);

    size_t display(const MonitoringSnapshot& s, char* out, size_t capacity);

    size_t device(const MonitoringSnapshot& s, const char* coreVersion, const char* sdkVersion,
                  const char* board, unsigned httpStackFree, char* out, size_t capacity);
}
