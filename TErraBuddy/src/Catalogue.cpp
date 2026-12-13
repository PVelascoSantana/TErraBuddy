// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file Catalogue.cpp
 *  @brief Loads built-in profiles and validates RAM-only custom candidates.
 */

#include "include/Catalogue.h"
#include "include/FilesystemAccess.h"
#include <LittleFS.h>
#include <string.h>

// Change if you updated the catalogue
const char* const Catalogue::SLUGS[COUNT] = {"aloe",        "boston_fern",  "jade",   "monstera",
                                             "peace_lily",  "philodendron", "pothos", "rubber_plant",
                                             "snake_plant", "spider_plant"};

bool Catalogue::builtin(const char* slug) {
    for (const char* value : SLUGS)
        if (slug && !strcmp(slug, value))
            return true;
    return false;
}

uint32_t Catalogue::hash(const char* text) {
    uint32_t h = 2166136261u;

    for (; *text; ++text)
        h = (h ^ uint8_t(*text)) * 16777619u;
    return h ? h : 1;
}

bool Catalogue::only(JsonVariantConst object, const char* const* names, size_t count) {
    if (!object.is<JsonObjectConst>())
        return false;
    for (JsonPairConst item : object.as<JsonObjectConst>()) {
        bool known = false;

        for (size_t i = 0; i < count; ++i)
            known |= !strcmp(item.key().c_str(), names[i]);
        if (!known)
            return false;
    }

    return true;
}

bool Catalogue::read(const char* slug, JsonDocument& doc, uint32_t& fingerprint, ReadFailure* failure) {
    if (failure)
        *failure = ReadFailure::None;
    if (!builtin(slug)) {
        if (failure)
            *failure = ReadFailure::Missing;
        return false;
    }

    char path[64];
    snprintf(path, sizeof(path), "/plants/%s.json", slug);
    FilesystemAccess::Guard guard(pdMS_TO_TICKS(100));

    if (!guard) {
        if (failure)
            *failure = ReadFailure::Busy;
        return false;
    }

    File file = LittleFS.open(path, "r");

    if (!file || file.size() > 16384) {
        if (failure)
            *failure = ReadFailure::Missing;
        return false;
    }

    uint32_t h = 2166136261u;
    while (file.available()) {
        int b = file.read();

        if (b < 0) {
            if (failure)
                *failure = ReadFailure::Invalid;
            return false;
        }

        h = (h ^ uint8_t(b)) * 16777619u;
    }

    if (!file.seek(0)) {
        if (failure)
            *failure = ReadFailure::Invalid;
        return false;
    }

    auto error = deserializeJson(doc, file, DeserializationOption::NestingLimit(6));
    file.close();
    fingerprint = h ? h : 1;

    if (error || doc.overflowed()) {
        if (failure)
            *failure = ReadFailure::Invalid;
        return false;
    }

    return true;
}

namespace {
    const char* const PARAMS[] = {"temperature", "soil_moisture", "light", "daily_light"};
    const char* const LIMITS[] = {"critical_min", "optimal_min", "optimal_max", "critical_max"};
    const char* const DAYS[] = {"below_optimal_days", "above_optimal_days"};

    bool canonical(JsonDocument& doc, ContextCommand& command, bool custom) {
        doc.remove("sources");
        doc["user_defined"] = custom;

        if (!ProfileCodec::decode(doc.as<JsonVariantConst>(), custom ? "custom" : command.candidate.slug,
                                  command.candidate, custom))
            return false;
        if (doc.overflowed() || measureJson(doc) >= sizeof(command.canonical))
            return false;
        serializeJson(doc, command.canonical, sizeof(command.canonical));

        return true;
    }

    bool overrides(JsonVariantConst input, JsonObject target, bool manual, const char* const* keys,
                   size_t count) {
        if (!input.isNull() && !Catalogue::only(input, keys, count))
            return false;
        for (size_t i = 0; i < count; ++i) {
            bool present = input.is<JsonObjectConst>() && input.as<JsonObjectConst>().containsKey(keys[i]);

            if (manual && !present)
                return false;
            if (!present)
                continue;
            auto value = input[keys[i]];

            if (!value.isNull() && !value.is<double>())
                return false;
            auto old = target[keys[i]]["value"];

            if (manual || old.isNull() != value.isNull() ||
                (!value.isNull() && old.as<double>() != value.as<double>())) {
                target[keys[i]]["value"].set(value);
                target[keys[i]]["confidence"] = value.isNull() ? "ND" : "B";
            }
        }

        return true;
    }
}

bool Catalogue::candidate(const char* slug, ContextCommand& command, ReadFailure* failure) {
    BoundedJsonAllocator allocator;
    JsonDocument doc(&allocator);

    if (!read(slug, doc, command.hash, failure))
        return false;
    if (!ProfileCodec::decode(doc.as<JsonVariantConst>(), slug, command.candidate)) {
        if (failure)
            *failure = ReadFailure::Invalid;
        return false;
    }

    command.kind = ContextCommand::Select;

    if (!canonical(doc, command, false)) {
        if (failure)
            *failure = ReadFailure::Invalid;
        return false;
    }

    return true;
}

bool Catalogue::custom(JsonVariantConst request, ContextCommand& command) {
    const bool manual = request["base_slug"].isNull();

    if (!request.as<JsonObjectConst>().containsKey("base_slug"))
        return false;
    BoundedJsonAllocator allocator;
    JsonDocument doc(&allocator);
    uint32_t baseHash = 0;
    char baseSlug[48];

    if (!manual && (!ProfileCodec::text(request["base_slug"], baseSlug, sizeof(baseSlug)) ||
                    !read(baseSlug, doc, baseHash)))
        return false;
    auto patch = request["overrides"];
    const char* const keys[] = {"name",  "scientific_name", "temperature", "soil_moisture",
                                "light", "daily_light",     "persistence"};
    if (!only(patch, keys, 7))
        return false;
    if (manual && !patch.as<JsonObjectConst>().containsKey("name"))
        return false;
    for (const char* name : {"name", "scientific_name"}) {
        if (patch.as<JsonObjectConst>().containsKey(name))
            doc[name].set(patch[name]);
    }

    if (manual && !patch.as<JsonObjectConst>().containsKey("scientific_name"))
        doc["scientific_name"] = "";
    for (unsigned i = 0; i < 4; ++i) {
        JsonObject target = doc[PARAMS[i]].is<JsonObject>() ? doc[PARAMS[i]].as<JsonObject>()
                                                            : doc[PARAMS[i]].to<JsonObject>();
        if (!overrides(patch[PARAMS[i]], target, manual, LIMITS, 4))
            return false;
    }

    auto persistence = patch["persistence"];

    if (!persistence.isNull() && !only(persistence, PARAMS, 4))
        return false;
    for (unsigned i = 0; i < 4; ++i) {
        auto field = doc["persistence"][PARAMS[i]];
        JsonObject target = field.is<JsonObject>() ? field.as<JsonObject>() : field.to<JsonObject>();

        if (!overrides(persistence[PARAMS[i]], target, manual, i == 3 ? DAYS : LIMITS, i == 3 ? 2 : 4))
            return false;
    }

    doc["schema_version"] = 1;
    doc["id"] = 65535;
    doc["slug"] = "custom";
    doc["provisional"] = true;
    doc["identification_confirmed"] = false;
    doc["base_slug"].set(request["base_slug"]);
    doc["base_profile_hash"] = baseHash;
    command.kind = ContextCommand::Custom;

    if (!canonical(doc, command, true))
        return false;
    command.hash = hash(command.canonical);

    return true;
}
