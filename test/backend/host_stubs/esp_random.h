/** @file esp_random.h @brief Use repeatable pseudo-random values in host tests. */
#pragma once
#include <stdint.h>

inline uint32_t esp_random() {
    static uint32_t x = 0x9e3779b9;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;

    return x;
}
