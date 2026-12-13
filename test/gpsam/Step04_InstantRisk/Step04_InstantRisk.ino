/** @file Step04_InstantRisk.ino
 *  @brief Checks instantaneous GPSAM scores, severity and invalid-input handling.
 *  @details Step 4 also verifies that air humidity and low instantaneous light remain unscored.
 */

#include "../../src/include/ProfileStore.h"
#include "../../src/include/RiskEvaluator.h"
ProfileStore store;
BotanicalProfile profile{};
int passed = 0, failed = 0;

void test(const char* name, SensorType type, float value, const ParameterLimits& limits, int expectedScore,
          RiskLevel expectedLevel, bool expectedValid, bool sensorValid = true) {
    SensorReading reading{type, value, millis(), sensorValid};
    auto risk = RiskEvaluator::evaluate(reading, limits);
    bool ok = risk.valid == expectedValid && risk.level == expectedLevel &&
              (!expectedValid || risk.score == expectedScore);
    if (ok)
        ++passed;
    else
        ++failed;
    Serial.printf("%-24s | ", name);

    if (risk.valid)
        Serial.printf("Risk: %3d | ", risk.score);
    else
        Serial.print("Risk: UNKNOWN | ");
    Serial.println(ok ? "PASS" : "FAIL");
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("=== RISK EVALUATOR TEST ===");

    if (!store.begin() || !store.load("boston_fern", profile)) {
        Serial.println("Profile loading failed");
        return;
    }

    const auto& temp = profile.plant.temperature;
    const auto& soil = profile.plant.soilMoisture;
    const auto& light = profile.plant.light;
    test("Optimal temperature", SensorType::TEMPERATURE, 20, temp, 0, RiskLevel::OPTIMAL, true);
    test("Low temperature", SensorType::TEMPERATURE, 14, temp, 40, RiskLevel::MODERATE, true);
    test("Critical cold", SensorType::TEMPERATURE, 12, temp, 80, RiskLevel::CRITICAL, true);
    test("Extreme cold", SensorType::TEMPERATURE, 5, temp, 100, RiskLevel::CRITICAL, true);
    test("High temperature", SensorType::TEMPERATURE, 28, temp, 40, RiskLevel::MODERATE, true);
    test("Critical heat", SensorType::TEMPERATURE, 32, temp, 80, RiskLevel::CRITICAL, true);
    test("Optimal soil", SensorType::SOIL_MOISTURE, 60, soil, 0, RiskLevel::OPTIMAL, true);
    test("Dry soil", SensorType::SOIL_MOISTURE, 32.5, soil, 40, RiskLevel::MODERATE, true);
    test("Critical wet soil", SensorType::SOIL_MOISTURE, 90, soil, 80, RiskLevel::CRITICAL, true);
    test("Optimal light", SensorType::LIGHT, 5000, light, 0, RiskLevel::OPTIMAL, true);
    test("Excess light", SensorType::LIGHT, 17500, light, 40, RiskLevel::MODERATE, true);
    test("Darkness", SensorType::LIGHT, 0, light, 0, RiskLevel::UNKNOWN, false);
    test("Invalid sensor", SensorType::TEMPERATURE, 20, temp, 0, RiskLevel::UNKNOWN, false, false);
    test("Air humidity", SensorType::AIR_HUMIDITY, 60, temp, 0, RiskLevel::UNKNOWN, false);
    Serial.printf("\nPassed: %d\nFailed: %d\n", passed, failed);
    Serial.println(failed == 0 ? "TEST PASSED" : "TEST FAILED");
}

void loop() {
}
