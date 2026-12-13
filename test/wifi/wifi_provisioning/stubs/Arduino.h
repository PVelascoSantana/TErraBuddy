/** @file Arduino.h @brief Control time and serial dependencies in WiFi provisioning tests. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string>
using String = std::string;
extern uint32_t fakeNow;

inline uint32_t millis() {
    return fakeNow;
}

struct FakeSerial {
    void println(const char*) {
    }

    template <class... T> void printf(const char*, T...) {
    }
};

extern FakeSerial Serial;
extern unsigned sntpStarts;

inline void configTime(long, int, const char*, const char*) {
    ++sntpStarts;
}
