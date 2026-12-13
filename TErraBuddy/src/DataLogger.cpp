// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file DataLogger.cpp
 * @brief Bounded experimental logging and serial export.
 *
 * Preserves stored data until explicit deletion.
 */

#include "include/DataLogger.h"
#include <string.h>

namespace {
    constexpr const char* CSV = "/logs/monitoring.csv";
    constexpr const char* EVENTS = "/logs/events.txt";
    constexpr const char* CSV2 = "/logs/monitoring_v2.csv";
    constexpr const char* CONTEXTS = "/logs/contexts.jsonl";
    constexpr const char* PREFIX = "schema_version,context_generation,profile_slug,profile_hash,";
    constexpr size_t RESERVE = 64UL * 1024;

    // Exact CSV schema; row construction in the sketch must match this order.
    const char* HEADER =
        "boot,uptime_ms,utc_s,temp_c,rh_pct,soil_pct,light_lux,valid_mask,temp_age_ms,rh_age_ms,soil_age_ms,light_age_ms,t_risk,t_adjusted,t_exposure_s,t_persistence,t_trend_h,t_due,s_risk,s_adjusted,s_exposure_s,s_persistence,s_trend_h,s_due,l_risk,l_adjusted,l_exposure_s,l_persistence,l_trend_h,l_due,interactions,dominant_type,dominant_source,dominant_deviation,state,pending_state,transition_pending,coverage,alert_bits,utc_day,partial_lux_h,covered_s,completed_day,completed_valid,completed_lux_h,low_days,high_days";
}

size_t DataLogger::sizeOf(const char* path) {
    File f = LittleFS.open(path, "r");

    return f ? f.size() : 0;
}

bool DataLogger::begin(bool startLogging) {
    enabled = false;
    contextReady = false;
    csvBlocked = eventBlocked = contextBlocked = false;
    // LittleFS is already mounted by the caller. Idle mode creates no files.
    if (!startLogging) {
        ready = true;

        return true;
    }

    ready = LittleFS.exists("/logs") || LittleFS.mkdir("/logs");

    if (!ready)
        return false;

    enabled = true;
    csvBlocked = eventBlocked = false;

    // Never change or append to the legacy CSV schema.
    char header[768];
    snprintf(header, sizeof(header), "%s%s", PREFIX, HEADER);

    if (!sizeOf(CSV2)) {
        if (!append(CSV2, header, CSV_LIMIT, csvBlocked)) {
            ready = false;

            return false;
        }
    }
    else {
        File f = LittleFS.open(CSV2, "r");

        for (size_t i = 0; i < strlen(header); ++i)
            if (f.read() != header[i]) {
                ready = false;

                return false;
            }
        if (f.read() != '\n') {
            ready = false;

            return false;
        }
    }

    File metadata = LittleFS.open(CONTEXTS, "r");
    contextBlocked =
        metadata && metadata.size() && (!metadata.seek(metadata.size() - 1) || metadata.read() != '\n');

    return true;
}

bool DataLogger::append(const char* path, const char* line, size_t limit, bool& blocked) {
    if (!ready || !enabled || blocked || !line)
        return false;

    size_t n = strlen(line);
    size_t total = LittleFS.totalBytes(), usedBytes = LittleFS.usedBytes();

    // Enforce per-file limits and retain free filesystem capacity.
    const size_t other = !strcmp(path, CSV2) ? sizeOf(CSV) : !strcmp(path, EVENTS) ? sizeOf(CONTEXTS) : 0;

    if (sizeOf(path) + other + n + 1 > limit || total <= usedBytes || total - usedBytes < RESERVE + n + 1) {
        blocked = true;
        Serial.printf("LOGGER LIMIT %s\n", path);

        return false;
    }

    File f = LittleFS.open(path, "a");

    if (!f) {
        Serial.printf("LOGGER OPEN FAILED %s\n", path);
        blocked = true;

        return false;
    }

    size_t wrote = f.write(reinterpret_cast<const uint8_t*>(line), n);
    size_t newline = f.write(uint8_t('\n'));

    // Flush and close each append to reduce power-loss exposure.
    f.flush();
    f.close();

    if (wrote != n || newline != 1) {
        blocked = true;
        Serial.printf("LOGGER WRITE FAILED %s\n", path);

        return false;
    }

    return true;
}

bool DataLogger::record(const char* line) {
    return contextReady && !contextBlocked && append(CSV2, line, CSV_LIMIT, csvBlocked);
}

bool DataLogger::event(const char* line) {
    return append(EVENTS, line, EVENT_LIMIT, eventBlocked);
}

bool DataLogger::context(uint32_t boot, uint32_t generation, uint32_t hash, const char* canonical) {
    if (!ready || !enabled || contextBlocked || !canonical)
        return false;
    char header[128];
    int h = snprintf(header, sizeof(header),
                     "{\"boot_id\":\"%08lx\",\"generation\":%lu,\"profile_hash\":\"%08lx\",\"profile\":",
                     (unsigned long)boot, (unsigned long)generation, (unsigned long)hash);
    const size_t n = strlen(canonical), start = sizeOf(CONTEXTS);

    if (h < 0 || size_t(h) >= sizeof(header) || n >= 4096)
        return false;
    const size_t bytes = size_t(h) + n + 2, total = LittleFS.totalBytes(), usedBytes = LittleFS.usedBytes();

    if (start + sizeOf(EVENTS) + bytes > EVENT_LIMIT || total <= usedBytes ||
        total - usedBytes < RESERVE + bytes) {
        contextBlocked = true;

        return false;
    }

    File f = LittleFS.open(CONTEXTS, "a");

    if (!f) {
        contextBlocked = true;

        return false;
    }

    bool ok = f.write(reinterpret_cast<const uint8_t*>(header), h) == size_t(h);
    ok = (f.write(reinterpret_cast<const uint8_t*>(canonical), n) == n) && ok;
    ok = (f.write(reinterpret_cast<const uint8_t*>("}\n"), 2) == 2) && ok;
    f.flush();
    f.close();
    // Verify the exact appended record before activating a context that needs it.
    File check = LittleFS.open(CONTEXTS, "r");
    ok = check && check.size() == start + bytes && check.seek(start) && ok;

    for (size_t i = 0; ok && i < size_t(h); ++i)
        ok = check.read() == uint8_t(header[i]);
    for (size_t i = 0; ok && i < n; ++i)
        ok = check.read() == uint8_t(canonical[i]);
    ok = ok && check.read() == '}' && check.read() == '\n';
    check.close();

    if (!ok) {
        contextBlocked = true;

        return false;
    }

    contextReady = true;

    return true;
}

void DataLogger::info() {
    Serial.printf(
        "LOG_INFO active=%u csv=%lu events=%lu used=%lu total=%lu csv_blocked=%u events_blocked=%u\n",
        unsigned(active()), (unsigned long)sizeOf(CSV), (unsigned long)sizeOf(EVENTS),
        (unsigned long)LittleFS.usedBytes(), (unsigned long)LittleFS.totalBytes(), unsigned(csvBlocked),
        unsigned(eventBlocked));
    Serial.printf("LOG_V2_INFO csv_v2=%lu contexts=%lu context_ready=%u context_blocked=%u\n",
                  (unsigned long)sizeOf(CSV2), (unsigned long)sizeOf(CONTEXTS), unsigned(contextReady),
                  unsigned(contextBlocked));
}

// Export raw bytes between explicit framing markers.
void DataLogger::dump(const char* path, const char* label) {
    File f = LittleFS.open(path, "r");
    Serial.printf("BEGIN_%s\n", label);

    if (f) {
        uint8_t buf[256];
        while (f.available()) {
            size_t n = f.read(buf, sizeof(buf));

            if (!n)
                break;
            Serial.write(buf, n);
            delay(1);
        }

        f.close();
    }

    Serial.printf("\nEND_%s\n", label);
    Serial.flush();
}

// Dispatch complete newline-terminated serial commands.
void DataLogger::execute() {
    if (!strcmp(command, "LOG_INFO"))
        info();
    else if (!strcmp(command, "LOG_V2_INFO"))
        Serial.printf("LOG_V2_INFO csv_v2=%lu contexts=%lu events=%lu\n", (unsigned long)sizeOf(CSV2),
                      (unsigned long)sizeOf(CONTEXTS), (unsigned long)sizeOf(EVENTS));
    else if (!strcmp(command, "LOG_V2_DUMP")) {
        enabled = false;
        dump(CSV2, "CSV_V2");
        dump(CONTEXTS, "CONTEXTS");
        dump(EVENTS, "EVENTS");
        Serial.println("LOG_V2_DUMP_DONE");
    }
    else if (!strcmp(command, "LOG_DUMP")) {
        enabled = false;
        dump(CSV, "CSV");
        dump(EVENTS, "EVENTS");
        Serial.println("LOG_DUMP_DONE");
    }
    else if (!strcmp(command, "LOG_STOP")) {
        enabled = false;
        Serial.println("LOG_STOPPED");
    }
    else if (!strcmp(command, "LOG_CLEAR")) {
        enabled = false; // Explicit destructive command; never issued automatically.
        contextReady = false;
        bool ok = true;
        const char* paths[] = {CSV, CSV2, EVENTS, CONTEXTS};

        for (const char* path : paths) {
            if (LittleFS.exists(path) && !LittleFS.remove(path))
                ok = false;
        }

        if (ok) {
            begin(false);
            Serial.println("LOG_CLEARED");
        }
        else
            Serial.println("LOG_CLEAR_FAILED");
    }
    else if (!strcmp(command, "LOG_START")) {
        if (active() && !blocked()) {
            Serial.println("LOG_STARTED");
            return;
        }

        if (startHandler && begin(true) && startHandler())
            Serial.println("LOG_STARTED");
        else {
            enabled = false;
            contextReady = false;
            Serial.println("LOG_START_FAILED");
        }
    }
    else if (commandHandler && commandHandler(command))
        return;
    else if (command[0])
        Serial.println("UNKNOWN LOG COMMAND");
}

void DataLogger::poll() {
    // Limit per call so continuous serial input cannot starve acquisition.
    for (unsigned i = 0; i < 128 && Serial.available(); ++i) {
        int c = Serial.read();

        if (c == '\r')
            continue;
        if (c == '\n') {
            if (!overflow) {
                command[used] = 0;
                execute();
            }

            used = 0;
            overflow = false;
        }
        else if (used + 1 < sizeof(command) && !overflow)
            command[used++] = char(c);
        else
            overflow = true;
    }
}
