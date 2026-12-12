#pragma once
#include <stdint.h>

// Expressive night detection; does not alter GPSAM assessments.
class NightDetector {
public:
    bool update(bool valid, float lux, uint32_t sampleMs,
                uint32_t nowMs, uint64_t utcMs, const char* zoneRule = nullptr);
    void reset();

private:
    enum class Candidate : uint8_t { NONE, ENTER, EXIT };
    bool night = false;
    bool seen = false;
    uint32_t lastSample = 0;
    uint32_t lastNow = 0;
    uint64_t lastUtc = 0;
    uint32_t since = 0;
    Candidate candidate = Candidate::NONE;
};
