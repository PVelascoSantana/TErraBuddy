/** @file Step06_CombinedRisk.ino
 *  @brief Verifies interaction bonuses and their bounded effect on GPSAM risks.
 *  @details Step 6 checks direction matching, invalid inputs and non-accumulating bonuses.
 */

#include "../../src/include/CombinedRiskEvaluator.h"
#include "../../src/include/RiskEvaluator.h"

int passed = 0, failed = 0;

void check(const char* name, bool ok) {
    Serial.printf("%-40s %s\n", name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

TemporalAssessment sample(SensorType type, uint8_t score, Deviation direction, bool valid = true) {
    TemporalAssessment a{};
    a.instantaneous.type = type;
    a.instantaneous.score = score;
    a.instantaneous.level = valid ? RiskEvaluator::classify(score) : RiskLevel::UNKNOWN;
    a.instantaneous.deviation = direction;
    a.instantaneous.confidence = valid ? DataConfidence::ESTIMATED : DataConfidence::UNKNOWN;
    a.instantaneous.valid = valid;

    return a;
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("=== COMBINED RISK TEST ===");
    auto hot = sample(SensorType::TEMPERATURE, 60, Deviation::ABOVE);
    auto cold = sample(SensorType::TEMPERATURE, 60, Deviation::BELOW);
    auto dry = sample(SensorType::SOIL_MOISTURE, 80, Deviation::BELOW);
    auto wet = sample(SensorType::SOIL_MOISTURE, 80, Deviation::ABOVE);
    auto bright = sample(SensorType::LIGHT, 40, Deviation::ABOVE);
    auto dark = sample(SensorType::LIGHT, 0, Deviation::BELOW, false);
    auto normal = sample(SensorType::TEMPERATURE, 0, Deviation::NONE);
    auto soilOK = sample(SensorType::SOIL_MOISTURE, 0, Deviation::NONE);
    auto lightOK = sample(SensorType::LIGHT, 0, Deviation::NONE);
    auto r = CombinedRiskEvaluator::evaluate(normal, soilOK, lightOK);
    check("All optimal", !r.interactions[0].active && !r.interactions[1].active &&
                             !r.interactions[2].active && r.temperature.score == 0);
    r = CombinedRiskEvaluator::evaluate(hot, dry, lightOK);
    check("Dehydration", r.interactions[0].active && r.temperature.score == 75 && r.soil.score == 95);
    r = CombinedRiskEvaluator::evaluate(hot, soilOK, bright);
    check("Heat and light", r.interactions[1].active && r.temperature.score == 70 && r.light.score == 50);
    r = CombinedRiskEvaluator::evaluate(cold, wet, lightOK);
    check("Cold and wet soil", r.interactions[2].active && r.temperature.score == 75 && r.soil.score == 95);
    r = CombinedRiskEvaluator::evaluate(hot, dry, bright);
    check("Multiple rules: maximum bonus", r.interactions[0].active && r.interactions[1].active &&
                                               r.temperature.bonus == 15 && r.temperature.score == 75 &&
                                               r.light.score == 50);
    r = CombinedRiskEvaluator::evaluate(hot, wet, lightOK);
    check("Wrong directions", !r.interactions[0].active && !r.interactions[2].active && r.soil.score == 80);
    r = CombinedRiskEvaluator::evaluate(hot, sample(SensorType::SOIL_MOISTURE, 19, Deviation::BELOW),
                                        lightOK);
    check("Below activation threshold", !r.interactions[0].active && r.temperature.score == 60);
    r = CombinedRiskEvaluator::evaluate(hot, sample(SensorType::SOIL_MOISTURE, 20, Deviation::BELOW),
                                        lightOK);
    check("Exact activation threshold", r.interactions[0].active && r.temperature.score == 65);
    r = CombinedRiskEvaluator::evaluate(hot, sample(SensorType::SOIL_MOISTURE, 100, Deviation::BELOW, false),
                                        dark);
    check("Invalid input and darkness", !r.soil.valid && !r.light.valid && !r.interactions[0].active &&
                                            !r.interactions[1].active && r.temperature.score == 60);
    r = CombinedRiskEvaluator::evaluate(sample(SensorType::TEMPERATURE, 100, Deviation::ABOVE),
                                        sample(SensorType::SOIL_MOISTURE, 90, Deviation::BELOW), lightOK);
    check("Bonus and score saturation",
          r.temperature.bonus == 20 && r.temperature.score == 100 && r.soil.score == 100);
    dry.attentionDue = true;
    dry.persistenceKnown = true;
    dry.persistenceRatio = 2.0f;
    r = CombinedRiskEvaluator::evaluate(hot, dry, lightOK);
    check("Original risk and persistence preserved",
          r.soil.individual.instantaneous.score == 80 && r.soil.individual.attentionDue &&
              r.soil.individual.persistenceRatio == 2.0f &&
              r.interactions[0].confidence == DataConfidence::ESTIMATED);
    r = CombinedRiskEvaluator::evaluate(hot, soilOK, lightOK);
    check("Recovery removes bonus", !r.interactions[0].active && r.temperature.score == 60);
    Serial.printf("\nPassed: %d | Failed: %d\n", passed, failed);
    Serial.println(failed == 0 ? "TEST PASSED" : "TEST FAILED");
}

void loop() {
}
