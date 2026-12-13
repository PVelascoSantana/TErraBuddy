/** @file Integration_01_05.ino
 *  @brief Integrates Steps 1–5 with live acquisition and simulated exposure.
 *  @details Checks that sensor, profile, risk and temporal modules agree end to end.
 */

#include "../../src/include/SensorManager.h"
#include "../../src/include/ProfileStore.h"
#include "../../src/include/RiskEvaluator.h"
#include "../../src/include/HistoryManager.h"
#include "../../src/include/TemporalEvaluator.h"
#include "../../src/include/UtcLightTracker.h"
#include <math.h>
SensorManager sensors;
ProfileStore store;
BotanicalProfile profile{};
HistoryManager history;
int passed = 0, failed = 0;

void check(const char* name, bool condition) {
    Serial.printf("%-35s %s\n", name, condition ? "PASS" : "FAIL");

    if (condition)
        ++passed;
    else
        ++failed;
}

TemporalAssessment evaluate(HistoryManager& manager, const SensorReading& reading,
                            const ParameterLimits& limits, const PersistenceLimits& times, uint32_t maxGap) {
    manager.update(reading, limits, maxGap);

    return TemporalEvaluator::evaluate(reading, RiskEvaluator::evaluate(reading, limits),
                                       manager.get(reading.type), limits, times);
}

void printAssessment(const char* name, const SensorReading& reading, const TemporalAssessment& result) {
    Serial.printf("\n%s\n", name);

    if (!reading.valid) {
        Serial.println("  Invalid reading");
        return;
    }

    Serial.printf("  Value: %.2f\n", reading.value);

    if (result.instantaneous.valid)
        Serial.printf("  Risk: %d/100\n", result.instantaneous.score);
    else
        Serial.println("  Risk: UNKNOWN");
    Serial.printf("  Exposure: %llu s\n", (unsigned long long)result.exposureSeconds);
    Serial.printf("  Trend: %.2f units/h\n", result.trendPerHour);

    if (result.persistenceKnown)
        Serial.printf("  Persistence: %.3f\n", result.persistenceRatio);
    else
        Serial.println("  Persistence: N/A");
    Serial.printf("  Attention due: %s\n", result.attentionDue ? "YES" : "NO");
}

void runSimulationTests() {
    HistoryManager simulatedHistory;
    TemporalAssessment result{};

    // Fixed test-only tolerances keep the simulation reproducible without
    // changing the loaded profile used by live monitoring.
    auto temperatureTime = profile.temperatureTime;
    auto soilTime = profile.soilTime;
    temperatureTime.criticalMin = {120, DataConfidence::ESTIMATED, true};
    soilTime.criticalMin = {900, DataConfidence::ESTIMATED, true};

    for (uint32_t t = 0; t <= 120000; t += 30000)
        result = evaluate(simulatedHistory, {SensorType::TEMPERATURE, 12, t, true}, profile.plant.temperature,
                          temperatureTime, 45000);
    check("Critical temperature risk", result.instantaneous.score == 80);
    check("Temperature exposure duration", result.exposureSeconds == 120);
    check("Persistent cold requires attention", result.attentionDue);
    result = evaluate(simulatedHistory, {SensorType::TEMPERATURE, 20, 150000, true},
                      profile.plant.temperature, temperatureTime, 45000);
    check("Temperature recovery", result.instantaneous.score == 0 && !result.attentionDue);

    for (uint32_t t = 0; t <= 900000; t += 300000)
        result = evaluate(simulatedHistory, {SensorType::SOIL_MOISTURE, 20, t, true},
                          profile.plant.soilMoisture, soilTime, 450000);
    check("Critical soil moisture risk", result.instantaneous.score == 80);
    check("Persistent dryness requires attention", result.attentionDue && result.exposureSeconds == 900);
    UtcLightTracker daily;
    DailyCheckpoint checkpoint{};
    DailyLightResult dayResult{};
    constexpr uint64_t UTC_BASE = 20000ULL * 86400000ULL;

    // Feed one continuous stream spanning three complete UTC days.
    for (uint32_t t = 0; t <= 3 * 86400000UL; t += 30000)
        daily.update(UTC_BASE + t, {SensorType::LIGHT, 0, t, true},
                     45000, profile.dailyLight, checkpoint);

    UtcLightTracker::result(checkpoint, daily.currentDay(), dayResult);

    result = TemporalEvaluator::evaluateDaily(dayResult, profile);
    check("Daily light integration", dayResult.valid && dayResult.luxHours == 0);
    check("Three consecutive dark days", dayResult.belowDays == 3);
    check("Persistent light deficiency", result.attentionDue);
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("=== TERRABUDDY INTEGRATION TEST ===");
    bool fsOK = store.begin();
    check("LittleFS initialization", fsOK);
    bool profileOK = fsOK && store.load("boston_fern", profile);
    check("Botanical profile loading", profileOK);

    if (!profileOK) {
        Serial.println("INTEGRATION TEST FAILED");
        return;
    }

    Serial.printf("Plant: %s\n", profile.plant.name);
    bool sensorsOK = sensors.begin();
    check("FreeRTOS acquisition tasks", sensorsOK);

    if (!sensorsOK) {
        Serial.println("INTEGRATION TEST FAILED");
        return;
    }

    delay(2000);
    auto data = sensors.getSnapshot();
    check("Temperature sensor", data.temperature.valid);
    check("Air humidity sensor", data.airHumidity.valid);
    check("Light sensor", data.light.valid);
    check("Soil moisture reading",
          data.soilMoisture.valid && data.soilMoisture.value >= 0 && data.soilMoisture.value <= 100);
    check("SHT3X synchronized readings", data.temperature.valid && data.airHumidity.valid &&
                                             data.temperature.timestamp == data.airHumidity.timestamp);
    runSimulationTests();
    Serial.printf("\nPassed: %d | Failed: %d\n", passed, failed);
    Serial.println(failed == 0 ? "INTEGRATION TEST PASSED" : "INTEGRATION TEST FAILED");
    Serial.println("\n=== LIVE MONITORING ===");
}

void loop() {
    if (failed > 0) {
        delay(1000);
        return;
    }

    auto data = sensors.getSnapshot();
    auto temperature = evaluate(history, data.temperature, profile.plant.temperature, profile.temperatureTime,
                                Config::SHT_PERIOD * 3 / 2);
    auto soil = evaluate(history, data.soilMoisture, profile.plant.soilMoisture, profile.soilTime,
                         Config::SOIL_PERIOD * 3 / 2);
    auto light =
        evaluate(history, data.light, profile.plant.light, profile.lightTime, Config::LIGHT_PERIOD * 3 / 2);
    Serial.println("\n==========================");
    printAssessment("TEMPERATURE", data.temperature, temperature);
    printAssessment("SOIL MOISTURE", data.soilMoisture, soil);
    printAssessment("LIGHT", data.light, light);
    Serial.printf("\nAir humidity: %.2f %%\n", data.airHumidity.value);
    delay(5000);
}
