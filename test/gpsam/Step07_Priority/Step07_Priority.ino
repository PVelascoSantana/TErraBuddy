/** @file Step07_Priority.ino
 *  @brief Checks deterministic ordering of current environmental conditions.
 *  @details Step 7 covers urgency, persistence, trends and unscored daily light.
 */

#include "../../src/include/PriorityManager.h"
#include "../../src/include/RiskEvaluator.h"
#include <math.h>

int passed = 0, failed = 0;

void check(const char* name, bool ok) {
    Serial.printf("%-42s %s\n", name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

TemporalAssessment sample(SensorType type, uint8_t score, Deviation d, uint32_t tolerance = 0,
                          uint64_t exposure = 0, float trend = NAN, bool valid = true) {
    TemporalAssessment a{};
    a.instantaneous.type = type;
    a.instantaneous.score = score;
    a.instantaneous.level = valid ? RiskEvaluator::classify(score) : RiskLevel::UNKNOWN;
    a.instantaneous.deviation = d;
    a.instantaneous.valid = valid;
    a.instantaneous.confidence = valid ? DataConfidence::ESTIMATED : DataConfidence::UNKNOWN;
    a.persistenceKnown = tolerance != 0;
    a.toleranceSeconds = tolerance;
    a.exposureSeconds = exposure;
    a.persistenceRatio = tolerance ? float(exposure) / tolerance : NAN;
    a.toleranceConfidence = tolerance ? DataConfidence::ESTIMATED : DataConfidence::UNKNOWN;
    a.attentionDue = tolerance && exposure >= tolerance;
    a.trendPerHour = trend;

    return a;
}

using ST = SensorType;
using D = Deviation;

PriorityAssessment rank(const TemporalAssessment& t, const TemporalAssessment& s, const TemporalAssessment& l,
                        const TemporalAssessment* daily = nullptr) {
    return PriorityManager::evaluate(CombinedRiskEvaluator::evaluate(t, s, l), daily);
}

bool first(const PriorityAssessment& p, SensorType type) {
    return p.hasDominant() && p.ranked[0].type == type;
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("=== PRIORITY MANAGER TEST ===");
    auto t = sample(ST::TEMPERATURE, 0, D::NONE);
    auto s = sample(ST::SOIL_MOISTURE, 0, D::NONE);
    auto l = sample(ST::LIGHT, 0, D::NONE);
    auto dark = sample(ST::LIGHT, 0, D::BELOW, 0, 0, NAN, false);
    check("All optimal: no dominant", !rank(t, s, l).hasDominant());
    check("Dry soil beats mild excess light",
          first(rank(t, sample(ST::SOIL_MOISTURE, 85, D::BELOW), sample(ST::LIGHT, 25, D::ABOVE)),
                ST::SOIL_MOISTURE));
    check("Critical cold beats persistent mild dryness",
          first(rank(sample(ST::TEMPERATURE, 90, D::BELOW), sample(ST::SOIL_MOISTURE, 25, D::BELOW, 100, 200),
                     l),
                ST::TEMPERATURE));
    auto p = rank(sample(ST::TEMPERATURE, 60, D::ABOVE), sample(ST::SOIL_MOISTURE, 80, D::BELOW),
                  sample(ST::LIGHT, 40, D::ABOVE));
    check("Adjusted score and complete ordering", p.count == 3 && p.ranked[0].risk.score == 95 &&
                                                      p.ranked[1].risk.score == 75 &&
                                                      p.ranked[2].risk.score == 50);
    check("Overdue wins equal severity", first(rank(sample(ST::TEMPERATURE, 40, D::BELOW, 120, 120),
                                                    sample(ST::SOIL_MOISTURE, 40, D::BELOW, 120, 30), l),
                                               ST::TEMPERATURE));
    check("Less time remaining wins", first(rank(sample(ST::TEMPERATURE, 40, D::BELOW, 120, 110),
                                                 sample(ST::SOIL_MOISTURE, 40, D::BELOW, 120, 90), l),
                                            ST::TEMPERATURE));
    check("Shorter tolerance breaks urgency tie",
          first(rank(sample(ST::TEMPERATURE, 40, D::BELOW, 120, 100),
                     sample(ST::SOIL_MOISTURE, 40, D::BELOW, 300, 280), l),
                ST::TEMPERATURE));
    check("Higher persistence breaks overdue tie",
          first(rank(sample(ST::TEMPERATURE, 40, D::BELOW, 120, 360),
                     sample(ST::SOIL_MOISTURE, 40, D::BELOW, 120, 240), l),
                ST::TEMPERATURE));
    check("Worsening trend breaks tie", first(rank(sample(ST::TEMPERATURE, 40, D::BELOW, 120, 30, -1),
                                                   sample(ST::SOIL_MOISTURE, 40, D::BELOW, 120, 30, 1), l),
                                              ST::TEMPERATURE));
    check("Soil wins exact tie",
          first(rank(sample(ST::TEMPERATURE, 40, D::BELOW), sample(ST::SOIL_MOISTURE, 40, D::BELOW), l),
                ST::SOIL_MOISTURE));
    check("Darkness and invalid input excluded",
          !rank(sample(ST::TEMPERATURE, 100, D::BELOW, 0, 0, NAN, false), s, dark).hasDominant());
    auto daily = sample(ST::LIGHT, 0, D::BELOW, 259200, 259200, NAN, false);
    p = rank(t, s, dark, &daily);
    check("Persistent daily deficit without score",
          p.count == 1 && p.ranked[0].source == PrioritySource::DAILY_LIGHT && !p.ranked[0].risk.valid);
    check("Critical risk precedes unknown daily risk",
          first(rank(sample(ST::TEMPERATURE, 80, D::BELOW), s, dark, &daily), ST::TEMPERATURE));
    check("Unknown overdue precedes tiny deviation",
          first(rank(sample(ST::TEMPERATURE, 5, D::BELOW), s, dark, &daily), ST::LIGHT));
    auto pending = sample(ST::LIGHT, 0, D::BELOW, 259200, 86400, NAN, false);
    check("Daily deficit not yet due excluded", !rank(t, s, dark, &pending).hasDominant());
    check("Unknown soil risk with known persistence",
          first(rank(t, sample(ST::SOIL_MOISTURE, 0, D::BELOW, 100, 100, NAN, false), l), ST::SOIL_MOISTURE));
    p = rank(t, s, sample(ST::LIGHT, 60, D::ABOVE), &daily);
    check("Daily and instant light remain distinct",
          p.count == 2 && p.ranked[0].source == PrioritySource::INSTANTANEOUS &&
              p.ranked[1].source == PrioritySource::DAILY_LIGHT);
    check("Known timing precedes unknown on tie", first(rank(sample(ST::TEMPERATURE, 40, D::BELOW, 120, 30),
                                                             sample(ST::SOIL_MOISTURE, 40, D::BELOW), l),
                                                        ST::TEMPERATURE));
    Serial.printf("\nPassed: %d | Failed: %d\n", passed, failed);
    Serial.println(failed ? "TEST FAILED" : "TEST PASSED");
}

void loop() {
}
