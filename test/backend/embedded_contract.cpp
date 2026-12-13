/** @file embedded_contract.cpp
 *  @brief Exercises production snapshot publication and JSON serialization on the host.
 *  @details Checks bounded output, concurrent copies and GPSAM regression cases without hardware.
 */

#include "MonitoringJson.h"
#include "RiskEvaluator.h"
#include <assert.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <thread>

static ParameterLimits limits(float low, float optimalLow, float optimalHigh, float high) {
    return {{low, DataConfidence::ESTIMATED},
            {optimalLow, DataConfidence::ESTIMATED},
            {optimalHigh, DataConfidence::ESTIMATED},
            {high, DataConfidence::ESTIMATED}};
}

static TemporalAssessment temporal(const SensorReading& reading, const ParameterLimits& bounds) {
    TemporalAssessment t{};
    t.instantaneous = RiskEvaluator::evaluate(reading, bounds);
    t.persistenceRatio = NAN;
    t.trendPerHour = NAN;

    return t;
}

static void evaluate(MonitoringSnapshot& s) {
    s.combined =
        CombinedRiskEvaluator::evaluate(temporal(s.evaluated.temperature, limits(12, 16, 24, 32)),
                                        temporal(s.evaluated.soilMoisture, limits(20, 45, 75, 90)),
                                        temporal(s.evaluated.light, limits(NAN, 2700, 10000, 25000)));
    s.priority = PriorityManager::evaluate(s.combined, nullptr);
}

static MonitoringSnapshot base() {
    MonitoringSnapshot s{};
    s.bootId = 0xabcdef01;
    s.profileHash = 0x12345678;
    s.nowMs = 1000000;
    s.utcMs = 1796817600000ULL;
    std::strcpy(s.slug, "boston_fern");
    std::strcpy(s.name, "Helecho de Boston");
    std::strcpy(s.scientificName, "Nephrolepis exaltata");
    s.raw.temperature = {SensorType::TEMPERATURE, 22.4f, 999000, true};
    s.raw.airHumidity = {SensorType::AIR_HUMIDITY, 64, 999000, true};
    s.raw.soilMoisture = {SensorType::SOIL_MOISTURE, 58, 900000, true};
    s.raw.light = {SensorType::LIGHT, 4200, 999000, true};
    s.evaluated = s.raw;
    s.soilReady = true;
    s.state.state = PlantState::HAPPY;
    s.state.coverageAdequate = true;
    s.dailyAvailable = true;
    s.daily = {58600, 86400, true, Deviation::NONE, 0, 0};
    s.dailyAssessment.persistenceRatio = NAN;
    s.dailyAssessment.trendPerHour = NAN;
    s.currentDay = s.utcMs / 86400000ULL;
    s.coveredSeconds = 43200;
    s.partialLuxHours = 28400;
    s.device.wifiConnected = true;
    s.device.oledReady = true;
    s.device.filesystemReady = true;
    s.device.storageReady = true;
    s.device.loggerReady = true;
    s.device.loggerEnabled = true;
    std::strcpy(s.device.ip, "192.168.1.50");
    s.device.rssi = -55;
    evaluate(s);

    return s;
}

static void emit(const char* name, MonitoringSnapshot s, uint32_t responseMs = 1000100) {
    MonitoringPublisher publisher;
    MonitoringSnapshot out;
    assert(!publisher.read(out));
    publisher.publish(s);
    assert(publisher.read(out));
    assert(out.sequence == 1 && out.bootId == s.bootId);
    char json[MonitoringJson::CAPACITY], device[2048], display[256];
    size_t n = MonitoringJson::monitoring(out, responseMs, json, sizeof(json));
    assert(n > 0 && n < sizeof(json));
    assert(MonitoringJson::device(out, "4.0.0", "host-test", "ESP32_DEV", 4096, device, sizeof(device)) > 0);
    assert(MonitoringJson::display(out, display, sizeof(display)) > 0);
    char bounded[33];
    std::memset(bounded, 'X', sizeof(bounded));
    assert(MonitoringJson::monitoring(out, responseMs, bounded, 32) == 0 && bounded[32] == 'X');
    std::printf("{\"case\":\"%s\",\"monitoring\":%s,\"device\":%s,\"display\":%s}\n", name, json, device,
                display);
}

static void regression() {
    const auto t = limits(12, 16, 24, 32);
    auto score = RiskEvaluator::evaluate({SensorType::TEMPERATURE, 28, 1000, true}, t);
    assert(score.valid && score.score == 40 && score.level == RiskLevel::MODERATE);
    auto a = temporal({SensorType::TEMPERATURE, 30, 1000, true}, t);
    auto b = temporal({SensorType::SOIL_MOISTURE, 20, 1000, true}, limits(20, 45, 75, 90));
    auto l = temporal({SensorType::LIGHT, 4200, 1000, true}, limits(NAN, 2700, 10000, 25000));
    auto combined = CombinedRiskEvaluator::evaluate(a, b, l);
    assert(combined.temperature.score == 75 && combined.soil.score == 95);
    auto priority = PriorityManager::evaluate(combined);
    StateManager states;
    assert(states.update(priority, 1000, true).state == PlantState::THIRSTY); // Critical entry.
    AlertManager alerts;
    auto events = alerts.update(combined, 1000);
    assert(events.count == 1 && events.events[0].condition == AlertCondition::DRY_SOIL);
    combined.soil.individual.instantaneous.deviation = Deviation::UNKNOWN;
    combined.soil.valid = false;
    assert(alerts.update(combined, 2000).count == 0);
    assert(alerts.get(AlertCondition::DRY_SOIL).active && !alerts.get(AlertCondition::DRY_SOIL).dataKnown);
    HistoryManager history;
    auto soilLimits = limits(20, 45, 75, 90);
    assert(history.update({SensorType::SOIL_MOISTURE, 30, 1000, true}, soilLimits, 450000));
    assert(history.update({SensorType::SOIL_MOISTURE, 25, 301000, true}, soilLimits, 450000));
    auto h = history.get(SensorType::SOIL_MOISTURE);
    assert(h.belowOptimalSeconds == 300 && std::fabs(h.trend + 60) < 0.001);
    PersistenceLimits times{};
    times.optimalMin = {600, DataConfidence::ESTIMATED, true};
    auto soil = SensorReading{SensorType::SOIL_MOISTURE, 25, 301000, true};
    auto elapsed =
        TemporalEvaluator::evaluate(soil, RiskEvaluator::evaluate(soil, soilLimits), h, soilLimits, times);
    assert(elapsed.persistenceKnown && elapsed.persistenceRatio == 0.5f && !elapsed.attentionDue);
    // Non-critical state entry and recovery retain the existing 60-second confirmation.
    states.reset();
    a = temporal({SensorType::TEMPERATURE, 28, 1000, true}, t);
    b = temporal({SensorType::SOIL_MOISTURE, 58, 1000, true}, soilLimits);
    priority = PriorityManager::evaluate(CombinedRiskEvaluator::evaluate(a, b, l));
    assert(states.update(priority, 1000, true).state == PlantState::UNKNOWN);
    assert(states.update(priority, 60999, true).state == PlantState::UNKNOWN);
    assert(states.update(priority, 61000, true).state == PlantState::HOT);
    PriorityAssessment none{};
    assert(states.update(none, 62000, true).state == PlantState::HOT);
    assert(states.update(none, 122000, true).state == PlantState::HAPPY);
}

static void concurrency() {
    MonitoringPublisher publisher;
    std::atomic<bool> done(false);
    std::thread writer([&] {
        for (unsigned i = 1; i <= 20000; ++i) {
            auto s = base();
            s.nowMs = i;
            s.profileHash = i;
            s.raw.temperature.value = float(i);
            s.state.sinceMs = i;
            publisher.publish(s);
        }

        done = true;
    });
    unsigned reads = 0;
    do {
        MonitoringSnapshot s;

        if (publisher.read(s)) {
            assert(s.profileHash == s.nowMs && s.raw.temperature.value == float(s.nowMs) &&
                   s.state.sinceMs == s.nowMs);
            ++reads;
        }
    } while (!done);
    writer.join();
    assert(reads > 0);
}

int main() {
    regression();
    concurrency();
    auto s = base();
    emit("happy", s);
    const char* names[] = {"HAPPY",     "THIRSTY",      "OVERWATERED", "HOT",    "COLD",
                           "LOW_LIGHT", "EXCESS_LIGHT", "SLEEPING",    "UNKNOWN"};
    for (unsigned i = 0; i < 9; ++i) {
        s = base();
        s.state.state = static_cast<PlantState>(i);
        emit(names[i], s);
    }

    s = base();
    s.dailyAvailable = false;
    s.state.state = PlantState::UNKNOWN;
    s.state.coverageAdequate = false;
    emit("history", s);
    s.utcMs = 0;
    s.currentDay = 0;
    emit("no_clock", s);
    s = base();
    s.raw.temperature.valid = false;
    s.raw.temperature.value = NAN;
    s.evaluated = s.raw;
    evaluate(s);
    s.state.state = PlantState::UNKNOWN;
    s.state.coverageAdequate = false;
    emit("invalid", s);
    s.raw.temperature.timestamp = 0;
    emit("waiting", s);
    s = base();
    s.raw.soilMoisture.timestamp = 1;
    s.evaluated.soilMoisture.valid = false;
    evaluate(s);
    s.state.state = PlantState::UNKNOWN;
    s.state.coverageAdequate = false;
    s.alerts[2] = {true, false, false, false, 0, 1000};
    emit("stale", s);
    s = base();
    s.soilReady = false;
    s.evaluated.soilMoisture.valid = false;
    evaluate(s);
    s.state.state = PlantState::UNKNOWN;
    s.state.coverageAdequate = false;
    emit("disabled", s);
    s = base();
    s.raw.light.value = 500;
    s.evaluated = s.raw;
    evaluate(s);
    emit("low_instant", s);
    s = base();
    s.raw.soilMoisture.value = 0;
    s.evaluated = s.raw;
    evaluate(s);
    s.state.state = PlantState::THIRSTY;
    s.alerts[2] = {true, false, true, true, 100, 1000};
    emit("zero_soil", s);
    s = base();
    s.state.transitionPending = true;
    s.state.pendingState = PlantState::HOT;
    emit("pending", s);
    s = base();
    s.state.state = PlantState::LOW_LIGHT;
    s.daily.deviation = Deviation::BELOW;
    s.daily.belowDays = 3;
    s.dailyAssessment.instantaneous.type = SensorType::LIGHT;
    s.dailyAssessment.instantaneous.deviation = Deviation::BELOW;
    s.dailyAssessment.exposureSeconds = 259200;
    s.dailyAssessment.toleranceSeconds = 259200;
    s.dailyAssessment.persistenceKnown = true;
    s.dailyAssessment.persistenceRatio = 1;
    s.dailyAssessment.attentionDue = true;
    s.alerts[5] = {true, false, true, false, 0, 1000};
    emit("daily_alert", s);
    s = base();

    for (auto& a : s.alerts)
        a = {true, false, false, false, 0, 1000};
    emit("all_alerts", s);
    s = base();
    std::strcpy(s.name, "Fern \"quoted\" \\ café\n");
    emit("escaping", s);
    s = base();
    s.nowMs = 2000;
    s.raw.temperature.timestamp = 0xfffffff0;
    s.evaluated = s.raw;
    emit("rollover", s, 2100);
    s = base();
    emit("aging", s, 1045000);
    std::fprintf(stderr,
                 "publisher_bytes=%zu snapshot_bytes=%zu; regression/concurrency/bounds assertions passed\n",
                 sizeof(MonitoringPublisher), sizeof(MonitoringSnapshot));
}
