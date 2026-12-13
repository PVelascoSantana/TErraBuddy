// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file MonitoringJson.cpp
 *  @brief Serialises published monitoring data into bounded JSON buffers.
 */

#include "include/MonitoringJson.h"
#include "include/Config.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace {
    /** @brief Escapes values and rejects output exceeding a fixed buffer. */
    class Json {
      public:
        Json(char* buffer, size_t capacity) : buffer(buffer), capacity(capacity) {
            if (capacity)
                buffer[0] = 0;
        }

        void raw(const char* value) {
            const size_t n = strlen(value);

            if (!ok || used + n >= capacity) {
                ok = false;
                return;
            }

            memcpy(buffer + used, value, n + 1);
            used += n;
        }

        void text(const char* value) {
            raw("\"");

            for (const unsigned char* p = reinterpret_cast<const unsigned char*>(value); *p && ok; ++p) {
                if (*p == '"')
                    raw("\\\"");
                else if (*p == '\\')
                    raw("\\\\");
                else if (*p < 32) {
                    char escaped[7];
                    snprintf(escaped, sizeof(escaped), "\\u%04x", *p);
                    raw(escaped);
                }
                else {
                    char c[] = {char(*p), 0};
                    raw(c);
                }
            }

            raw("\"");
        }

        void number(double value) {
            if (!isfinite(value)) {
                raw("null");
                return;
            }

            char formatted[32];
            snprintf(formatted, sizeof(formatted), "%.9g", value);
            raw(formatted);
        }

        void integer(uint64_t value) {
            char formatted[24];
            snprintf(formatted, sizeof(formatted), "%llu", (unsigned long long)value);
            raw(formatted);
        }

        void boolean(bool value) {
            raw(value ? "true" : "false");
        }

        void key(const char* name) {
            text(name);
            raw(":");
        }

        void field(const char* name, const char* value) {
            key(name);
            text(value);
        }

        void field(const char* name, bool value) {
            key(name);
            boolean(value);
        }

        void field(const char* name, uint64_t value) {
            key(name);
            integer(value);
        }

        size_t size() const {
            return ok ? used : 0;
        }

      private:
        char* buffer;
        size_t capacity, used = 0;
        bool ok = true;
    };

    const char* const LEVELS[] = {"OPTIMAL", "MILD", "MODERATE", "SEVERE", "CRITICAL", "UNKNOWN"};
    const char* const DEVIATIONS[] = {"BELOW", "NONE", "ABOVE", "UNKNOWN"};
    const char* const CONFIDENCE[] = {"UNKNOWN", "ESTIMATED", "DOCUMENTED"};
    const char* const STATES[] = {"HAPPY",     "THIRSTY",      "OVERWATERED", "HOT",    "COLD",
                                  "LOW_LIGHT", "EXCESS_LIGHT", "SLEEPING",    "UNKNOWN"};
    const char* const CONDITIONS[] = {
        "COLD", "HOT", "DRY_SOIL", "WET_SOIL", "EXCESS_LIGHT", "DAILY_LOW_LIGHT", "DAILY_EXCESS_LIGHT"};
    const char* const PARAMETERS[] = {"temperature", "air_humidity", "soil_moisture", "light"};
    const char* const INTERACTIONS[] = {"DEHYDRATION", "HEAT_LIGHT_STRESS", "ROOT_STRESS"};

    template <size_t N, typename T> const char* label(const char* const (&names)[N], T value) {
        unsigned index = unsigned(value);

        return index < N ? names[index] : "UNKNOWN";
    }

    const SensorReading& reading(const SensorSnapshot& s, unsigned index) {
        switch (index) {
            case 0:
                return s.temperature;
            case 1:
                return s.airHumidity;
            case 2:
                return s.soilMoisture;
            default:
                return s.light;
        }
    }

    uint32_t maxAge(unsigned index) {
        return (index == 2   ? Config::SOIL_PERIOD
                : index == 3 ? Config::LIGHT_PERIOD
                             : Config::SHT_PERIOD) *
               3 / 2;
    }

    const char* health(const MonitoringSnapshot& s, unsigned index, uint32_t now) {
        const auto& r = reading(s.raw, index);

        if (index == 2 && !s.soilReady)
            return "DISABLED";
        if (s.awaitingSamples & (1u << index))
            return "WAIT";
        if (!(s.seenMask & (1u << index)))
            return "WAIT";
        if (uint32_t(now - r.timestamp) > maxAge(index))
            return "STALE";
        if (!r.valid || !isfinite(r.value) || !reading(s.evaluated, index).valid)
            return "ERROR";
        return "OK";
    }

    void nullable(Json& j, bool known, double value) {
        if (known)
            j.number(value);
        else
            j.raw("null");
    }

    void nullableInteger(Json& j, bool known, uint64_t value) {
        if (known)
            j.integer(value);
        else
            j.raw("null");
    }

    void measurement(Json& j, const MonitoringSnapshot& s, unsigned index, uint32_t responseMs) {
        const auto& r = reading(s.raw, index);
        const char* status = health(s, index, responseMs);
        j.raw("{\"value\":");
        nullable(j, !strcmp(status, "OK"), r.value);
        j.raw(",");
        j.field("unit", index == 0 ? "C" : index == 3 ? "lux" : "%");
        j.raw(",");
        j.field("status", status);
        j.raw(",\"sample_age_ms\":");
        nullableInteger(j, s.seenMask & (1u << index), uint32_t(responseMs - r.timestamp));
        j.raw(",\"sample_timestamp_ms\":");
        nullableInteger(j, s.seenMask & (1u << index), r.timestamp);
        j.raw(",");
        j.field("max_age_ms", uint64_t(maxAge(index)));

        if (index == 1)
            j.raw(",\"risk_reason\":\"NOT_SCORED\"");
        j.raw("}");
    }

    void temporal(Json& j, const TemporalAssessment& a, bool usable, bool daily = false) {
        const bool exposureKnown = usable && (a.instantaneous.deviation == Deviation::ABOVE ||
                                              (a.instantaneous.deviation == Deviation::BELOW &&
                                               (daily || a.instantaneous.type != SensorType::LIGHT)));
        j.raw(",\"exposure_s\":");
        nullableInteger(j, exposureKnown, a.exposureSeconds);
        j.raw(",\"tolerance_s\":");
        nullableInteger(j, usable && a.persistenceKnown, a.toleranceSeconds);
        j.raw(",\"persistence_ratio\":");
        nullable(j, usable && a.persistenceKnown, a.persistenceRatio);
        j.raw(",\"attention_due\":");
        j.boolean(usable && a.attentionDue);
        j.raw(",\"trend_per_hour\":");
        nullable(j, usable, a.trendPerHour);
        j.raw(",");
        j.field("tolerance_confidence", usable ? label(CONFIDENCE, a.toleranceConfidence) : "UNKNOWN");
    }

    void risk(Json& j, const MonitoringSnapshot& s, const AdjustedRisk& r, unsigned index) {
        const auto& a = r.individual;
        const auto& instant = a.instantaneous;
        const bool usable = reading(s.evaluated, index).valid;
        j.raw("{\"score\":");
        nullable(j, usable && instant.valid, instant.score);
        j.raw(",");
        j.field("level", usable && instant.valid ? label(LEVELS, instant.level) : "UNKNOWN");
        j.raw(",\"adjusted_score\":");
        nullable(j, usable && r.valid, r.score);
        j.raw(",");
        j.field("adjusted_level", usable && r.valid ? label(LEVELS, r.level) : "UNKNOWN");
        j.raw(",");
        j.field("deviation", label(DEVIATIONS, instant.deviation));
        j.raw(",");
        j.field("confidence", label(CONFIDENCE, instant.confidence));
        j.raw(",\"reason\":");

        if (!usable)
            j.text("MEASUREMENT_UNAVAILABLE");
        else if (index == 3 && instant.deviation == Deviation::BELOW)
            j.text("DAILY_ASSESSMENT_REQUIRED");
        else if (!instant.valid)
            j.text("THRESHOLD_UNKNOWN");
        else
            j.raw("null");
        j.raw(",\"interaction_bonus\":");
        nullable(j, usable && r.valid, r.bonus);
        temporal(j, a, usable);
        j.raw("}");
    }

    void displayObject(Json& j, const MonitoringSnapshot& s) {
        j.raw("{");
        j.field("available", s.device.oledReady);
        j.raw(",\"mode\":\"DIAGNOSTIC\",\"revision\":0,\"selection_supported\":false,\"persisted\":false}");
    }

    void capabilities(Json& j) {
        j.raw(
            "{\"monitoring\":true,\"catalogue\":true,\"custom_profiles\":true,\"owner_auth\":false,\"display_selection\":false,\"physical_emotions\":false,\"preferences_write\":true,\"profile_switch\":true,\"watering\":false,\"telegram\":false,\"calibration\":false,\"factory_reset\":false}");
    }

    void resources(Json& j, const MonitoringDevice& d) {
        j.raw("{");
        j.field("free_heap_bytes", uint64_t(d.freeHeap));
        j.raw(",");
        j.field("minimum_heap_bytes", uint64_t(d.minimumHeap));
        j.raw(",");
        j.field("largest_free_block_bytes", uint64_t(d.largestBlock));
        j.raw(",");
        j.field("flash_bytes", uint64_t(d.flashBytes));
        j.raw(",");
        j.field("application_bytes", uint64_t(d.appBytes));
        j.raw(",");
        j.field("application_capacity_bytes", uint64_t(d.appCapacity));
        j.raw(",");
        j.field("littlefs_bytes", uint64_t(d.filesystemBytes));
        j.raw(",");
        j.field("littlefs_used_bytes", uint64_t(d.filesystemUsed));
        j.raw("}");
    }

    void statusObject(Json& j, const MonitoringDevice& d) {
        j.raw("{");
        j.field("filesystem_ready", d.filesystemReady);
        j.raw(",");
        j.field("storage_ready", d.storageReady);
        j.raw(",");
        j.field("logger_ready", d.loggerReady);
        j.raw(",");
        j.field("logger_enabled", d.loggerEnabled);
        j.raw(",");
        j.field("logger_blocked", d.loggerBlocked);
        j.raw(",\"last_log_write_ok\":");

        if (d.logWriteKnown)
            j.boolean(d.logWriteOK);
        else
            j.raw("null");
        j.raw("}");
    }
}

size_t MonitoringJson::display(const MonitoringSnapshot& s, char* out, size_t capacity) {
    Json j(out, capacity);
    displayObject(j, s);

    return j.size();
}

size_t MonitoringJson::monitoring(const MonitoringSnapshot& s, uint32_t responseMs, char* out,
                                  size_t capacity) {
    Json j(out, capacity);
    char boot[9], hash[9];
    snprintf(boot, sizeof(boot), "%08lx", (unsigned long)s.bootId);
    snprintf(hash, sizeof(hash), "%08lx", (unsigned long)s.profileHash);
    j.raw("{\"api_version\":1,\"source\":\"DEVICE\",");
    j.field("boot_id", boot);
    j.raw(",");
    j.field("sequence", uint64_t(s.sequence));
    j.raw(",");
    j.field("uptime_ms", uint64_t(s.nowMs));
    j.raw(",");
    j.field("snapshot_age_ms", uint64_t(uint32_t(responseMs - s.nowMs)));
    j.raw(",\"clock\":{\"available\":");
    j.boolean(s.utcMs != 0);
    j.raw(",\"utc_s\":");
    nullableInteger(j, s.utcMs != 0, s.utcMs / 1000);
    j.raw("}");
    j.raw(",\"profile\":{");
    j.field("slug", s.slug);
    j.raw(",");
    j.field("name", s.name);
    j.raw(",");
    j.field("scientific_name", s.scientificName);
    j.raw(",");
    j.field("hash", hash);
    j.raw(",");
    j.field("generation", uint64_t(s.generation));
    j.raw(",");
    j.field("config_revision", uint64_t(s.configRevision));
    j.raw(",");
    j.field("user_defined", s.userDefined);
    j.raw(",");
    j.field("provisional", s.provisional);
    j.raw("}");
    // Explicit, non-persistent presentation defaults, not user preferences.
    j.raw(",\"preferences\":{");
    j.field("plant_name", s.plantName[0] ? s.plantName : s.name);
    j.raw(",\"persisted\":false}");
    j.raw(",\"checkpoint_persistence_enabled\":");
    j.boolean(s.checkpointAllowed);
    j.raw(",\"measurements\":{");

    for (unsigned i = 0; i < 4; ++i) {
        if (i)
            j.raw(",");
        j.key(PARAMETERS[i]);
        measurement(j, s, i, responseMs);
    }

    j.raw("},\"assessments\":{\"temperature\":");
    risk(j, s, s.combined.temperature, 0);
    j.raw(",\"soil_moisture\":");
    risk(j, s, s.combined.soil, 2);
    j.raw(",\"light\":");
    risk(j, s, s.combined.light, 3);
    j.raw("}");
    j.raw(",\"interactions\":[");

    for (unsigned i = 0; i < 3; ++i) {
        if (i)
            j.raw(",");
        const auto& item = s.combined.interactions[i];
        j.raw("{");
        j.field("type", label(INTERACTIONS, item.type));
        j.raw(",");
        j.field("active", item.active);
        j.raw(",");
        j.field("bonus", uint64_t(item.bonus));
        j.raw(",");
        j.field("confidence", label(CONFIDENCE, item.confidence));
        j.raw("}");
    }

    j.raw("],\"priorities\":[");

    for (unsigned i = 0; i < s.priority.count && i < 4; ++i) {
        if (i)
            j.raw(",");
        const auto& p = s.priority.ranked[i];
        j.raw("{");
        j.field("parameter", label(PARAMETERS, p.type));
        j.raw(",");
        j.field("source", p.source == PrioritySource::DAILY_LIGHT ? "DAILY_LIGHT" : "INSTANTANEOUS");
        j.raw(",");
        j.field("deviation", label(DEVIATIONS, p.deviation));
        j.raw(",\"score\":");
        nullable(j, p.risk.valid, p.risk.score);
        j.raw(",\"remaining_s\":");
        nullableInteger(j, p.timingKnown, p.remainingSeconds);
        j.raw(",");
        j.field("worsening", p.worsening);
        j.raw("}");
    }

    j.raw("],\"daily_light\":{\"clock_available\":");
    j.boolean(s.utcMs != 0);
    j.raw(",\"current\":");

    if (!s.utcMs || !s.currentDay)
        j.raw("null");
    else {
        j.raw("{");
        j.field("utc_day", uint64_t(s.currentDay));
        j.raw(",\"lux_hours\":");
        j.number(s.partialLuxHours);
        j.raw(",");
        j.field("covered_s", uint64_t(s.coveredSeconds));
        j.raw(",\"partial\":true}");
    }

    j.raw(",\"previous\":{\"available\":");
    j.boolean(s.dailyAvailable);
    j.raw(",\"reason\":");

    if (s.dailyAvailable)
        j.raw("null");
    else
        j.text(s.utcMs ? "NO_VALID_PREVIOUS_DAY" : "CLOCK_UNAVAILABLE");
    j.raw(",\"utc_day\":");
    nullableInteger(j, s.dailyAvailable, s.utcMs / 86400000ULL - 1);
    j.raw(",\"lux_hours\":");
    nullable(j, s.dailyAvailable, s.daily.luxHours);
    j.raw(",");
    j.field("deviation", s.dailyAvailable ? label(DEVIATIONS, s.daily.deviation) : "UNKNOWN");
    j.raw(",\"below_days\":");
    nullableInteger(j, s.dailyAvailable, s.daily.belowDays);
    j.raw(",\"above_days\":");
    nullableInteger(j, s.dailyAvailable, s.daily.aboveDays);
    temporal(j, s.dailyAssessment, s.dailyAvailable, true);
    j.raw("}}");
    j.raw(",\"plant\":{");
    j.field("state", label(STATES, s.state.state));
    j.raw(",\"pending_state\":");

    if (s.state.transitionPending)
        j.text(label(STATES, s.state.pendingState));
    else
        j.raw("null");
    j.raw(",");
    j.field("transition_pending", s.state.transitionPending);
    j.raw(",");
    j.field("since_uptime_ms", uint64_t(s.state.sinceMs));
    j.raw(",");
    j.field("coverage_adequate", s.state.coverageAdequate);
    j.raw(",\"coverage_reasons\":[");
    bool comma = false;
    auto reason = [&](const char* value) {
        if (comma)
            j.raw(",");
        j.text(value);
        comma = true;
    };

    if (!s.state.coverageAdequate) {
        bool waiting = false, stale = false, invalid = false, unknown = false;

        for (unsigned i = 0; i < 4; ++i) {
            if (i == 1)
                continue; // Air humidity is not part of GPSAM coverage.
            const char* status = health(s, i, s.nowMs);
            waiting |= !strcmp(status, "WAIT");
            stale |= !strcmp(status, "STALE");
            invalid |= !strcmp(status, "ERROR") || !strcmp(status, "DISABLED");
        }

        unknown = (s.evaluated.temperature.valid && !s.combined.temperature.individual.instantaneous.valid) ||
                  (s.evaluated.soilMoisture.valid && !s.combined.soil.individual.instantaneous.valid) ||
                  (s.evaluated.light.valid && !s.combined.light.individual.instantaneous.valid &&
                   s.combined.light.individual.instantaneous.deviation != Deviation::BELOW);
        if (invalid)
            reason("MEASUREMENT_UNAVAILABLE");
        if (stale)
            reason("MEASUREMENT_STALE");
        if (waiting)
            reason("INITIAL_ACQUISITION");
        if (unknown)
            reason("THRESHOLD_UNKNOWN");
        if (!s.utcMs)
            reason("CLOCK_UNAVAILABLE");
        else if (!s.dailyAvailable)
            reason("DAILY_HISTORY_UNAVAILABLE");
    }

    j.raw("],\"night_detection_supported\":false},\"alerts\":[");
    comma = false;

    for (unsigned i = 0; i < 7; ++i) {
        const auto& a = s.alerts[i];

        if (!a.active)
            continue;
        if (comma)
            j.raw(",");
        comma = true;
        j.raw("{");
        j.field("condition", CONDITIONS[i]);
        j.raw(",");
        j.field("source", i >= 5 ? "DAILY_LIGHT" : "INSTANTANEOUS");
        j.raw(",\"active\":true,");
        j.field("recovering", a.recovering);
        j.raw(",");
        j.field("data_known", a.dataKnown);
        j.raw(",\"score\":");
        nullable(j, a.scoreKnown, a.score);
        j.raw(",");
        j.field("since_uptime_ms", uint64_t(a.sinceMs));
        j.raw("}");
    }

    j.raw("],\"display\":");
    displayObject(j, s);
    j.raw(",\"device_status\":");
    statusObject(j, s.device);
    j.raw("}");

    return j.size();
}

size_t MonitoringJson::device(const MonitoringSnapshot& s, const char* coreVersion, const char* sdkVersion,
                              const char* board, unsigned httpStackFree, char* out, size_t capacity) {
    Json j(out, capacity);
    j.raw(
        "{\"api_version\":1,\"mode\":\"DEVICE\",\"name\":\"TErraBuddy\",\"firmware\":\"frontend-context-v1\",");
    char boot[9];
    snprintf(boot, sizeof(boot), "%08lx", (unsigned long)s.bootId);
    j.field("boot_id", boot);
    j.raw(",");
    j.field("uptime_ms", uint64_t(s.nowMs));
    j.raw(",");
    j.field("arduino_esp32", coreVersion);
    j.raw(",");
    j.field("esp_idf", sdkVersion);
    j.raw(",");
    j.field("board", board);
    j.raw(",\"capabilities\":");
    capabilities(j);
    j.raw(",\"connection\":{\"connected\":");
    j.boolean(s.device.wifiConnected);
    j.raw(",\"ip\":");

    if (s.device.wifiConnected)
        j.text(s.device.ip);
    else
        j.raw("null");
    j.raw(",\"rssi_dbm\":");
    nullable(j, s.device.wifiConnected, s.device.rssi);
    j.raw("}");
    j.raw(",\"resources\":");
    resources(j, s.device);
    j.raw(",\"http\":{\"stack_bytes\":6144,\"max_sockets\":4,\"stack_free_min_bytes\":");
    j.integer(httpStackFree);
    j.raw("}");
    j.raw(",\"status\":");
    statusObject(j, s.device);
    j.raw(",\"display\":");
    displayObject(j, s);
    j.raw("}");

    return j.size();
}
