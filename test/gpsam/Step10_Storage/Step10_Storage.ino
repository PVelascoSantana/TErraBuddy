/** @file Step10_Storage.ino
 *  @brief Tests versioned checkpoints, alert restoration and UTC daily light.
 *  @details Step 10 uses the isolated tb_test NVS namespace to protect production state.
 */

#include "../../src/include/StorageManager.h"
#include "../../src/include/UtcLightTracker.h"
#include "../../src/include/AlertManager.h"
#include <Arduino.h>
#include <math.h>
StorageManager store;
unsigned passed = 0, failed = 0;

void check(const char* label, bool ok) {
    Serial.printf("%-40s %s\n", label, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    PersistentData d{}, r{};
    constexpr uint32_t hash = 0x1234;
    check("NVS open", store.begin("tb_test"));
    StorageManager::initialize(d, hash);
    check("Initial checkpoint valid", StorageManager::valid(d, hash));

    for (unsigned i = 0; i < 30; ++i) {
        HourlyRecord h{};
        h.epoch = i;
        StorageManager::append(d, h);
    }

    check("Bounded history wraps", d.count == 24 && d.next == 6 && d.hourly[d.next].epoch == 6);
    d.alertBits = 5;
    check("NVS write", store.save(d));
    check("NVS read and CRC", store.load(r, hash) && r.count == 24 && r.alertBits == 5);
    check("Wrong profile rejected", !store.load(r, hash + 1));
    r.hourly[0].epoch ^= 1;
    check("Corruption rejected", !StorageManager::valid(r, hash));
    AlertManager alerts;
    check("Active alert restored", alerts.restore(d.alertBits, 100) &&
                                       alerts.get(AlertCondition::COLD).active &&
                                       !alerts.get(AlertCondition::HOT).active);
    check("Restored checkpoint stable", alerts.checkpoint() == d.alertBits);
    check("Bad alert bits rejected", !alerts.restore(15, 100));
    UtcLightTracker tracker;
    DailyCheckpoint last{};
    ParameterLimits limits{};
    limits.optimalMin = {1000, DataConfidence::ESTIMATED};
    limits.optimalMax = {100000, DataConfidence::ESTIMATED};
    const uint64_t start = 20000ULL * 86400000ULL;

    for (uint32_t i = 0; i <= 3 * 86400000UL; i += 30000) {
        SensorReading x{SensorType::LIGHT, 0, i, true};
        tracker.update(start + i, x, 45000, limits, last);
    }

    check("Three complete low-light days", last.valid && last.belowDays == 3 && last.luxHours == 0);
    DailyLightResult day{};
    check("Fresh daily result", UtcLightTracker::result(last, 20003, day) && day.belowDays == 3);
    check("Stale daily result rejected", !UtcLightTracker::result(last, 20004, day));
    tracker.reset();

    for (uint32_t i = 30000; i <= 86400000UL; i += 30000) {
        SensorReading x{SensorType::LIGHT, 2000, i, true};
        tracker.update(start + 3 * 86400000ULL + i, x, 45000, limits, last);
    }

    check("Partial day invalidates streak", !last.valid && last.belowDays == 0);
    tracker.reset();

    for (uint32_t i = 0; i <= 86400000UL; i += 30000) {
        SensorReading x{SensorType::LIGHT, 2000, i, true};
        tracker.update(start + 4 * 86400000ULL + i, x, 45000, limits, last);
    }

    check("Trapezoid integral 48000 lux.h", last.valid && fabs(last.luxHours - 48000) < 0.1);
    Serial.printf("Passed: %u | Failed: %u\n", passed, failed);
    Serial.println(failed ? "TEST FAILED" : "TEST PASSED");
}

void loop() {
}
