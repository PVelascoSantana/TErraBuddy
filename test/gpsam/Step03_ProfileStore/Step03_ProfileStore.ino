/** @file Step03_ProfileStore.ino
 *  @brief Loads all ten built-in botanical profiles from LittleFS.
 *  @details Step 3 checks unknown thresholds and rejects missing profiles without changing the last valid one.
 */

#include "../../src/include/ProfileStore.h"
#include <math.h>
ProfileStore store;
const char* slugs[] = {"boston_fern", "pothos", "monstera",     "peace_lily",   "snake_plant",
                       "aloe",        "jade",   "spider_plant", "rubber_plant", "philodendron"};

void setup() {
    Serial.begin(115200);
    delay(1000);

    if (!store.begin()) {
        Serial.println("LittleFS mount FAILED");
        return;
    }

    bool passed = true;

    for (auto slug : slugs) {
        BotanicalProfile p{};
        bool ok = store.load(slug, p);
        Serial.printf("%s: %s\n", slug, ok ? "OK" : "FAILED");
        passed &= ok;

        if (ok)
            Serial.printf("  %s | %.1f C - %.1f C\n", p.plant.name, p.plant.temperature.optimalMin.value,
                          p.plant.temperature.optimalMax.value);
    }

    BotanicalProfile fern{}, aloe{};
    passed &= store.load("boston_fern", fern) && fern.plant.temperature.criticalMin.value == 12 &&
              fern.soilTime.optimalMin.seconds == 7200 && fern.dailyLightBelow.seconds == 259200;
    passed &= store.load("aloe", aloe) &&
              aloe.plant.soilMoisture.criticalMin.confidence == DataConfidence::UNKNOWN &&
              isnan(aloe.plant.soilMoisture.criticalMin.value) && !aloe.soilTime.criticalMin.known;
    passed &= !store.load("not_found", fern) && fern.plant.temperature.criticalMin.value == 12;
    Serial.println(passed ? "TEST PASSED" : "TEST FAILED");
}

void loop() {
}
