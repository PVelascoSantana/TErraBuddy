/** @brief Shared schema decoder for built-in files and RAM-only custom profiles. */
#pragma once
#include "ProfileStore.h"
#include "BoundedJson.h"

namespace ProfileCodec {
    bool decode(JsonVariantConst document, const char* slug, BotanicalProfile& out, bool custom = false);
    bool text(JsonVariantConst value, char* out, size_t capacity, bool emptyAllowed = false);
}
