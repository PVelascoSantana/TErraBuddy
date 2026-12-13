/** @file Step02_Sensors.ino
 *  @brief Prints live readings and timestamps from concurrent acquisition tasks.
 *  @details Step 2 verifies sensor availability and snapshot publication on hardware.
 */

#include "../../src/include/SensorManager.h"
SensorManager sensors;

void printReading(const char* name, const SensorReading& reading, const char* unit) {
    if (reading.valid)
        Serial.printf("%-15s %7.2f %-4s | Timestamp: %lu ms\n", name, reading.value, unit,
                      (unsigned long)reading.timestamp);
    else
        Serial.printf("%-15s INVALID\n", name);
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("=== SENSOR MANAGER TEST ===");

    if (!sensors.begin()) {
        Serial.println("Initialization failed. Restarting.");
        delay(1000);
        ESP.restart();
    }

    Serial.println("Acquisition tasks started");
}

void loop() {
    auto data = sensors.getSnapshot();
    Serial.printf("\nSystem uptime: %lu ms\n", (unsigned long)millis());
    printReading("Temperature", data.temperature, "C");
    printReading("Air humidity", data.airHumidity, "%");
    printReading("Soil moisture", data.soilMoisture, "%");
    printReading("Light", data.light, "lux");
    delay(2000);
}
