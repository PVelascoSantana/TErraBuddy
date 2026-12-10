/** @brief Built-in catalogue and schema-preserving RAM candidate construction. */
#pragma once
#include "ProfileCodec.h"
#include "SessionContext.h"
namespace Catalogue {
    constexpr unsigned COUNT=10;
    extern const char* const SLUGS[COUNT];
    bool builtin(const char* slug);
    uint32_t hash(const char* text);
    bool read(const char* slug,JsonDocument& document,uint32_t& fingerprint);
    bool candidate(const char* slug,ContextCommand& command);
    bool custom(JsonVariantConst request,ContextCommand& command);
    bool only(JsonVariantConst object,const char* const* names,size_t count);
}
