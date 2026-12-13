/** @file WiFi.h @brief Control station and access-point states during recovery tests. */
#pragma once
#include "Arduino.h"
#include <string>

class IPAddress {
    uint8_t bytes[4];

  public:
    IPAddress(uint8_t a = 0, uint8_t b = 0, uint8_t c = 0, uint8_t d = 0) : bytes{a, b, c, d} {
    }

    uint8_t operator[](unsigned i) const {
        return bytes[i];
    }

    explicit operator uint32_t() const {
        return uint32_t(bytes[0]) | uint32_t(bytes[1]) << 8 | uint32_t(bytes[2]) << 16 |
               uint32_t(bytes[3]) << 24;
    }
};

enum Mode { WIFI_OFF, WIFI_STA, WIFI_AP, WIFI_AP_STA };

constexpr int WL_CONNECTED = 3;

struct FakeWiFi {
    Mode current = WIFI_OFF;
    bool autoReconnect = false, connected = false, ap = false, ramOnly = false;
    std::string ssid, password, apPassword;
    IPAddress ip;

    void persistent(bool x) {
        ramOnly = !x;
    }

    bool setAutoReconnect(bool x) {
        autoReconnect = x;

        return true;
    }

    bool mode(Mode m) {
        current = m;

        if (m == WIFI_OFF || m == WIFI_AP) {
            connected = false;
            ip = IPAddress();
        }

        if (m == WIFI_OFF || m == WIFI_STA)
            ap = false;
        return true;
    }

    bool softAPConfig(IPAddress, IPAddress, IPAddress) {
        return true;
    }

    bool softAP(const char*, const char* p, int, int, int) {
        ap = true;
        apPassword = p;

        return true;
    }

    int begin(const char* s, const char* p) {
        ssid = s;
        password = p;
        connected = false;
        ip = IPAddress();

        return 0;
    }

    int status() {
        return connected ? WL_CONNECTED : 0;
    }

    IPAddress localIP() {
        return ip;
    }

    std::string SSID() {
        return ssid;
    }

    bool disconnect(bool, bool) {
        connected = false;
        ip = IPAddress();

        return true;
    }

    bool reconnect() {
        return true;
    }
};

extern FakeWiFi WiFi;
