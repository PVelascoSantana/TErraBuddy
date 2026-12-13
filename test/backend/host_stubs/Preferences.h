/** @file Preferences.h @brief Model namespaced NVS records for catalogue and checkpoint tests. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <cstring>
#include <map>
#include <string>
#include <vector>

class Preferences {
  public:
    bool begin(const char* name, bool) {
        ns = name;

        return true;
    }

    bool isKey(const char* key) {
        return records().count(ns + "/" + key) > 0;
    }

    bool remove(const char* key) {
        return records().erase(ns + "/" + key) == 1;
    }

    bool clear() {
        for (auto item = records().begin(); item != records().end();) {
            if (item->first.compare(0, ns.size() + 1, ns + "/") == 0)
                item = records().erase(item);
            else
                ++item;
        }

        return true;
    }

    uint8_t getUChar(const char* key, uint8_t fallback = 0) {
        uint8_t value = 0;

        return getBytesLength(key) == 1 && getBytes(key, &value, 1) == 1 ? value : fallback;
    }

    size_t putUChar(const char* key, uint8_t value) {
        return putBytes(key, &value, 1);
    }

    size_t getBytesLength(const char* key) {
        return isKey(key) ? records()[ns + "/" + key].size() : 0;
    }

    size_t getBytes(const char* key, void* dest, size_t max) {
        if (!isKey(key) || getBytesLength(key) > max)
            return 0;
        auto& value = records()[ns + "/" + key];
        std::memcpy(dest, value.data(), value.size());

        return value.size();
    }

    size_t putBytes(const char* key, const void* source, size_t size) {
        auto* p = static_cast<const uint8_t*>(source);
        records()[ns + "/" + key] = std::vector<uint8_t>(p, p + size);

        return size;
    }

    size_t getString(const char* key, char* dest, size_t max) {
        auto n = getBytesLength(key);

        if (!n || n >= max)
            return 0;
        getBytes(key, dest, n);
        dest[n] = 0;

        return n;
    }

    size_t putString(const char* key, const char* text) {
        return putBytes(key, text, std::strlen(text));
    }

    static std::map<std::string, std::vector<uint8_t>>& records() {
        static std::map<std::string, std::vector<uint8_t>> data;

        return data;
    }

  private:
    std::string ns;
};
