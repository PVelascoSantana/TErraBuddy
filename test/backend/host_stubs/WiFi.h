/** @file WiFi.h @brief Supply a stable local address and SSID to host HTTP tests. */
#pragma once
#include <stdint.h>
#include <string>

struct IPAddress {
    uint8_t bytes[4]{192, 168, 1, 50};

    uint8_t operator[](unsigned index) const {
        return bytes[index];
    }
};

struct WiFiShim {
    IPAddress localIP() const {
        return {};
    }

    std::string SSID() const {
        return "TErraBuddy-test-network";
    }
};

extern WiFiShim WiFi;
