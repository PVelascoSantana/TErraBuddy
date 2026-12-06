/**
 * @file RiskEvaluator.cpp
 * @brief Implementation of instantaneous GPSAM risk evaluation.
 *
 * Uses a piecewise linear heuristic to quantify environmental
 * stress on a scale from 0 to 100.
 *
 * This model is an experimental engineering heuristic,
 * not a validated biological damage model.
 */

 #include "include/RiskEvaluator.h"
 #include <math.h>
 
 bool RiskEvaluator::isKnown(const Threshold& threshold) {
     return threshold.confidence != DataConfidence::UNKNOWN
            && isfinite(threshold.value);
 }
 
 RiskLevel RiskEvaluator::classify(uint8_t score) {
 
     // Map numerical scores to severity intervals
     if (score < 20)
         return RiskLevel::OPTIMAL;
 
     if (score < 40)
         return RiskLevel::MILD;
 
     if (score < 60)
         return RiskLevel::MODERATE;
 
     if (score < 80)
         return RiskLevel::SEVERE;
 
     return RiskLevel::CRITICAL;
 }
 
 uint8_t RiskEvaluator::calculateScore(
     float value,
     float optimal,
     float critical
 ) {
     // Requires distinct optimal and critical thresholds
     float distance = fabsf(value - optimal);
     float range = fabsf(critical - optimal);
 
     // GPSAM: R = min(100, 80 * |x - O| / |C - O|)
     // Optimal boundary: 0. Critical boundary: 80.
     float score = 80.0f * distance / range;
 
     // Saturate extreme deviations at the maximum risk score
     if (score >= 100.0f)
         return 100;
 
     return static_cast<uint8_t>(roundf(score));
 }
 
 RiskAssessment RiskEvaluator::evaluate(
     const SensorReading& reading,
     const ParameterLimits& limits
 ) {
     // Default to an unknown and invalid risk assessment
     RiskAssessment result{};
 
     result.type = reading.type;
     result.level = RiskLevel::UNKNOWN;
     result.deviation = Deviation::UNKNOWN;
     result.confidence = DataConfidence::UNKNOWN;
     result.valid = false;
 
     // Reject invalid or non-finite measurements
     if (!reading.valid || !isfinite(reading.value))
         return result;
 
     // Air humidity is excluded from the current risk model
     if (reading.type == SensorType::AIR_HUMIDITY)
         return result;
 
     // Both optimal boundaries must be known and correctly ordered
     if (!isKnown(limits.optimalMin) ||
         !isKnown(limits.optimalMax))
         return result;
 
     if (limits.optimalMin.value > limits.optimalMax.value)
         return result;
 
     float value = reading.value;
 
     Threshold optimal;
     Threshold critical;
 
     // Select the thresholds corresponding to the deviation direction
     if (value < limits.optimalMin.value) {
 
         result.deviation = Deviation::BELOW;
 
         // Light deficiency requires cumulative exposure evaluation
         if (reading.type == SensorType::LIGHT)
             return result;
 
         optimal = limits.optimalMin;
         critical = limits.criticalMin;
 
         // Reject inconsistent or overlapping boundaries
         if (isKnown(critical) &&
             critical.value >= optimal.value)
             return result;
 
     } else if (value > limits.optimalMax.value) {
 
         result.deviation = Deviation::ABOVE;
 
         optimal = limits.optimalMax;
         critical = limits.criticalMax;
 
         // Reject inconsistent or overlapping boundaries
         if (isKnown(critical) &&
             critical.value <= optimal.value)
             return result;
 
     } else {
 
         // Measurements within the optimal interval have zero risk
         result.score = 0;
         result.level = RiskLevel::OPTIMAL;
         result.deviation = Deviation::NONE;
         result.valid = true;
 
         // Confidence depends on both optimal boundaries
         result.confidence =
             limits.optimalMin.confidence ==
                 DataConfidence::DOCUMENTED &&
             limits.optimalMax.confidence ==
                 DataConfidence::DOCUMENTED
             ? DataConfidence::DOCUMENTED
             : DataConfidence::ESTIMATED;
 
         return result;
     }
 
     // A deviation is known, but its severity cannot be quantified
     if (!isKnown(critical))
         return result;
 
     result.score = calculateScore(
         value,
         optimal.value,
         critical.value
     );
 
     result.level = classify(result.score);
 
     // Documented confidence requires both scoring thresholds
     // to be documented
     result.confidence =
         optimal.confidence == DataConfidence::DOCUMENTED &&
         critical.confidence == DataConfidence::DOCUMENTED
         ? DataConfidence::DOCUMENTED
         : DataConfidence::ESTIMATED;
 
     result.valid = true;
 
     return result;
 }