// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file DeviceSettings.h
 *  @brief Device timezone and maintenance operations.
 */

#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <atomic>
#include <string.h>

/** @brief Queues device actions for owner-loop application and NVS writes. */
class DeviceSettings {
public:
    /** @brief Supported timezone and device maintenance actions. */
    enum class Action : uint8_t {
        Madrid = 0,
        Canarias = 1,
        ChangeWifi = 2,
        FactoryReset = 3,
        UtcMinus1200,
        UtcMinus1100,
        UtcMinus1000,
        UtcMinus0930,
        UtcMinus0900,
        UtcMinus0800,
        UtcMinus0700,
        UtcMinus0600,
        UtcMinus0500,
        UtcMinus0400,
        UtcMinus0330,
        UtcMinus0300,
        UtcMinus0200,
        UtcMinus0100,
        UtcPlus0200,
        UtcPlus0300,
        UtcPlus0330,
        UtcPlus0400,
        UtcPlus0430,
        UtcPlus0500,
        UtcPlus0530,
        UtcPlus0545,
        UtcPlus0600,
        UtcPlus0630,
        UtcPlus0700,
        UtcPlus0800,
        UtcPlus0845,
        UtcPlus0900,
        UtcPlus0930,
        UtcPlus1000,
        UtcPlus1030,
        UtcPlus1100,
        UtcPlus1200,
        UtcPlus1245,
        UtcPlus1300,
        UtcPlus1400
    };

    /** @brief Lifecycle of the one pending device operation. */
    enum class Status : uint32_t {
        Idle,
        Reserved,
        Queued,
        Running,
        Succeeded,
        Failed
    };

    void begin() {
        ready = prefs.begin("tb_settings", false);
        const auto stored = static_cast<Action>(ready ? prefs.getUChar("zone", 0) : 0);
        zone.store(findZone(stored) ? static_cast<uint8_t>(stored) : 0);
    }

    const char* timezone() const {
        return currentZone().id;
    }

    const char* timezoneRule() const {
        return currentZone().rule;
    }

    // Accept only the explicit timezone identifiers exposed in the web UI.
    static bool parseTimezone(const char* id, Action& value) {
        if (!id)
            return false;

        size_t count;
        const Zone* table = zones(count);

        for (size_t i = 0; i < count; ++i) {
            if (strcmp(id, table[i].id) == 0) {
                value = table[i].action;
                return true;
            }
        }
        return false;
    }

    bool reserve(Action value) {
        Status s = status.load();

        do {
            if (s == Status::Reserved || s == Status::Queued || s == Status::Running)
                return false;
        } while (!status.compare_exchange_weak(s, Status::Reserved));

        action = value;
        return true;
    }

    void publish(bool sent) {
        status.store(sent ? Status::Queued : Status::Idle);
    }

    bool take(Action& value) {
        Status expected = Status::Queued;

        if (!status.compare_exchange_strong(expected, Status::Running))
            return false;

        value = action;
        return true;
    }

    void finish(bool ok) {
        status.store(ok ? Status::Succeeded : Status::Failed);
    }

    const char* result() const {
        switch (status.load()) {
            case Status::Reserved:
            case Status::Queued:
                return "QUEUED";

            case Status::Running:
                return "RUNNING";

            case Status::Succeeded:
                return "SUCCEEDED";

            case Status::Failed:
                return "FAILED";

            default:
                return "IDLE";
        }
    }

    /** @brief Persists a supported timezone without changing monitoring history. */
    bool setTimezone(Action value) {
        if (!ready || !findZone(value))
            return false;

        const uint8_t next = static_cast<uint8_t>(value);

        if (next == zone.load())
            return true;

        if (prefs.putUChar("zone", next) != sizeof(next) || prefs.getUChar("zone", 255) != next)
            return false;

        zone.store(next);
        return true;
    }

    bool resetTimezone() {
        if (!ready || (prefs.isKey("zone") && !prefs.remove("zone")) || prefs.isKey("zone"))
            return false;

        zone.store(0);
        return true;
    }

private:
    struct Zone {
        Action action;
        const char* id;
        const char* rule;
    };

    static const Zone* zones(size_t& count) {
        // POSIX TZ signs are opposite to conventional UTC offsets.
        static const Zone table[] = {
            {Action::Madrid, "Europe/Madrid", "CET-1CEST,M3.5.0/2,M10.5.0/3"},
            {Action::Canarias, "Atlantic/Canary", "WET0WEST,M3.5.0/1,M10.5.0/2"},
            {Action::UtcMinus1200, "UTC-12:00", "UTC+12:00"},
            {Action::UtcMinus1100, "UTC-11:00", "UTC+11:00"},
            {Action::UtcMinus1000, "UTC-10:00", "UTC+10:00"},
            {Action::UtcMinus0930, "UTC-09:30", "UTC+09:30"},
            {Action::UtcMinus0900, "UTC-09:00", "UTC+09:00"},
            {Action::UtcMinus0800, "UTC-08:00", "UTC+08:00"},
            {Action::UtcMinus0700, "UTC-07:00", "UTC+07:00"},
            {Action::UtcMinus0600, "UTC-06:00", "UTC+06:00"},
            {Action::UtcMinus0500, "UTC-05:00", "UTC+05:00"},
            {Action::UtcMinus0400, "UTC-04:00", "UTC+04:00"},
            {Action::UtcMinus0330, "UTC-03:30", "UTC+03:30"},
            {Action::UtcMinus0300, "UTC-03:00", "UTC+03:00"},
            {Action::UtcMinus0200, "UTC-02:00", "UTC+02:00"},
            {Action::UtcMinus0100, "UTC-01:00", "UTC+01:00"},
            {Action::UtcPlus0200, "UTC+02:00", "UTC-02:00"},
            {Action::UtcPlus0300, "UTC+03:00", "UTC-03:00"},
            {Action::UtcPlus0330, "UTC+03:30", "UTC-03:30"},
            {Action::UtcPlus0400, "UTC+04:00", "UTC-04:00"},
            {Action::UtcPlus0430, "UTC+04:30", "UTC-04:30"},
            {Action::UtcPlus0500, "UTC+05:00", "UTC-05:00"},
            {Action::UtcPlus0530, "UTC+05:30", "UTC-05:30"},
            {Action::UtcPlus0545, "UTC+05:45", "UTC-05:45"},
            {Action::UtcPlus0600, "UTC+06:00", "UTC-06:00"},
            {Action::UtcPlus0630, "UTC+06:30", "UTC-06:30"},
            {Action::UtcPlus0700, "UTC+07:00", "UTC-07:00"},
            {Action::UtcPlus0800, "UTC+08:00", "UTC-08:00"},
            {Action::UtcPlus0845, "UTC+08:45", "UTC-08:45"},
            {Action::UtcPlus0900, "UTC+09:00", "UTC-09:00"},
            {Action::UtcPlus0930, "UTC+09:30", "UTC-09:30"},
            {Action::UtcPlus1000, "UTC+10:00", "UTC-10:00"},
            {Action::UtcPlus1030, "UTC+10:30", "UTC-10:30"},
            {Action::UtcPlus1100, "UTC+11:00", "UTC-11:00"},
            {Action::UtcPlus1200, "UTC+12:00", "UTC-12:00"},
            {Action::UtcPlus1245, "UTC+12:45", "UTC-12:45"},
            {Action::UtcPlus1300, "UTC+13:00", "UTC-13:00"},
            {Action::UtcPlus1400, "UTC+14:00", "UTC-14:00"},
        };

        count = sizeof(table) / sizeof(table[0]);

        return table;
    }

    static const Zone* findZone(Action value) {
        size_t count;
        const Zone* table = zones(count);

        for (size_t i = 0; i < count; ++i) {
            if (table[i].action == value)
                return &table[i];
        }

        return nullptr;
    }

    const Zone& currentZone() const {
        const Zone* value = findZone(static_cast<Action>(zone.load()));

        return * (value ? value : findZone(Action::Madrid));
    }

    Preferences prefs;
    bool ready = false; // Owner loop only.

    std::atomic<uint32_t> zone{0};
    std::atomic<Status> status{Status::Idle};
    Action action = Action::Madrid;
};
