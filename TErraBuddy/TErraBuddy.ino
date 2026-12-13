// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file TErraBuddy.ino
 * @brief Integrated backend.
 *
 * Connects acquisition, GPSAM, persistence, UTC integration, logging and diagnostics.
 */

#include "src/include/SensorManager.h"
#include "src/include/RiskEvaluator.h"
#include "src/include/StateManager.h"
#include "src/include/NightDetector.h"
#include "src/include/AlertManager.h"
#include "src/include/UtcLightTracker.h"
#include "src/include/DataLogger.h"
#include "src/include/DiagnosticDisplay.h"
#include "src/include/WebApi.h"
#include "src/include/WifiProvisioner.h"
#include "src/include/ContextTransition.h"
#include "src/include/Catalogue.h"
#include "src/include/ManagementApi.h"
#include "src/include/FilesystemAccess.h"
#include <esp_ota_ops.h>
#include <esp_random.h>
#include <stdarg.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <sys/time.h>
#include <math.h>
#include <string.h>

// Set true only after connecting and calibrating the soil probe.
constexpr bool SOIL_READY = true;

// Session selection is volatile; every physical boot starts with Boston fern.
const char* DEFAULT_PROFILE = "boston_fern";

SensorManager sensors;
ProfileStore profiles;
BotanicalProfile profile{};
StorageManager storage;
PersistentData saved{};
HistoryManager history;
UtcLightTracker dailyTracker;
StateManager states;
NightDetector nightDetector;
AlertManager alerts;
bool running = false, dirty = false, storageOK = false;
uint32_t lastHourly = 0, lastSaveAttempt = 0;
DataLogger logger;
DiagnosticDisplay diagnostics;
bool logAttempted = false, logWriteOK = false, displayReady = false;
uint32_t lastLogSuccess = 0;
uint32_t bootId = 0, lastLog = 0;
bool firstLog = true, previousHealthKnown = false;
uint8_t previousMask = 0;
bool previousUtcOK = false;
MonitoringPublisher monitoringPublisher;
MonitoringSnapshot monitoringFrame;
WebApi web;
WifiProvisioner network;
SessionContext context;
ContextMailbox commands;
ContextCommand ownerCommand;
ManagementApi management;
DeviceSettings deviceSettings;
bool webAttempted = false;
uint32_t lastWebAttempt = 0, lastResourceSample = 0, reportedIp = 0;

// Format an operational event with boot and time references.
void logEvent(uint32_t now, uint64_t utc, const char* message) {
    if (!logger.active())
        return;
    char line[256];
    int n = snprintf(line, sizeof(line), "boot=%08lx uptime_ms=%lu utc_s=%llu %s", (unsigned long)bootId,
                     (unsigned long)now, (unsigned long long)(utc / 1000), message);

    if (n >= 0 && size_t(n) < sizeof(line)) {
        FilesystemAccess::Guard guard;
        logger.event(line);
    }
}

/** @brief Bounded CSV row builder; rejects truncated output. */
struct LogLine {
    char text[768]{};
    size_t used = 0;
    bool ok = true;

    void add(const char* fmt, ...) {
        if (!ok)
            return;

        va_list args;
        va_start(args, fmt);
        int n = vsnprintf(text + used, sizeof(text) - used, fmt, args);
        va_end(args);

        if (n < 0 || size_t(n) >= sizeof(text) - used)
            ok = false;
        else
            used += n;
    }

    void risk(const AdjustedRisk& r) {
        const auto& a = r.individual;
        add(",%d,%d,%llu,%.4f,%.3f,%u", a.instantaneous.valid ? int(a.instantaneous.score) : -1,
            r.valid ? int(r.score) : -1, (unsigned long long)a.exposureSeconds,
            a.persistenceKnown ? a.persistenceRatio : NAN, a.trendPerHour, unsigned(a.attentionDue));
    }
};

// Hash the JSON contents using FNV-1a to bind checkpoints to a profile.
uint32_t profileHash(const char* slug) {
    File f = LittleFS.open(String("/plants/") + slug + ".json", "r");

    if (!f)
        return 0;

    uint32_t h = 2166136261u;

    while (f.available()) {
        int b = f.read();

        if (b < 0)
            break;
        h = (h ^ uint8_t(b)) * 16777619u;
    }

    f.close();

    return h ? h : 1;
}

// Return UTC milliseconds, or zero when the clock is outside the accepted range.
uint64_t utcNow() {
    timeval tv{};
    gettimeofday(&tv, nullptr);

    if (tv.tv_sec < 1704067200LL || uint64_t(tv.tv_sec) > UINT32_MAX)
        return 0;

    return uint64_t(tv.tv_sec) * 1000 + tv.tv_usec / 1000;
}

// Invalidate stale or non-finite readings before evaluation.
SensorReading fresh(SensorReading r, uint32_t now, uint32_t gap) {
    if (!r.valid || !isfinite(r.value) || uint32_t(now - r.timestamp) > gap) {
        r.valid = false;
        r.value = NAN;
    }

    return r;
}

// Update history and evaluate instantaneous and temporal stress.
TemporalAssessment assess(const SensorReading& r, const ParameterLimits& l, const PersistenceLimits& t,
                          uint32_t gap) {
    // A stale/invalid input explicitly breaks continuity, even if its old
    // acquisition timestamp was already consumed by HistoryManager.
    if (!r.valid) {
        SensorReading invalid = r;
        invalid.timestamp = millis();
        history.update(invalid, l, gap);
    }
    else
        history.update(r, l, gap);

    return TemporalEvaluator::evaluate(r, RiskEvaluator::evaluate(r, l), history.get(r.type), l, t);
}

// Route WiFi maintenance through the existing single serial command parser.
bool networkCommand(const char* command) {
    if (strcmp(command, "WIFI_RESET"))
        return false;
    network.requestReset();

    return true;
}

bool invalidateContextCheckpoint(void*) {
    return storageOK && storage.invalidateCheckpoint();
}

uint32_t contextClock() {
    return millis();
}

bool appendContextMetadata(void*, const ContextCommand& candidate, uint32_t generation) {
    if (!logger.active())
        return true;
    FilesystemAccess::Guard guard;

    return logger.context(bootId, generation, candidate.hash, candidate.canonical);
}

// Called from logger.poll() while the filesystem guard is already held.
bool startLoggingContext() {
    if (!running)
        return false;
    if (!logger.context(bootId, context.generation, context.hash, context.canonical))
        return false;
    firstLog = true;
    logAttempted = false;
    logWriteOK = false;
    lastLogSuccess = 0;
    previousHealthKnown = false;

    return true;
}

// Initialise persistent resources before starting concurrent acquisition.
void setup() {
    Serial.begin(115200);
    logger.setCommandHandler(networkCommand);
    logger.setStartHandler(startLoggingContext);

    if (!profiles.begin()) {
        Serial.println("LittleFS failed; no automatic formatting");
        return;
    }

    if (!FilesystemAccess::begin())
        Serial.println("Web disabled: filesystem mutex unavailable");

    bootId = esp_random();

    if (!logger.begin(false))
        Serial.println("LOGGER INIT FAILED");
    else
        Serial.println("LOGGER STOPPED BY DEFAULT");

    storageOK = storage.begin();
    deviceSettings.begin();
    management.configureSettings(deviceSettings);
    char slug[48];
    snprintf(slug, sizeof(slug), "%s", DEFAULT_PROFILE);

    if (!profiles.load(slug, profile)) {
        Serial.println("Profile unavailable");
        logEvent(millis(), 0, "ERROR profile unavailable");
        return;
    }

    char startup[128];
    snprintf(startup, sizeof(startup), "PROFILE %s soil_ready=%u periods_ms=%lu/%lu/%lu", slug,
             unsigned(SOIL_READY), (unsigned long)Config::SHT_PERIOD, (unsigned long)Config::LIGHT_PERIOD,
             (unsigned long)Config::SOIL_PERIOD);
    logEvent(millis(), 0, startup);
    uint32_t hash = profileHash(slug);

    if (!hash) {
        Serial.println("Profile hash unavailable");
        return;
    }

    monitoringFrame.profileHash = hash;
    snprintf(monitoringFrame.slug, sizeof(monitoringFrame.slug), "%s", profile.slug);
    snprintf(monitoringFrame.name, sizeof(monitoringFrame.name), "%s", profile.plant.name);
    snprintf(monitoringFrame.scientificName, sizeof(monitoringFrame.scientificName), "%s",
             profile.scientificName);
    monitoringFrame.provisional = profile.provisional;

    if (!Catalogue::candidate(slug, ownerCommand)) {
        Serial.println("Profile metadata unavailable");
        return;
    }

    if (!context.begin(bootId, profile, hash, ownerCommand.canonical)) {
        Serial.println("Context init failed");
        return;
    }

    if (commands.begin()) {
        management.configure(commands, context);
        web.configure(management);
    }
    else
        Serial.println("Context commands unavailable; monitoring continues");

    if (storageOK && storage.load(saved, hash)) {
        alerts.restore(saved.alertBits, millis());
        Serial.printf("Restored checkpoint: %u records, alert bits %08lx\n", unsigned(saved.count),
                      (unsigned long)saved.alertBits);
    }
    else {
        StorageManager::initialize(saved, hash);
        dirty = true;
        Serial.println("New checkpoint (absent, invalid or profile changed)");
    }

    if (!storageOK) {
        Serial.println("NVS unavailable: running in RAM only");
        logEvent(millis(), 0, "ERROR NVS unavailable");
    }

    if (!sensors.begin()) {
        Serial.println("Sensor tasks failed");
        logEvent(millis(), 0, "ERROR sensor tasks failed");
        return;
    }

    displayReady = diagnostics.begin(sensors.getI2CMutex());

    if (!displayReady) {
        Serial.println("OLED diagnostic init failed");
        logEvent(millis(), 0, "ERROR diagnostic display init failed");
    }

    monitoringFrame.device.flashBytes = ESP.getFlashChipSize();
    monitoringFrame.device.appBytes = ESP.getSketchSize();
    const esp_partition_t* appPartition = esp_ota_get_running_partition();
    monitoringFrame.device.appCapacity = appPartition ? appPartition->size : 0;
    monitoringFrame.device.filesystemBytes = LittleFS.totalBytes();
    monitoringFrame.device.filesystemUsed = LittleFS.usedBytes();
    Serial.printf("WEB_RESOURCES app=%lu capacity=%lu littlefs=%lu used=%lu snapshot=%u web_object=%u\n",
                  (unsigned long)monitoringFrame.device.appBytes,
                  (unsigned long)monitoringFrame.device.appCapacity,
                  (unsigned long)monitoringFrame.device.filesystemBytes,
                  (unsigned long)monitoringFrame.device.filesystemUsed, unsigned(sizeof(MonitoringSnapshot)),
                  unsigned(sizeof(WebApi)));

    network.begin();
    lastHourly = millis();
    running = true;
}

// Main-loop integration and logging; acquisition runs in FreeRTOS tasks.
void loop() {
    {
        FilesystemAccess::Guard guard;
        logger.poll();
    }

    if (!running) {
        delay(100);
        return;
    }

    DeviceSettings::Action settingAction;

    if (deviceSettings.take(settingAction)) {
        bool ok = false;

        switch (settingAction) {
            case DeviceSettings::Action::Madrid:
            case DeviceSettings::Action::Canarias:
            default:
                ok = deviceSettings.setTimezone(settingAction);

                if (ok)
                    nightDetector.reset();
                break;
            case DeviceSettings::Action::ChangeWifi:
                network.requestReconfigure();
                ok = true;
                break;
            case DeviceSettings::Action::FactoryReset:
                // Stop checkpoint writes after erasing them. Preserve log files.
                ok = storageOK && storage.factoryReset();

                if (ok) {
                    dirty = false;
                    ok = deviceSettings.resetTimezone() && network.clearCredentials();
                }

                if (ok) {
                    deviceSettings.finish(true);
                    Serial.println("FACTORY_RESET_OK");
                    delay(100);
                    ESP.restart();
                    return;
                }

                Serial.println("FACTORY_RESET_FAILED");
                break;
        }

        deviceSettings.finish(ok);
    }

    network.update(web);
    // Apply one validated command between complete evaluation cycles.
    bool commandTaken = commands.take(ownerCommand), contextReset = false, commandNoop = false;
    const char* commandError = nullptr;

    if (commandTaken) {
        commandError =
            ContextTransition::apply(ownerCommand, context, profile, history, dailyTracker, states, alerts,
                                     saved, invalidateContextCheckpoint, appendContextMetadata, contextClock,
                                     nullptr, contextReset, commandNoop);
        if (contextReset) {
            nightDetector.reset();
            dirty = false;
            lastHourly = millis();
            firstLog = true;
            char msg[126];
            snprintf(msg, sizeof(msg), "PROFILE_CONTEXT slug=%s hash=%08lx generation=%lu user_defined=%u",
                     profile.slug, (unsigned long)context.hash, (unsigned long)context.generation,
                     unsigned(context.userDefined));
            logEvent(millis(), utcNow(), msg);
            monitoringFrame.combined = {};
            monitoringFrame.priority = {};
            monitoringFrame.state = {};
            monitoringFrame.state.state = PlantState::UNKNOWN;
            snprintf(monitoringFrame.slug, sizeof(monitoringFrame.slug), "%s", profile.slug);
            snprintf(monitoringFrame.name, sizeof(monitoringFrame.name), "%s", profile.plant.name);
            snprintf(monitoringFrame.scientificName, sizeof(monitoringFrame.scientificName), "%s",
                     profile.scientificName);
            monitoringFrame.provisional = profile.provisional;
        }
    }

    SensorSnapshot raw = sensors.getSnapshot();
    SensorSnapshot s = raw;
    uint32_t now = millis();
    uint64_t utc = utcNow();
    s.temperature = fresh(s.temperature, now, Config::SHT_PERIOD * 3 / 2);
    s.airHumidity = fresh(s.airHumidity, now, Config::SHT_PERIOD * 3 / 2);
    s.soilMoisture = fresh(s.soilMoisture, now, Config::SOIL_PERIOD * 3 / 2);
    s.light = fresh(s.light, now, Config::LIGHT_PERIOD * 3 / 2);

    if (!SOIL_READY || s.soilMoisture.value < 0 || s.soilMoisture.value > 100) {
        s.soilMoisture.valid = false;
        s.soilMoisture.value = NAN;
    }

    if (s.light.value < 0) {
        s.light.valid = false;
        s.light.value = NAN;
    }

    context.filter(s);

    uint8_t mask = (s.temperature.valid ? 1 : 0) | (s.airHumidity.valid ? 2 : 0) |
                   (s.soilMoisture.valid ? 4 : 0) | (s.light.valid ? 8 : 0);

    if (!previousHealthKnown || previousMask != mask || previousUtcOK != bool(utc)) {
        char msg[100];
        snprintf(msg, sizeof(msg), "HEALTH valid_mask=%u utc=%u", unsigned(mask), unsigned(bool(utc)));
        logEvent(now, utc, msg);
        previousHealthKnown = true;
        previousMask = mask;
        previousUtcOK = bool(utc);
    }

    auto t =
        assess(s.temperature, profile.plant.temperature, profile.temperatureTime, Config::SHT_PERIOD * 3 / 2);
    auto m =
        assess(s.soilMoisture, profile.plant.soilMoisture, profile.soilTime, Config::SOIL_PERIOD * 3 / 2);
    auto l = assess(s.light, profile.plant.light, profile.lightTime, Config::LIGHT_PERIOD * 3 / 2);
    DailyLightResult day{};
    TemporalAssessment dailyAssessment{};
    const TemporalAssessment* dp = nullptr;

    // Reconstruct the UTC acquisition timestamp from the sample age.
    if (utc && !(context.awaitingSamples & 8)) {
        uint32_t age = now - s.light.timestamp;

        if (age <= Config::LIGHT_PERIOD * 3 / 2 && utc > age) {
            if (dailyTracker.update(utc - age, s.light, Config::LIGHT_PERIOD * 3 / 2, profile.dailyLight,
                                    saved.daily)) {
                dirty = true;
                char msg[140];
                snprintf(msg, sizeof(msg), "DAY_CLOSED day=%lu valid=%lu lux_h=%.3f low=%lu high=%lu",
                         (unsigned long)saved.daily.day, (unsigned long)saved.daily.valid,
                         saved.daily.luxHours, (unsigned long)saved.daily.belowDays,
                         (unsigned long)saved.daily.aboveDays);
                logEvent(now, utc, msg);
            }
        }
        else
            dailyTracker.reset();

        if (UtcLightTracker::result(saved.daily, utc / 86400000ULL, day)) {
            dailyAssessment = TemporalEvaluator::evaluateDaily(day, profile);
            dp = &dailyAssessment;
        }
    }
    else
        dailyTracker.reset();

    // Evaluate combined risks before ranking and state consolidation.
    auto combined = CombinedRiskEvaluator::evaluate(t, m, l);
    auto priority = PriorityManager::evaluate(combined, dp);

    // Conservative coverage: instant temperature/soil must be quantifiable;
    // light below optimal is only interpreted by the daily model.
    // TEST ONLY: allow state validation without daily history.
    bool coverage = t.instantaneous.valid && m.instantaneous.valid && s.light.valid && dp &&
                    (l.instantaneous.valid || l.instantaneous.deviation == Deviation::BELOW);
    const bool night = nightDetector.update(s.light.valid, s.light.value, s.light.timestamp, now, utc,
                                            deviceSettings.timezoneRule());
    auto state = states.update(priority, now, coverage, night);
    auto events = alerts.update(combined, now, dp);

    // Persist alert checkpoint changes independently of notification delivery.
    uint32_t bits = alerts.checkpoint();

    if (bits != saved.alertBits) {
        saved.alertBits = bits;
        dirty = true;
    }

    for (unsigned i = 0; i < events.count; ++i) {
        const auto& e = events.events[i];
        char msg[100];
        snprintf(msg, sizeof(msg), "ALERT condition=%u event=%u scoreKnown=%u score=%u",
                 unsigned(e.condition), unsigned(e.type), unsigned(e.scoreKnown), unsigned(e.score));
        Serial.println(msg);
        logEvent(now, utc, msg);
    }

    if (state.changed) {
        char msg[80];
        snprintf(msg, sizeof(msg), "STATE %u coverage=%u", unsigned(state.state), unsigned(coverage));
        logEvent(now, utc, msg);
    }

    // Append one hourly snapshot, relative to boot rather than UTC boundaries.
    if (uint32_t(now - lastHourly) >= 3600000UL) {
        lastHourly = now;
        HourlyRecord rec{};
        rec.epoch = utc ? utc / 1000 : 0;
        const SensorReading* r[] = {&s.temperature, &s.airHumidity, &s.soilMoisture, &s.light};
        float* v[] = {&rec.temperature, &rec.humidity, &rec.soil, &rec.light};

        for (unsigned i = 0; i < 4; ++i)
            if (r[i]->valid) {
                rec.validMask |= 1u << i;
                *v[i] = r[i]->value;
            }

        StorageManager::append(saved, rec);
        dirty = true;
    }

    // Rate-limit checkpoint write attempts and retry failed saves.
    if (storageOK && context.checkpointAllowed && dirty && uint32_t(now - lastSaveAttempt) >= 5000) {
        lastSaveAttempt = now;

        if (storage.save(saved)) {
            dirty = false;
            Serial.println("Checkpoint saved");
        }
        else {
            Serial.println("Checkpoint save failed; will retry");
            logEvent(now, utc, "ERROR checkpoint save failed");
        }
    }

    // Record a bounded CSV row at the configured logging interval.
    if (logger.active() && (firstLog || uint32_t(now - lastLog) >= DataLogger::PERIOD_MS)) {
        firstLog = false;
        lastLog = now;
        LogLine row;
        row.add("2,%lu,%s,%08lx,", (unsigned long)context.generation, profile.slug,
                (unsigned long)context.hash);
        row.add("%08lx,%lu,%llu,%.2f,%.2f,%.2f,%.2f,%u,%lu,%lu,%lu,%lu", (unsigned long)bootId,
                (unsigned long)now, (unsigned long long)(utc / 1000), s.temperature.value,
                s.airHumidity.value, s.soilMoisture.value, s.light.value, unsigned(mask),
                (unsigned long)(now - s.temperature.timestamp),
                (unsigned long)(now - s.airHumidity.timestamp),
                (unsigned long)(now - s.soilMoisture.timestamp), (unsigned long)(now - s.light.timestamp));
        row.risk(combined.temperature);
        row.risk(combined.soil);
        row.risk(combined.light);
        unsigned interactions = 0;

        for (unsigned i = 0; i < 3; ++i)
            if (combined.interactions[i].active)
                interactions |= 1u << i;
        const PriorityEntry* dominant = priority.hasDominant() ? &priority.ranked[0] : nullptr;
        row.add(",%u,%d,%d,%d,%u,%u,%u,%u,%lu,%lu,%.3f,%lu,%lu,%u,%.3f,%lu,%lu", interactions,
                dominant ? int(dominant->type) : -1, dominant ? int(dominant->source) : -1,
                dominant ? int(dominant->deviation) : -1, unsigned(state.state), unsigned(state.pendingState),
                unsigned(state.transitionPending), unsigned(coverage), (unsigned long)bits,
                (unsigned long)(utc ? dailyTracker.currentDay() : 0),
                utc ? dailyTracker.partialLuxHours() : NAN,
                (unsigned long)(utc ? dailyTracker.coveredSeconds() : 0), (unsigned long)saved.daily.day,
                unsigned(dp != nullptr), dp ? day.luxHours : NAN, (unsigned long)(dp ? day.belowDays : 0),
                (unsigned long)(dp ? day.aboveDays : 0));
        logAttempted = true;
        {
            FilesystemAccess::Guard guard;
            logWriteOK = row.ok && logger.record(row.text);
        }

        if (logWriteOK) {
            lastLogSuccess = millis();
            Serial.println("LOG_SAMPLE_SAVED");
        }
        else
            Serial.println("LOG_SAMPLE_FAILED");
    }

    Serial.printf("T=%.2f RH=%.2f Soil=%.2f Light=%.2f State=%u Coverage=%u Priorities=%u UTC=%s Daily=",
                  s.temperature.value, s.airHumidity.value, s.soilMoisture.value, s.light.value,
                  unsigned(state.state), unsigned(coverage), unsigned(priority.count), utc ? "OK" : "N/A");

    if (dp)
        Serial.printf("%.2f lux.h (%lu low days)\n", day.luxHours, (unsigned long)day.belowDays);
    else
        Serial.println("N/A");

    // Refresh temporary diagnostics using raw sensor readings.
    if (displayReady) {
        uint32_t displayNow = millis();
        const char* logStatus = !logger.isReady()  ? "ERR"
                                : logger.blocked() ? "ERR/LIMIT"
                                : !logger.active() ? "STOP"
                                : !logAttempted    ? "WAIT"
                                : !logWriteOK      ? "ERR"
                                : uint32_t(displayNow - lastLogSuccess) > DataLogger::PERIOD_MS * 2 ? "STALE"
                                                                                                    : "OK";
        char a[22], b[22], c[22];

        if (network.screen(a, b, c))
            diagnostics.showNetwork(a, b, c);
        else
            diagnostics.update(raw, displayNow, SOIL_READY, network.online(), bool(utc), true, logStatus,
                               storageOK);
    }

    // Publish one complete cycle. No handler reads mutable GPSAM managers.
    monitoringFrame.bootId = bootId;
    monitoringFrame.nowMs = now;
    monitoringFrame.utcMs = utc;
    monitoringFrame.raw = raw;
    monitoringFrame.evaluated = s;
    monitoringFrame.soilReady = SOIL_READY;
    monitoringFrame.combined = combined;
    monitoringFrame.priority = priority;
    monitoringFrame.state = state;
    monitoringFrame.dailyAvailable = dp != nullptr;
    monitoringFrame.daily = day;
    monitoringFrame.dailyAssessment = dailyAssessment;
    monitoringFrame.currentDay = utc ? dailyTracker.currentDay() : 0;
    monitoringFrame.coveredSeconds = utc ? dailyTracker.coveredSeconds() : 0;
    monitoringFrame.partialLuxHours = utc ? dailyTracker.partialLuxHours() : 0;
    context.describe(monitoringFrame);

    for (unsigned i = 0; i < 7; ++i)
        monitoringFrame.alerts[i] = alerts.get(static_cast<AlertCondition>(i));
    auto& device = monitoringFrame.device;
    device.wifiConnected = network.online();
    device.rssi = device.wifiConnected ? WiFi.RSSI() : 0;
    const IPAddress ip = device.wifiConnected ? WiFi.localIP() : IPAddress(0, 0, 0, 0);
    snprintf(device.ip, sizeof(device.ip), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
    device.filesystemReady = true;
    device.storageReady = storageOK;
    device.oledReady = displayReady;
    device.loggerReady = logger.isReady();
    device.loggerEnabled = logger.active();
    device.loggerBlocked = logger.blocked();
    device.logWriteKnown = logAttempted;
    device.logWriteOK = logWriteOK;
    device.freeHeap = ESP.getFreeHeap();
    device.minimumHeap = ESP.getMinFreeHeap();
    device.largestBlock = ESP.getMaxAllocHeap();

    if (uint32_t(now - lastResourceSample) >= 30000) {
        lastResourceSample = now;
        FilesystemAccess::Guard guard;
        device.filesystemUsed = LittleFS.usedBytes();
    }

    monitoringPublisher.publish(monitoringFrame);

    if (commandTaken)
        commands.finish(commandError, context.generation, context.revision, commandNoop);
    if (device.wifiConnected) {
        if (!web.active() && (!webAttempted || uint32_t(now - lastWebAttempt) >= 30000)) {
            webAttempted = true;
            lastWebAttempt = now;

            if (!web.begin(monitoringPublisher))
                Serial.println("WEB_START_FAILED; monitoring continues");
        }

        if (web.active() && reportedIp != uint32_t(ip)) {
            reportedIp = uint32_t(ip);
            Serial.printf("WEB_READY http://%s/ source=DEVICE owner_mutations=1\n", device.ip);
        }
    }
    else {
        reportedIp = 0;
        webAttempted = false;
    }

    delay(1000);
}
