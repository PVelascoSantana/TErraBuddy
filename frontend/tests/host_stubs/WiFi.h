#pragma once
#include <stdint.h>
struct IPAddress {
    uint8_t bytes[4]{192,168,1,50};
    uint8_t operator[](unsigned index) const { return bytes[index]; }
};
struct WiFiShim { IPAddress localIP() const { return {}; } };
extern WiFiShim WiFi;
