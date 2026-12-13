// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file ProfileCodec.cpp
 *  @brief Validates profile thresholds, confidence and temporal limits.
 */

#include "include/ProfileCodec.h"
#include <math.h>
#include <string.h>

namespace {
    const char* keys[] = {"critical_min", "optimal_min", "optimal_max", "critical_max"};

    bool confidence(JsonVariantConst v, DataConfidence& out) {
        const char* c = v.as<const char*>();

        if (!c)
            return false;
        if (!strcmp(c, "A"))
            out = DataConfidence::DOCUMENTED;
        else if (!strcmp(c, "M") || !strcmp(c, "B"))
            out = DataConfidence::ESTIMATED;
        else if (!strcmp(c, "ND"))
            out = DataConfidence::UNKNOWN;
        else
            return false;
        return true;
    }

    bool threshold(JsonVariantConst v, Threshold& out, float min, float max) {
        if (!v.is<JsonObjectConst>() || !v.as<JsonObjectConst>().containsKey("value") ||
            !confidence(v["confidence"], out.confidence))
            return false;
        if (out.confidence == DataConfidence::UNKNOWN) {
            out.value = NAN;

            return v["value"].isNull();
        }

        if (!v["value"].is<float>())
            return false;
        out.value = v["value"].as<float>();

        return isfinite(out.value) && out.value >= min && out.value <= max;
    }

    bool limits(JsonVariantConst v, ParameterLimits& out, float min, float max, bool strict) {
        Threshold* fields[] = {&out.criticalMin, &out.optimalMin, &out.optimalMax, &out.criticalMax};
        float previous = -INFINITY;

        for (unsigned i = 0; i < 4; ++i) {
            if (!threshold(v[keys[i]], *fields[i], min, max))
                return false;
            if (fields[i]->confidence != DataConfidence::UNKNOWN) {
                if (fields[i]->value < previous)
                    return false;
                previous = fields[i]->value;
            }
        }

        if (strict && ((isfinite(out.criticalMin.value) && isfinite(out.optimalMin.value) &&
                        out.criticalMin.value >= out.optimalMin.value) ||
                       (isfinite(out.criticalMax.value) && isfinite(out.optimalMax.value) &&
                        out.criticalMax.value <= out.optimalMax.value)))
            return false;
        return true;
    }

    bool duration(JsonVariantConst v, ProfileDuration& out, uint32_t multiplier = 1) {
        if (!v.is<JsonObjectConst>() || !v.as<JsonObjectConst>().containsKey("value") ||
            !confidence(v["confidence"], out.confidence))
            return false;
        out.known = out.confidence != DataConfidence::UNKNOWN;
        out.seconds = 0;

        if (!out.known)
            return v["value"].isNull();
        if (!v["value"].is<uint32_t>())
            return false;
        uint32_t n = v["value"].as<uint32_t>();

        if (!n || n > UINT32_MAX / multiplier)
            return false;
        out.seconds = n * multiplier;

        return true;
    }

    bool times(JsonVariantConst v, PersistenceLimits& out) {
        ProfileDuration* fields[] = {&out.criticalMin, &out.optimalMin, &out.optimalMax, &out.criticalMax};

        for (unsigned i = 0; i < 4; ++i)
            if (!duration(v[keys[i]], *fields[i]))
                return false;
        return true;
    }
}

bool ProfileCodec::text(JsonVariantConst value, char* out, size_t capacity, bool emptyAllowed) {
    if (!value.is<const char*>())
        return false;
    const JsonString string = value.as<JsonString>();
    const char* s = string.c_str();
    const size_t n = string.size();

    if (n >= capacity || strlen(s) != n || (!emptyAllowed && !n))
        return false;
    bool nonspace = false;

    for (size_t i = 0; i < n; ++i) {
        if (uint8_t(s[i]) < 32 || uint8_t(s[i]) == 127)
            return false;
        nonspace |= s[i] != ' ';
    }

    if (n && !nonspace)
        return false;
    memcpy(out, s, n + 1);

    return true;
}

bool ProfileCodec::decode(JsonVariantConst doc, const char* slug, BotanicalProfile& out, bool custom) {
    if (!slug || !*slug || strlen(slug) >= 48)
        return false;
    for (const char* p = slug; *p; ++p)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '_'))
            return false;
    if (!doc["schema_version"].is<int>() || doc["schema_version"].as<int>() != 1)
        return false;
    BotanicalProfile tmp{};

    if (!doc["id"].is<uint16_t>() || !doc["id"].as<uint16_t>() ||
        !text(doc["slug"], tmp.slug, sizeof(tmp.slug)) || strcmp(tmp.slug, slug) ||
        !text(doc["name"], tmp.plant.name, sizeof(tmp.plant.name)) ||
        !text(doc["scientific_name"], tmp.scientificName, sizeof(tmp.scientificName), custom) ||
        !doc["provisional"].is<bool>())
        return false;
    tmp.plant.id = doc["id"].as<uint16_t>();
    tmp.provisional = doc["provisional"].as<bool>();

    if (!limits(doc["temperature"], tmp.plant.temperature, -INFINITY, INFINITY, custom) ||
        !limits(doc["soil_moisture"], tmp.plant.soilMoisture, 0, 100, custom) ||
        !limits(doc["light"], tmp.plant.light, 0, INFINITY, custom) ||
        !limits(doc["daily_light"], tmp.dailyLight, 0, INFINITY, custom))
        return false;
    tmp.plant.dailyLightMin = tmp.dailyLight.optimalMin;
    tmp.plant.dailyLightMax = tmp.dailyLight.optimalMax;
    auto persistence = doc["persistence"];

    if (!times(persistence["temperature"], tmp.temperatureTime) ||
        !times(persistence["soil_moisture"], tmp.soilTime) || !times(persistence["light"], tmp.lightTime) ||
        !duration(persistence["daily_light"]["below_optimal_days"], tmp.dailyLightBelow, 86400) ||
        !duration(persistence["daily_light"]["above_optimal_days"], tmp.dailyLightAbove, 86400))
        return false;
    out = tmp;

    return true;
}
