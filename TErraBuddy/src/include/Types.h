/**
 * @file Types.h
 * @brief Core data types for the TErraBuddy backend.
 *
 * Defines hardware-independent data structures for sensor readings,
 * plant profiles, historical statistics, GPSAM risk assessments
 * and global plant states.
 */

 #pragma once

 #include <stdint.h>
 #include <stddef.h>
 
 constexpr size_t SENSOR_COUNT = 4;  ///< Monitored parameters.
 constexpr size_t RISK_COUNT = 3;    ///< Parameters evaluated by GPSAM.
 
 // Enumerations
 
 /** @brief Identifies monitored environmental parameters. */
 enum class SensorType : uint8_t {
     TEMPERATURE,
     AIR_HUMIDITY,
     SOIL_MOISTURE,
     LIGHT
 };
 
 /** @brief Classifies the severity of environmental stress. */
 enum class RiskLevel : uint8_t {
     OPTIMAL,
     MILD,
     MODERATE,
     SEVERE,
     CRITICAL,
     UNKNOWN
 };
 
 /** @brief Indicates the direction of deviation from optimal limits. */
 enum class Deviation : uint8_t {
     BELOW,
     NONE,
     ABOVE,
     UNKNOWN
 };
 
 /** @brief Represents the overall plant state. */
 enum class PlantState : uint8_t {
     HAPPY,
     THIRSTY,
     OVERWATERED,
     HOT,
     COLD,
     LOW_LIGHT,
     EXCESS_LIGHT,
     SLEEPING,
     UNKNOWN
 };
 
 /** @brief Indicates confidence in threshold or assessment data. */
 enum class DataConfidence : uint8_t {
     UNKNOWN,
     ESTIMATED,
     DOCUMENTED
 };
 
 // Sensor readings
 
 /** @brief Single sensor measurement with validity information. */
 struct SensorReading {
     SensorType type;
     float value;
     uint32_t timestamp;
     bool valid;
 };
 
 /** @brief Collection of the four monitored sensor readings. */
 struct SensorSnapshot {
     SensorReading temperature;
     SensorReading airHumidity;
     SensorReading soilMoisture;
     SensorReading light;
 };
 
 // Botanical profiles
 
 /** @brief Environmental threshold and its confidence level. */
 struct Threshold {
     float value;
     DataConfidence confidence;
 };
 
 /** @brief Optimal and critical boundaries for a parameter. */
 struct ParameterLimits {
     Threshold criticalMin;
     Threshold optimalMin;
     Threshold optimalMax;
     Threshold criticalMax;
 };
 
 /** @brief Species-specific environmental requirements. */
 struct PlantProfile {
     uint16_t id;
     char name[48];
 
     ParameterLimits temperature;
     ParameterLimits soilMoisture;
     ParameterLimits light;
 
     Threshold dailyLightMin;
     Threshold dailyLightMax;
 };
 
 // Historical data
 
 /** @brief Historical statistics and exposure times for a parameter. */
 struct ParameterHistory {
     SensorType type;
 
     float average;
     float minimum;
     float maximum;
     float trend;
 
     // Exposure duration outside optimal and critical limits (seconds).
     uint32_t belowOptimalSeconds;
     uint32_t aboveOptimalSeconds;
     uint32_t belowCriticalSeconds;
     uint32_t aboveCriticalSeconds;
 
     bool valid;
 };
 
 /** @brief Accumulated daily light exposure. */
 struct DailyLightExposure {
     float luxHours;             ///< Light exposure in lux-hours.
     uint32_t measuredSeconds;   ///< Total measurement duration.
     bool valid;
 };
 
 // GPSAM risk assessment
 
 /** @brief Individual environmental stress assessment. */
 struct RiskAssessment {
     SensorType type;
 
     uint8_t score;  ///< Stress score (0-100).
     RiskLevel level;
     Deviation deviation;
 
     uint8_t urgency;      ///< Urgency score (0-100).
     uint8_t damageSpeed;  ///< Damage speed score (0-100).
 
     uint32_t exposureSeconds;
 
     float trend;
     DataConfidence confidence;
 
     bool valid;
 };
 
 // Global plant status
 
 /** @brief Overall plant state and individual risk assessments. */
 struct PlantStatus {
     PlantState state;
 
     RiskAssessment risks[RISK_COUNT];
     RiskAssessment dominantRisk;  ///< Highest-priority risk.
 
     uint32_t lastUpdate;
     bool isNight;
     bool valid;
 };