/** @file esp_random.h @brief Make provisioning randomness repeatable on the host. */
#pragma once
#include <stdint.h>

inline uint32_t esp_random() {
    static uint32_t v = 1;
    v = v * 1664525u + 1013904223u;

    return v >> 16;
}
