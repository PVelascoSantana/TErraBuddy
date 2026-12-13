/** @file Step09_Alerts.ino
 *  @brief Checks independent alert opening, escalation, reminders and recovery.
 *  @details Step 9 ensures missing data does not silently resolve an active alert.
 */

#include "../../src/include/AlertManager.h"
#include <Arduino.h>
int passed = 0, failed = 0;

void check(const char* label, bool ok) {
    Serial.printf("%-42s %s\n", label, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

AdjustedRisk sample(SensorType type, Deviation d, uint8_t score, bool valid, bool due) {
    AdjustedRisk r{};
    r.valid = valid;
    r.score = score;
    r.individual.instantaneous.type = type;
    r.individual.instantaneous.deviation = d;
    r.individual.instantaneous.valid = valid;
    r.individual.persistenceKnown = due;
    r.individual.attentionDue = due;
    r.individual.toleranceConfidence = DataConfidence::ESTIMATED;
    r.individual.toleranceSeconds = 120;
    r.individual.exposureSeconds = due ? 120 : 0;

    return r;
}

bool event(const AlertBatch& b, AlertCondition c, AlertEventType type) {
    for (unsigned i = 0; i < b.count; ++i)
        if (b.events[i].condition == c && b.events[i].type == type)
            return true;
    return false;
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("=== ALERT MANAGER TEST ===");
    using T = SensorType;
    using D = Deviation;
    using C = AlertCondition;
    using E = AlertEventType;
    AlertManager m;
    CombinedAssessment c{};
    c.temperature = sample(T::TEMPERATURE, D::NONE, 0, true, false);
    c.soil = sample(T::SOIL_MOISTURE, D::NONE, 0, true, false);
    c.light = sample(T::LIGHT, D::BELOW, 0, false, false);
    check("Normal and darkness: no alert", m.update(c, 0).count == 0);
    c.soil = sample(T::SOIL_MOISTURE, D::BELOW, 60, true, false);
    check("Transient moderate deviation", m.update(c, 1000).count == 0);
    c.soil = sample(T::SOIL_MOISTURE, D::BELOW, 60, true, true);
    check("Persistence opens alert", event(m.update(c, 2000), C::DRY_SOIL, E::OPENED));
    check("No repeated opening", m.update(c, 3000).count == 0);
    c.temperature = sample(T::TEMPERATURE, D::ABOVE, 80, true, false);
    check("Independent critical alert",
          event(m.update(c, 4000), C::HOT, E::OPENED) && m.get(C::DRY_SOIL).active);
    c.soil.score = 80;
    check("Escalation", event(m.update(c, 5000), C::DRY_SOIL, E::ESCALATED));
    c.soil.score = 70;
    m.update(c, 6000);
    c.soil.score = 80;
    check("No repeated escalation", m.update(c, 7000).count == 0);
    check("Reminder after six hours", event(m.update(c, 21605000), C::DRY_SOIL, E::REMINDER));
    check("Reminder not repeated", m.update(c, 21605001).count == 0);
    c.soil = sample(T::SOIL_MOISTURE, D::UNKNOWN, 0, false, false);
    check("Missing data keeps alert",
          m.update(c, 21606000).count == 0 && m.get(C::DRY_SOIL).active && !m.get(C::DRY_SOIL).dataKnown);
    c.soil = sample(T::SOIL_MOISTURE, D::NONE, 0, true, false);
    m.update(c, 21607000);
    check("Recovery confirmation starts", m.get(C::DRY_SOIL).recovering);
    c.soil = sample(T::SOIL_MOISTURE, D::BELOW, 80, true, true);
    m.update(c, 21608000);
    check("Relapse cancels recovery", !m.get(C::DRY_SOIL).recovering);
    c.soil = sample(T::SOIL_MOISTURE, D::NONE, 0, true, false);
    m.update(c, 21609000);
    check("Recovery closes only its own alert",
          event(m.update(c, 21669000), C::DRY_SOIL, E::RESOLVED) && m.get(C::HOT).active);
    auto daily = sample(T::LIGHT, D::BELOW, 0, false, true).individual;
    check("Daily unknown score opens alert",
          event(m.update(c, 21670000, &daily), C::DAILY_LOW_LIGHT, E::OPENED) &&
              !m.get(C::DAILY_LOW_LIGHT).scoreKnown);
    check("Missing daily result not recovery",
          m.update(c, 21671000).count == 0 && m.get(C::DAILY_LOW_LIGHT).active);
    daily.instantaneous.deviation = D::NONE;
    daily.attentionDue = false;
    m.update(c, 21672000, &daily);
    check("Daily recovery", event(m.update(c, 21732000, &daily), C::DAILY_LOW_LIGHT, E::RESOLVED));
    m.reset();
    c.temperature = sample(T::TEMPERATURE, D::BELOW, 80, true, false);
    m.update(c, 0xfffffff0UL);
    c.temperature = sample(T::TEMPERATURE, D::NONE, 0, true, false);
    m.update(c, 0xfffffff5UL);
    check("Millis rollover recovery", event(m.update(c, 59989UL), C::COLD, E::RESOLVED));
    m.reset();
    check("Reset clears alerts", !m.get(C::HOT).active && !m.get(C::COLD).active);
    Serial.printf("\nPassed: %d | Failed: %d\n", passed, failed);
    Serial.println(failed ? "TEST FAILED" : "TEST PASSED");
}

void loop() {
}
