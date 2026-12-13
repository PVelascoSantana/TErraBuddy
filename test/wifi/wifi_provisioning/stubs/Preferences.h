/** @file Preferences.h @brief Simulate NVS failures and writes to protect saved credentials. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <map>
#include <vector>
#include <string>
#include <cstring>
extern std::map<std::string, std::vector<unsigned char>> fakeNvs;
extern bool nvsOK, writeOK;
extern unsigned writes;

class Preferences {
    std::string ns;

    std::string key(const char* k) {
        return ns + "/" + k;
    }

  public:
    bool begin(const char* n, bool) {
        ns = n;

        return nvsOK;
    }

    size_t getBytesLength(const char* k) {
        auto it = fakeNvs.find(key(k));

        return it == fakeNvs.end() ? 0 : it->second.size();
    }

    size_t getBytes(const char* k, void* out, size_t n) {
        auto it = fakeNvs.find(key(k));

        if (it == fakeNvs.end() || n < it->second.size())
            return 0;
        memcpy(out, it->second.data(), it->second.size());

        return it->second.size();
    }

    size_t putBytes(const char* k, const void* p, size_t n) {
        if (!writeOK)
            return 0;
        auto b = (const unsigned char*)p;
        fakeNvs[key(k)] = {b, b + n};
        ++writes;

        return n;
    }

    bool isKey(const char* k) {
        return fakeNvs.count(key(k));
    }

    bool remove(const char* k) {
        return fakeNvs.erase(key(k)) != 0;
    }
};
