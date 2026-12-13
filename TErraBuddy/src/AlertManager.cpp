// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file AlertManager.cpp
 * @brief Environmental alert lifecycle implementation.
 *
 * Supports independent activation, escalation, reminders, recovery and restoration.
 */

#include "include/AlertManager.h"

void AlertManager::reset() {
    for (auto& t : tracks) t = Track{};
}

AlertStatus AlertManager::get(AlertCondition condition) const {
    const unsigned i = static_cast<unsigned>(condition);
    return i < 7 ? tracks[i].status : AlertStatus{};
}

void AlertManager::process(AlertBatch& out, AlertCondition condition,
    const TemporalAssessment* a, SensorType expected, Deviation direction,
    bool scoreKnown, uint8_t score, uint32_t now) {
    auto& t = tracks[static_cast<unsigned>(condition)];
    auto& s = t.status;

    // Deviation availability is independent of numerical severity.
    const bool known = a && a->instantaneous.type == expected &&
        (a->instantaneous.deviation == Deviation::NONE ||
         a->instantaneous.deviation == Deviation::BELOW ||
         a->instantaneous.deviation == Deviation::ABOVE);

    const bool matches = known && a->instantaneous.deviation == direction;
    scoreKnown = matches && scoreKnown && score <= 100;
    s.dataKnown = known;
    s.scoreKnown = scoreKnown;
    s.score = scoreKnown ? score : 0;

    // Missing data interrupts recovery but preserves active alerts.
    if (!known) { s.recovering = false; return; }

    // Require a known, exhausted temporal tolerance.
    const bool due = matches && a->persistenceKnown && a->attentionDue &&
        a->toleranceSeconds > 0 && a->exposureSeconds >= a->toleranceSeconds &&
        a->toleranceConfidence != DataConfidence::UNKNOWN;
    const bool trigger = matches && (due || (scoreKnown && score >= 80));

    // Confirm recovery only with known deviation information.
    const bool recovered = !matches || (scoreKnown && score <= RECOVERY_SCORE && !due);
    const uint8_t band = scoreKnown ? 1 + score / 20 - (score == 100 ? 1 : 0) : 0;
    
    auto emit = [&](AlertEventType type) {
        out.events[out.count++] = {condition, type, s.scoreKnown, s.score, now};
        t.lastNotice = now;
    };

    if (!s.active) {
        if (trigger) {
            s.active = true; s.sinceMs = now;
            t.highestNotifiedBand = band;
            emit(AlertEventType::OPENED);
        }
        return;
    }

    // Require continuous recovery eligibility before resolution.
    if (recovered) {
        if (!s.recovering) { s.recovering = true; t.recoverySince = now; }
        else if (uint32_t(now - t.recoverySince) >= RECOVERY_MS) {
            emit(AlertEventType::RESOLVED);
            s.active = false; s.recovering = false; t.highestNotifiedBand = 0;
        }
        return;
    }

    s.recovering = false;

    // An unquantified, non-overdue deviation cannot confirm escalation or reminder.
    if (!scoreKnown && !due) return;

    // Escalation takes precedence over periodic reminders.
    if (band > t.highestNotifiedBand && band >= 2) {
        t.highestNotifiedBand = band;
        emit(AlertEventType::ESCALATED);
    } else if (uint32_t(now - t.lastNotice) >= REMINDER_MS) {
        emit(AlertEventType::REMINDER);
    }
}

AlertBatch AlertManager::update(const CombinedAssessment& c, uint32_t now,
                               const TemporalAssessment* daily) {
    AlertBatch out{};
    process(out, AlertCondition::COLD, &c.temperature.individual, SensorType::TEMPERATURE,
            Deviation::BELOW, c.temperature.valid, c.temperature.score, now);
    process(out, AlertCondition::HOT, &c.temperature.individual, SensorType::TEMPERATURE,
            Deviation::ABOVE, c.temperature.valid, c.temperature.score, now);
    process(out, AlertCondition::DRY_SOIL, &c.soil.individual, SensorType::SOIL_MOISTURE,
            Deviation::BELOW, c.soil.valid, c.soil.score, now);
    process(out, AlertCondition::WET_SOIL, &c.soil.individual, SensorType::SOIL_MOISTURE,
            Deviation::ABOVE, c.soil.valid, c.soil.score, now);
    process(out, AlertCondition::EXCESS_LIGHT, &c.light.individual, SensorType::LIGHT,
            Deviation::ABOVE, c.light.valid, c.light.score, now);
    const bool dailyKnown = daily && daily->instantaneous.valid &&
        daily->instantaneous.confidence != DataConfidence::UNKNOWN;
    const uint8_t dailyScore = dailyKnown ? daily->instantaneous.score : 0;
    process(out, AlertCondition::DAILY_LOW_LIGHT, daily, SensorType::LIGHT,
            Deviation::BELOW, dailyKnown, dailyScore, now);
    process(out, AlertCondition::DAILY_EXCESS_LIGHT, daily, SensorType::LIGHT,
            Deviation::ABOVE, dailyKnown, dailyScore, now);
    return out;
}

// Four bits per condition: zero=inactive, 1..6=active (band + 1).
uint32_t AlertManager::checkpoint() const {
    uint32_t packed = 0;
    for (unsigned i=0; i<7; ++i)
        if (tracks[i].status.active)
            packed |= uint32_t(tracks[i].highestNotifiedBand + 1) << (4*i);
    return packed;
}

bool AlertManager::restore(uint32_t packed, uint32_t nowMs) {
    // Validate all packed fields before modifying current state.
    if (packed >> 28) return false;
    
    for (unsigned i=0; i<7; ++i)
        if (((packed >> (4*i)) & 15u) > 6) return false;
    
    reset();
    
    for (unsigned i=0; i<7; ++i) {
        unsigned n = (packed >> (4*i)) & 15u;
        if (!n) continue;
        auto& t = tracks[i];
        // Restore the active condition; reboot restarts timing.
        t.status.active = true;
        t.status.sinceMs = nowMs;
        t.lastNotice = nowMs;
        t.highestNotifiedBand = n-1;
    }
    
    return true;
}
