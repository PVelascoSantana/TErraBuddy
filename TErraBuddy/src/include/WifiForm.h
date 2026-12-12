#pragma once

#include <stddef.h>
#include <stdint.h>

namespace WifiForm {
    struct Credentials {
        uint8_t version = 1;
        char ssid[33]{};
        char password[64]{};
    };

    static_assert(sizeof(Credentials) == 98, "Unexpected WiFi record layout");

    // WPA/WPA2/WPA3 personal passphrases (8–63 printable ASCII bytes).
    bool valid(const Credentials& value);

    // Bounded URL-encoded POST body; all three fields required exactly once.
    bool parse(const char* body, size_t length, const char* token, Credentials& out);

    void wipe(void* data, size_t length);
}
