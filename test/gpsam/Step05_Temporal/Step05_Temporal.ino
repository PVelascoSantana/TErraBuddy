/** @file Step05_Temporal.ino
 *  @brief Tests exposure durations, trends and UTC-aligned daily light integration.
 *  @details Step 5 checks gaps, duplicate samples, rollover and incomplete-day evidence.
 */

#include "../../src/include/ProfileStore.h"
#include "../../src/include/RiskEvaluator.h"
#include "../../src/include/HistoryManager.h"
#include "../../src/include/TemporalEvaluator.h"
#include "../../src/include/UtcLightTracker.h"
#include <math.h>

ProfileStore store;
BotanicalProfile profile{};
HistoryManager history;
UtcLightTracker daily;
DailyCheckpoint dailyCheckpoint{};
int passed = 0, failed = 0;

void check(const char* label, bool ok) {
    Serial.printf("%-35s %s\n", label, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

TemporalAssessment cold(float value, uint32_t ms, bool valid = true) {
    SensorReading r{SensorType::TEMPERATURE, value, ms, valid};
    const auto& l = profile.plant.temperature;
    history.update(r, l, 45000);

    return TemporalEvaluator::evaluate(r, RiskEvaluator::evaluate(r, l), history.get(r.type), l,
                                       profile.temperatureTime);
}

DailyLightResult simulateDay(uint32_t start, float lux, bool skip = false) {
    // A non-zero UTC day and matching monotonic intervals are required.
    constexpr uint64_t UTC_BASE = 20000ULL * 86400000ULL;

    for (uint32_t t = 0; t <= 86400000UL; t += 30000) {
        // Consecutive days share their midnight sample.
        if ((start && t == 0) || (skip && t == 30000))
            continue;
        const uint32_t timestamp = start + t;
        daily.update(UTC_BASE + timestamp, {SensorType::LIGHT, lux, timestamp, true},
                     45000, profile.dailyLight, dailyCheckpoint);
    }

    DailyLightResult result{};
    UtcLightTracker::result(dailyCheckpoint, daily.currentDay(), result);

    return result;
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("=== TEMPORAL EVALUATION TEST ===");

    if (!store.begin() || !store.load("boston_fern", profile)) {
        Serial.println("Profile loading failed: TEST FAILED");
        return;
    }

    // Use a deterministic test-only tolerance, independent of catalogue revisions.
    profile.temperatureTime.criticalMin = {120, DataConfidence::ESTIMATED, true};

    auto a = cold(12, 0);
    check("Critical first sample", a.instantaneous.score == 80 && a.persistenceKnown && !a.attentionDue);
    a = cold(12, 30000);
    check("30 seconds exposure", a.exposureSeconds == 30 && fabsf(a.persistenceRatio - 0.25f) < 0.001f);
    a = cold(12, 30000);
    check("Duplicate timestamp ignored", a.exposureSeconds == 30);
    cold(12, 60000);
    cold(12, 90000);
    a = cold(12, 120000);
    check("120 seconds: attention due", a.attentionDue && a.exposureSeconds == 120);
    a = cold(20, 150000);
    check("Recovery resets exposure",
          history.get(SensorType::TEMPERATURE).belowCriticalSeconds == 0 && !a.attentionDue);
    check("Positive trend", a.trendPerHour > 0);
    cold(12, 180000);
    a = cold(12, 300000);
    check("Gap resets exposure", a.exposureSeconds == 0);
    cold(12, 330000, false);
    a = cold(12, 360000);
    check("Invalid sample breaks continuity", a.exposureSeconds == 0);
    history.reset();
    cold(12, UINT32_MAX - 14999);
    a = cold(12, 15000);
    check("Millis rollover", a.exposureSeconds == 30);
    daily.reset();
    dailyCheckpoint = DailyCheckpoint{};
    auto d = simulateDay(0, 2000);
    check("Daily integral 48000 lux-hours",
          d.valid && fabsf(d.luxHours - 48000) < 0.1f && d.deviation == Deviation::NONE);
    d = simulateDay(86400000UL, 0);
    check("One dark day, no attention yet",
          d.belowDays == 1 && !TemporalEvaluator::evaluateDaily(d, profile).attentionDue);
    d = simulateDay(172800000UL, 0);
    d = simulateDay(259200000UL, 0);
    check("Three dark days: attention due",
          d.belowDays == 3 && TemporalEvaluator::evaluateDaily(d, profile).attentionDue);
    d = simulateDay(345600000UL, 0, true);
    check("Incomplete day resets streak",
          !d.valid && !dailyCheckpoint.valid && dailyCheckpoint.day == daily.currentDay() - 1 &&
              dailyCheckpoint.belowDays == 0 && dailyCheckpoint.aboveDays == 0 &&
              !TemporalEvaluator::evaluateDaily(d, profile).attentionDue);
    Serial.printf("\nPassed: %d | Failed: %d\n", passed, failed);
    Serial.println(failed ? "TEST FAILED" : "TEST PASSED");
}

void loop() {
}
