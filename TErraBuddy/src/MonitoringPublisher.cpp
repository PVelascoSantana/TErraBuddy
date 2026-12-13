// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file MonitoringPublisher.cpp
 *  @brief Atomically publishes evaluated monitoring snapshots.
 */

#include "include/MonitoringPublisher.h"

void MonitoringPublisher::publish(const MonitoringSnapshot& next) {
    portENTER_CRITICAL(&mutex);
    const uint32_t sequence = latest.sequence + 1;
    uint8_t seen = latest.seenMask;
    const SensorReading* readings[] = {&next.raw.temperature, &next.raw.airHumidity, &next.raw.soilMoisture,
                                       &next.raw.light};
    for (unsigned i = 0; i < 4; ++i)
        if (readings[i]->valid || readings[i]->timestamp != 0)
            seen |= 1u << i;
    latest = next;
    latest.sequence = sequence;
    latest.seenMask = seen;
    ready = true;
    portEXIT_CRITICAL(&mutex);
}

bool MonitoringPublisher::read(MonitoringSnapshot& out) const {
    portENTER_CRITICAL(&mutex);
    const bool available = ready;

    if (available)
        out = latest;
    portEXIT_CRITICAL(&mutex);

    return available;
}
