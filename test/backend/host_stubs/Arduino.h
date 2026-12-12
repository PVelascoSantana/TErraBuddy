// Host-only shim: the profile header needs no Arduino implementation for these tests.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <cstdio>

struct SerialShim {
    template <class... Args> int printf(const char* fmt, Args... args) {
        return std::snprintf(buffer, sizeof(buffer), fmt, args...);
    }

    void println(const char*) {
    }

    int available() {
        return 0;
    }

    int read() {
        return -1;
    }

    void write(const uint8_t*, size_t) {
    }

    void flush() {
    }

    char buffer[256]{};
};

extern SerialShim Serial;

inline void delay(unsigned) {
}

inline uint32_t millis() {
    return 1000;
}
