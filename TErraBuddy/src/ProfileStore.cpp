// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file ProfileStore.cpp
 *  @brief LittleFS loader using the shared botanical schema decoder.
 */

#include "include/ProfileStore.h"
#include "include/ProfileCodec.h"
#include <LittleFS.h>
#include <string.h>

bool ProfileStore::begin() {
    return LittleFS.begin(false);
}

bool ProfileStore::load(const char* slug, BotanicalProfile& out) {
    if (!slug || !*slug || strlen(slug) >= 48)
        return false;
    
    for (const char* p = slug; *p; ++p)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '_'))
            return false;
    
    char path[64];
    snprintf(path, sizeof(path), "/plants/%s.json", slug);
    File file = LittleFS.open(path, "r");

    if (!file || file.size() > 16384)
        return false;
    
    BoundedJsonAllocator allocator;
    JsonDocument document(&allocator);
    auto error = deserializeJson(document, file, DeserializationOption::NestingLimit(6));
    file.close();

    return !error && !document.overflowed() &&
           ProfileCodec::decode(document.as<JsonVariantConst>(), slug, out);
}
