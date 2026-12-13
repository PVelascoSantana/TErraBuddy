/** @file Step01_Types.ino
 *  @brief Exercises core sensor, profile, risk and plant-state structures.
 *  @details Step 1 checks representative fields and memory layout before module integration.
 */

#include "../../src/include/Types.h"
SensorSnapshot readings = {{SensorType::TEMPERATURE, 21.5, 0, true},
                           {SensorType::AIR_HUMIDITY, 65.0, 0, true},
                           {SensorType::SOIL_MOISTURE, 45.0, 0, true},
                           {SensorType::LIGHT, 850.0, 0, true}};
PlantProfile profile = {1,
                        "Test Fern",
                        {{12, DataConfidence::ESTIMATED},
                         {18, DataConfidence::ESTIMATED},
                         {25, DataConfidence::ESTIMATED},
                         {35, DataConfidence::ESTIMATED}},
                        {{15, DataConfidence::ESTIMATED},
                         {50, DataConfidence::ESTIMATED},
                         {80, DataConfidence::ESTIMATED},
                         {95, DataConfidence::ESTIMATED}},
                        {{0, DataConfidence::UNKNOWN},
                         {500, DataConfidence::ESTIMATED},
                         {2000, DataConfidence::ESTIMATED},
                         {10000, DataConfidence::ESTIMATED}},
                        {0, DataConfidence::UNKNOWN},
                        {0, DataConfidence::UNKNOWN}};
RiskAssessment testRisk = {
    SensorType::SOIL_MOISTURE, 35,  RiskLevel::MILD, Deviation::BELOW, 30, 20, 600, -0.5,
    DataConfidence::ESTIMATED, true};
PlantStatus status{};

void setup() {
    Serial.begin(115200);
    delay(1000);
    status.state = PlantState::THIRSTY;
    status.risks[0] = testRisk;
    status.dominantRisk = testRisk;
    status.lastUpdate = millis();
    status.isNight = false;
    status.valid = true;
    Serial.println("=== DATA MODEL TEST ===");
    Serial.printf("Plant: %s\n", profile.name);
    Serial.printf("Temperature: %.1f C\n", readings.temperature.value);
    Serial.printf("Air humidity: %.1f %%\n", readings.airHumidity.value);
    Serial.printf("Soil moisture: %.1f %%\n", readings.soilMoisture.value);
    Serial.printf("Light: %.1f lux\n", readings.light.value);
    Serial.printf("Dominant risk: %d/100\n", status.dominantRisk.score);
    Serial.printf("Plant state: %d\n", static_cast<int>(status.state));
    Serial.printf("SensorSnapshot: %u bytes\n", (unsigned)sizeof(SensorSnapshot));
    Serial.printf("PlantProfile: %u bytes\n", (unsigned)sizeof(PlantProfile));
    Serial.printf("PlantStatus: %u bytes\n", (unsigned)sizeof(PlantStatus));
    bool ok = readings.temperature.valid && readings.soilMoisture.value == 45.0f &&
              status.dominantRisk.score == 35 && status.state == PlantState::THIRSTY;
    Serial.println(ok ? "TEST PASSED" : "TEST FAILED");
}

void loop() {
}
