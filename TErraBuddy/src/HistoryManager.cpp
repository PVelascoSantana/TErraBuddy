/**
 * @file HistoryManager.cpp
 * @brief Historical statistics and temporal exposure tracking.
 *
 * Implements circular buffers, continuous threshold exposure,
 * endpoint-based trends and trapezoidal light integration.
 */

 #include "include/HistoryManager.h"
 #include <math.h>
 #include <stdint.h>
 
 namespace {
 
 /** @brief Checks whether a botanical threshold is known and finite. */
 bool known(const Threshold& t) {
     return t.confidence != DataConfidence::UNKNOWN && isfinite(t.value);
 }
 
 /** @brief Validates measurements before historical processing. */
 bool usable(const SensorReading& r) {
     return r.valid && isfinite(r.value) &&
         (r.type != SensorType::LIGHT || r.value >= 0) &&
         (r.type != SensorType::SOIL_MOISTURE || (r.value >= 0 && r.value <= 100));
 }
 
 /** @brief Encodes active threshold violations as a four-bit mask. */
 uint8_t mask(const SensorReading& r, const ParameterLimits& l) {
     if (!usable(r)) return 0;
 
     uint8_t m = 0;
 
     // Optimal boundaries are exclusive; critical boundaries are inclusive
     if (known(l.optimalMin) && r.value < l.optimalMin.value) m |= 1;
     if (known(l.optimalMax) && r.value > l.optimalMax.value) m |= 2;
     if (known(l.criticalMin) && r.value <= l.criticalMin.value) m |= 4;
     if (known(l.criticalMax) && r.value >= l.criticalMax.value) m |= 8;
 
     return m;
 }
 
 /** @brief Converts milliseconds to seconds with uint32_t saturation. */
 uint32_t seconds(uint64_t ms) {
     uint64_t s = ms / 1000;
 
     return s > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>(s);
 }
 
 }
 
 int HistoryManager::index(SensorType t) {
     switch (t) {
         case SensorType::TEMPERATURE: return 0;
         case SensorType::SOIL_MOISTURE: return 1;
         case SensorType::LIGHT: return 2;
         default: return -1;
     }
 }
 
 void HistoryManager::reset() {
     for (auto& t : tracks) t = Track{};
 }
 
 bool HistoryManager::update(const SensorReading& r, const ParameterLimits& l,
                             uint32_t maxGapMs) {
     int i = index(r.type);
 
     if (i < 0) return false;
 
     Track& t = tracks[i];
 
     // Unsigned subtraction supports millisecond counter rollover
     uint32_t dt = r.timestamp - t.previous.timestamp;
 
     // Reject duplicate and non-forward timestamps
     if (t.seen && (dt == 0 || dt >= 0x80000000UL)) return false;
 
     // Exposure requires consecutive valid measurements within the gap limit
     bool continuous = t.seen && dt <= maxGapMs && usable(t.previous) && usable(r);
 
     uint8_t m = mask(r, l);
 
     // Accumulate exposure only when both interval endpoints violate
     // the same threshold
     for (unsigned j = 0; j < 4; ++j) {
         uint8_t bit = 1u << j;
 
         if (continuous && (m & bit) && (t.previousMask & bit))
             t.durationMs[j] += dt;
         else t.durationMs[j] = 0;
     }
 
     // Invalid readings and excessive gaps interrupt historical continuity
     if (!continuous) t.next = t.count = 0;
 
     // Insert valid measurements into the circular buffer
     if (usable(r)) {
         t.samples[t.next] = r;
         t.next = (t.next + 1) % CAPACITY;
 
         if (t.count < CAPACITY) ++t.count;
     }
 
     t.previous = r;
     t.previousMask = m;
     t.seen = true;
 
     return true;
 }
 
 ParameterHistory HistoryManager::get(SensorType type) const {
 
     // Initialise unavailable statistics as NAN
     ParameterHistory h{};
     h.type = type;
     h.average = h.minimum = h.maximum = h.trend = NAN;
 
     int i = index(type);
 
     if (i < 0) return h;
 
     const Track& t = tracks[i];
 
     if (!t.count) return h;
 
     // Locate the oldest measurement in the circular buffer
     size_t first = (t.next + CAPACITY - t.count) % CAPACITY;
 
     float sum = 0;
     h.minimum = h.maximum = t.samples[first].value;
 
     // Calculate statistics over the current historical window
     for (size_t j = 0; j < t.count; ++j) {
         float v = t.samples[(first + j) % CAPACITY].value;
 
         sum += v;
 
         if (v < h.minimum) h.minimum = v;
         if (v > h.maximum) h.maximum = v;
     }
 
     h.average = sum / t.count;
 
     // Calculate net variation between the oldest and newest samples
     const auto& a = t.samples[first];
     const auto& b = t.samples[(t.next + CAPACITY - 1) % CAPACITY];
 
     uint32_t dt = b.timestamp - a.timestamp;
 
     // Trend = measurement difference / elapsed hours
     if (t.count >= 2 && dt)
         h.trend = (b.value - a.value) * 3600000.0f / dt;
 
     // Export continuous exposure durations in seconds
     h.belowOptimalSeconds = seconds(t.durationMs[0]);
     h.aboveOptimalSeconds = seconds(t.durationMs[1]);
     h.belowCriticalSeconds = seconds(t.durationMs[2]);
     h.aboveCriticalSeconds = seconds(t.durationMs[3]);
 
     h.valid = true;
 
     return h;
 }
 
 bool HistoryManager::trendKnown(SensorType type) const {
     return isfinite(get(type).trend);
 }
 
 // Daily light integration
 
 void DailyLightTracker::reset() {
     *this = DailyLightTracker{};
 }
 
 void DailyLightTracker::beginDay(uint32_t boundaryMs) {
 
     // An abandoned or non-consecutive day breaks persistence evidence
     if (active || (finished && boundaryMs != lastBoundary))
         belowDays = aboveDays = 0;
 
     active = true;
     seen = false;
     start = boundaryMs;
 
     coveredMs = 0;
     luxHours = 0;
 }
 
 bool DailyLightTracker::update(const SensorReading& r, uint32_t maxGapMs) {
 
     // Accept only light measurements within the active 24-hour period
     if (!active || r.type != SensorType::LIGHT ||
         r.timestamp - start > 86400000UL) return false;
 
     uint32_t dt = r.timestamp - previous.timestamp;
 
     if (seen && (dt == 0 || dt >= 0x80000000UL)) return false;
 
     // Integrate valid consecutive measurements using the trapezoidal rule
     // Convert lux-milliseconds to lux-hours
     if (seen && dt <= maxGapMs && usable(previous) && usable(r)) {
         luxHours += (static_cast<double>(previous.value) + r.value)
                     * 0.5 * dt / 3600000.0;
 
         coveredMs += dt;
     }
 
     previous = r;
     seen = true;
 
     return true;
 }
 
 DailyLightResult DailyLightTracker::finishDay(uint32_t boundaryMs,
                                               const ParameterLimits& l) {
     DailyLightResult d{};
     d.deviation = Deviation::UNKNOWN;
 
     if (!active) return d;
 
     active = false;
     finished = true;
     lastBoundary = boundaryMs;
 
     d.luxHours = static_cast<float>(luxHours);
     d.measuredSeconds = coveredMs / 1000;
 
     // Require complete 24-hour coverage and known optimal daily limits
     d.valid = boundaryMs - start == 86400000UL &&
               coveredMs == 86400000UL &&
               known(l.optimalMin) && known(l.optimalMax) &&
               l.optimalMin.value <= l.optimalMax.value;
 
     // Incomplete days interrupt consecutive-day evidence
     if (!d.valid) belowDays = aboveDays = 0;
 
     else if (luxHours < l.optimalMin.value) {
 
         // Saturate counters to prevent integer overflow
         if (belowDays < UINT32_MAX) ++belowDays;
 
         aboveDays = 0;
         d.deviation = Deviation::BELOW;
 
     } else if (luxHours > l.optimalMax.value) {
 
         if (aboveDays < UINT32_MAX) ++aboveDays;
 
         belowDays = 0;
         d.deviation = Deviation::ABOVE;
 
     } else {
 
         // An optimal day resets both persistence counters
         belowDays = aboveDays = 0;
         d.deviation = Deviation::NONE;
     }
 
     d.belowDays = belowDays;
     d.aboveDays = aboveDays;
 
     return d;
 }