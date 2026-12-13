/** @file Step08_State.ino
 *  @brief Exercises plant-state entry, hysteresis, recovery and pending transitions.
 *  @details Step 8 checks critical overrides, nighttime precedence and timer rollover.
 */

#include "../../src/include/StateManager.h"

int passed = 0, failed = 0;

void check(const char* label, bool ok) {
    Serial.printf("%-44s %s\n", label, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

PriorityEntry entry(SensorType type, Deviation deviation, uint8_t score, bool valid, bool due,
                    PrioritySource source) {
    PriorityEntry e{};
    e.type = type;
    e.deviation = deviation;
    e.source = source;
    e.risk.valid = valid;
    e.risk.score = score;
    e.risk.individual.attentionDue = due;

    return e;
}

PriorityAssessment one(PriorityEntry e) {
    PriorityAssessment p{};
    p.ranked[0] = e;
    p.count = 1;

    return p;
}

PriorityAssessment two(PriorityEntry a, PriorityEntry b) {
    PriorityAssessment p = one(a);
    p.ranked[1] = b;
    p.count = 2;

    return p;
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("=== STATE MANAGER TEST ===");
    using S = PlantState;
    using T = SensorType;
    using D = Deviation;
    using P = PrioritySource;
    StateManager m;
    PriorityAssessment empty{};
    auto dry = entry(T::SOIL_MOISTURE, D::BELOW, 20, true, false, P::INSTANTANEOUS);
    auto hot = entry(T::TEMPERATURE, D::ABOVE, 60, true, false, P::INSTANTANEOUS);
    auto cold = entry(T::TEMPERATURE, D::BELOW, 80, true, false, P::INSTANTANEOUS);
    check("Incomplete coverage stays unknown", m.update(empty, 0, false).state == S::UNKNOWN);
    m.update(empty, 0, true);
    check("Normal state confirmed", m.update(empty, 60000, true).state == S::HAPPY);
    check("Entry waits for confirmation", m.update(one(dry), 61000, true).transitionPending);
    check("Entry confirmed after 60 seconds", m.update(one(dry), 121000, true).state == S::THIRSTY);
    dry.risk.score = 19;
    check("Small fluctuation retains state", m.update(one(dry), 122000, true).state == S::THIRSTY);
    dry.risk.score = 10;
    check("Recovery waits", m.update(one(dry), 123000, true).state == S::THIRSTY);
    dry.risk.score = 15;
    check("Recovery cancelled by rebound", !m.update(one(dry), 150000, true).transitionPending);
    dry.risk.score = 10;
    m.update(one(dry), 151000, true);
    check("Recovery confirmed", m.update(one(dry), 211000, true).state == S::HAPPY);
    m.update(one(hot), 212000, true);
    m.update(one(hot), 272000, true);
    dry.risk.score = 65;
    check("Small challenger margin ignored", m.update(two(dry, hot), 273000, true).state == S::HOT);
    dry.risk.score = 70;
    check("Exact margin starts confirmation", m.update(two(dry, hot), 274000, true).transitionPending);
    check("Challenger confirmed", m.update(two(dry, hot), 334000, true).state == S::THIRSTY);
    check("New critical condition immediate", m.update(two(cold, dry), 335000, true).state == S::COLD);
    dry.risk.score = 85;
    check("Two critical risks stabilized", m.update(two(dry, cold), 336000, true).state == S::COLD);
    auto daily = entry(T::LIGHT, D::BELOW, 0, false, true, P::DAILY_LIGHT);
    m.reset();
    m.update(one(daily), 0, true, true);
    check("Daily deficit outranks sleeping", m.update(one(daily), 60000, true, true).state == S::LOW_LIGHT);
    check("Missing coverage never implies happy", m.update(empty, 61000, false).state == S::UNKNOWN);
    m.update(empty, 62000, true, true);
    check("Night confirmed", m.update(empty, 122000, true, true).state == S::SLEEPING);
    check("Critical interrupts sleeping", m.update(one(cold), 123000, true, true).state == S::COLD);
    m.reset();
    m.update(empty, 0xfffffff0UL, true);
    check("Millis rollover", m.update(empty, 59984UL, true).state == S::HAPPY);
    dry.risk.score = 70;
    m.reset();
    m.update(one(hot), 0, true);
    m.update(one(dry), 30000, true);
    check("New candidate resets timer", m.update(one(dry), 60000, true).state == S::UNKNOWN);
    check("New candidate confirmed", m.update(one(dry), 90000, true).state == S::THIRSTY);
    Serial.printf("\nPassed: %d | Failed: %d\n", passed, failed);
    Serial.println(failed ? "TEST FAILED" : "TEST PASSED");
}

void loop() {
}
