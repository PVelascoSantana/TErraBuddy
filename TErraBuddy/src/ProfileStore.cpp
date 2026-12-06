/**
 * @file ProfileStore.cpp
 * @brief JSON deserialisation and botanical profile validation.
 *
 * Loads versioned botanical profiles from LittleFS into RAM,
 * preserving unknown thresholds and validating their structure.
 */

 #include "include/ProfileStore.h"
 #include <LittleFS.h>
 #include <ArduinoJson.h>
 #include <math.h>
 #include <string.h>
 
 // Internal deserialisation and validation helpers
 namespace {
 
 const char* keys[] = {
     "critical_min", "optimal_min", "optimal_max", "critical_max"
 };
 
 /** @brief Maps JSON confidence codes to the internal confidence model. */
 bool confidence(JsonVariantConst v, DataConfidence& out) {
     const char* c = v.as<const char*>();
 
     if (!c) return false;
 
     if (!strcmp(c,"A")) out = DataConfidence::DOCUMENTED;
     // Medium and low confidence share the same internal representation
     else if (!strcmp(c,"M") || !strcmp(c,"B")) out = DataConfidence::ESTIMATED;
     else if (!strcmp(c,"ND")) out = DataConfidence::UNKNOWN;
     else return false;
 
     return true;
 }
 
 /** @brief Parses a threshold and validates its numerical range. */
 bool readThreshold(JsonVariantConst v, Threshold& out, float min, float max) {
     if (!v.is<JsonObjectConst>() || !v.as<JsonObjectConst>().containsKey("value") ||
         !confidence(v["confidence"], out.confidence)) return false;
 
     JsonVariantConst value = v["value"];
 
     // Unknown thresholds must be null and are represented as NAN
     if (out.confidence == DataConfidence::UNKNOWN) {
         out.value = NAN;
         return value.isNull();
     }
 
     if (!value.is<float>()) return false;
 
     out.value = value.as<float>();
 
     return isfinite(out.value) && out.value >= min && out.value <= max;
 }
 
 /** @brief Parses four environmental limits and validates their ordering. */
 bool readLimits(JsonVariantConst v, ParameterLimits& out, float min, float max) {
     Threshold* fields[] = {
         &out.criticalMin, &out.optimalMin,
         &out.optimalMax, &out.criticalMax
     };
 
     float previous = -INFINITY;
 
     for (size_t i=0; i<4; ++i) {
         if (!readThreshold(v[keys[i]], *fields[i], min, max)) return false;
 
         // Only known thresholds participate in ordering validation
         if (fields[i]->confidence != DataConfidence::UNKNOWN) {
             if (fields[i]->value < previous) return false;
             previous = fields[i]->value;
         }
     }
 
     return true;
 }
 
 /** @brief Parses a persistence duration and converts it to seconds. */
 bool readDuration(JsonVariantConst v, ProfileDuration& out, uint32_t multiplier=1) {
     if (!v.is<JsonObjectConst>() || !v.as<JsonObjectConst>().containsKey("value") ||
         !confidence(v["confidence"], out.confidence)) return false;
 
     auto value = v["value"];
 
     out.known = out.confidence != DataConfidence::UNKNOWN;
     out.seconds = 0;
 
     // Unknown durations are represented by zero and known=false
     if (!out.known) return value.isNull();
 
     if (!value.is<uint32_t>()) return false;
 
     uint32_t n = value.as<uint32_t>();
 
     // Reject zero durations and prevent integer overflow
     if (!n || n > UINT32_MAX / multiplier) return false;
 
     out.seconds = n * multiplier;
 
     return true;
 }
 
 /** @brief Loads the persistence duration for each environmental limit. */
 bool readTimes(JsonVariantConst v, PersistenceLimits& out) {
     ProfileDuration* fields[] = {
         &out.criticalMin, &out.optimalMin,
         &out.optimalMax, &out.criticalMax
     };
 
     for (size_t i=0; i<4; ++i)
         if (!readDuration(v[keys[i]], *fields[i])) return false;
 
     return true;
 }
 
 /** @brief Copies a non-empty JSON string into a fixed-size buffer. */
 template<size_t N> bool copyText(JsonVariantConst v, char (&out)[N]) {
     const char* s = v.as<const char*>();
 
     // Reserve space for the null terminator
     if (!s || !*s || strlen(s) >= N) return false;
 
     memcpy(out, s, strlen(s)+1);
 
     return true;
 }
 
 }
 
 bool ProfileStore::begin() {
     return LittleFS.begin(false);
 }
 
 bool ProfileStore::load(const char* slug, BotanicalProfile& out) {
 
     // Validate slug length and allowed characters
     if (!slug || !*slug || strlen(slug)>=48) return false;
 
     for (const char* p=slug; *p; ++p)
         if (!((*p>='a' && *p<='z') || (*p>='0' && *p<='9') || *p=='_'))
             return false;
 
     // Open the requested profile and enforce a 16 KiB file size limit
     String path = String("/plants/") + slug + ".json";
 
     File file = LittleFS.open(path, "r");
 
     if (!file || file.size()>16384) return false;
 
     // Deserialise JSON and validate the supported schema version
     JsonDocument doc;
     auto error = deserializeJson(doc, file);
 
     file.close();
 
     if (error || !doc["schema_version"].is<int>() ||
         doc["schema_version"].as<int>()!=1) return false;
 
     // Build a temporary profile to avoid partial updates on failure
     BotanicalProfile tmp{};
 
     // Validate identifiers and botanical metadata
     if (!doc["id"].is<uint16_t>() || !doc["id"].as<uint16_t>() ||
         !copyText(doc["slug"],tmp.slug) || strcmp(tmp.slug,slug) ||
         !copyText(doc["name"],tmp.plant.name) ||
         !copyText(doc["scientific_name"],tmp.scientificName) ||
         !doc["provisional"].is<bool>()) return false;
 
     tmp.plant.id = doc["id"].as<uint16_t>();
     tmp.provisional = doc["provisional"].as<bool>();
 
     // Load environmental thresholds using parameter-specific ranges
     if (!readLimits(doc["temperature"],tmp.plant.temperature,-INFINITY,INFINITY) ||
         !readLimits(doc["soil_moisture"],tmp.plant.soilMoisture,0,100) ||
         !readLimits(doc["light"],tmp.plant.light,0,INFINITY) ||
         !readLimits(doc["daily_light"],tmp.dailyLight,0,INFINITY)) return false;
 
     // Populate the daily light limits of the core plant profile
     tmp.plant.dailyLightMin = tmp.dailyLight.optimalMin;
     tmp.plant.dailyLightMax = tmp.dailyLight.optimalMax;
 
     // Load persistence limits and convert daily light durations to seconds
     auto times = doc["persistence"];
 
     if (!readTimes(times["temperature"],tmp.temperatureTime) ||
         !readTimes(times["soil_moisture"],tmp.soilTime) ||
         !readTimes(times["light"],tmp.lightTime) ||
         !readDuration(times["daily_light"]["below_optimal_days"],tmp.dailyLightBelow,86400) ||
         !readDuration(times["daily_light"]["above_optimal_days"],tmp.dailyLightAbove,86400))
         return false;
 
     // Publish the profile only after successful validation
     out = tmp;
 
     return true;
 }