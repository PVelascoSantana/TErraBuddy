// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file WifiForm.cpp
 *  @brief Parses bounded WiFi credentials without retaining request bodies.
 */

#include "include/WifiForm.h"
#include <string.h>

namespace WifiForm {
    void wipe(void* data, size_t length) {
        volatile unsigned char* p = static_cast<volatile unsigned char*>(data);
        while (length--)
            *p++ = 0;
    }

    static int hex(unsigned char c) {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        return -1;
    }

    static bool decode(const char* s, size_t n, char* out, size_t cap) {
        size_t used = 0;

        for (size_t i = 0; i < n; ++i) {
            unsigned char c = s[i];

            if (c == '+')
                c = ' ';
            else if (c == '%') {
                if (n - i < 3)
                    return false;
                int a = hex(s[i + 1]), b = hex(s[i + 2]);

                if (a < 0 || b < 0)
                    return false;
                c = static_cast<unsigned char>(a * 16 + b);
                i += 2;
            }

            if (c < 32 || c == 127 || used + 1 >= cap)
                return false;
            out[used++] = static_cast<char>(c);
        }

        out[used] = 0;

        return true;
    }

    bool valid(const Credentials& v) {
        const char* s = static_cast<const char*>(memchr(v.ssid, 0, sizeof(v.ssid)));
        const char* p = static_cast<const char*>(memchr(v.password, 0, sizeof(v.password)));

        if (v.version != 1 || !s || s == v.ssid || !p || p - v.password < 8)
            return false;
        for (const char* i = v.ssid; i < s; ++i)
            if (static_cast<unsigned char>(*i) < 32 || *i == 127)
                return false;
        for (const char* i = v.password; i < p; ++i)
            if (static_cast<unsigned char>(*i) < 32 || static_cast<unsigned char>(*i) > 126)
                return false;
        return true;
    }

    bool parse(const char* body, size_t length, const char* token, Credentials& out) {
        Credentials candidate{};
        char supplied[33]{};
        unsigned seen = 0;
        bool ok = body && token && length > 0 && length <= 512;

        for (size_t pos = 0; ok && pos < length;) {
            size_t end = pos, eq = pos;
            while (end < length && body[end] != '&')
                ++end;
            while (eq < end && body[eq] != '=')
                ++eq;
            if (eq == end) {
                ok = false;
                break;
            }

            const size_t key = eq - pos, n = end - eq - 1;
            unsigned bit = 0;
            char* dest = nullptr;
            size_t cap = 0;

            if (key == 4 && !memcmp(body + pos, "ssid", 4)) {
                bit = 1;
                dest = candidate.ssid;
                cap = sizeof(candidate.ssid);
            }
            else if (key == 8 && !memcmp(body + pos, "password", 8)) {
                bit = 2;
                dest = candidate.password;
                cap = sizeof(candidate.password);
            }
            else if (key == 5 && !memcmp(body + pos, "token", 5)) {
                bit = 4;
                dest = supplied;
                cap = sizeof(supplied);
            }

            if (!bit || (seen & bit) || !decode(body + eq + 1, n, dest, cap)) {
                ok = false;
                break;
            }

            seen |= bit;

            if (end < length && end + 1 == length) {
                ok = false;
                break;
            }

            pos = end + 1;
        }

        ok = ok && seen == 7 && !strcmp(supplied, token) && valid(candidate);

        if (ok)
            out = candidate;
        else
            wipe(&out, sizeof(out));
        wipe(&candidate, sizeof(candidate));
        wipe(supplied, sizeof(supplied));

        return ok;
    }
}
