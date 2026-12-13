// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file SessionContext.cpp
 *  @brief Volatile profile metadata and bounded command mailbox.
 */

#include "include/SessionContext.h"
#include <string.h>
#include <math.h>
#include <stdio.h>

bool ContextMailbox::begin() {
    if (!mutex)
        mutex = xSemaphoreCreateMutex();
    return mutex != nullptr;
}

const char* ContextMailbox::submit(const ContextCommand& command) {
    if (!mutex)
        return "COMMAND_UNAVAILABLE";
    
    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(20)) != pdTRUE)
        return "COMMAND_BUSY";
    
        const char* error = nullptr;

    if (!strcmp(command.id, operation.id))
        error = "REQUEST_ID_REUSED";
    else if (operation.status == ContextOperation::Queued || operation.status == ContextOperation::Running)
        error = "COMMAND_BUSY";
    else {
        pending = command;
        operation = ContextOperation{};
        strcpy(operation.id, command.id);
        operation.status = ContextOperation::Queued;
    }

    xSemaphoreGive(mutex);

    return error;
}

bool ContextMailbox::take(ContextCommand& command) {
    if (!mutex)
        return false;
    
    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(20)) != pdTRUE)
        return false;
    
        const bool ready = operation.status == ContextOperation::Queued;

    if (ready) {
        command = pending;
        operation.status = ContextOperation::Running;
    }

    xSemaphoreGive(mutex);

    return ready;
}

void ContextMailbox::finish(const char* error, uint32_t generation, uint32_t revision, bool noop) {
    if (!mutex || xSemaphoreTake(mutex, portMAX_DELAY) != pdTRUE)
        return;
    
    operation.error = error;
    operation.status = error ? ContextOperation::Failed : ContextOperation::Succeeded;
    operation.generation = generation;
    operation.revision = revision;
    operation.noop = noop;
    xSemaphoreGive(mutex);
}

ContextOperation ContextMailbox::result() const {
    if (!mutex || xSemaphoreTake(mutex, pdMS_TO_TICKS(20)) != pdTRUE)
        return ContextOperation{};
    
    ContextOperation copy = operation;
    xSemaphoreGive(mutex);

    return copy;
}

bool SessionContext::begin(uint32_t id, const BotanicalProfile& profile, uint32_t fingerprint,
                           const char* definition) {
    if (!definitionMutex)
        definitionMutex = xSemaphoreCreateMutex();
    
    if (!definitionMutex || !definition || strlen(definition) >= sizeof(canonical))
        return false;
    
    boot = id;
    generation = 1;
    revision = 0;
    hash = fingerprint;
    activatedMs = 0;
    checkpointAllowed = true;
    userDefined = false;
    awaitingSamples = 0;
    named = false;
    strcpy(name, profile.plant.name);
    snprintf(canonical, sizeof(canonical), "%s", definition);

    return true;
}

bool SessionContext::matches(const ContextCommand& command) const {
    return command.boot == boot && command.generation == generation && command.revision == revision;
}

bool SessionContext::same(const ContextCommand& command) const {
    return userDefined == (command.kind == ContextCommand::Custom) && hash == command.hash &&
           !strcmp(canonical, command.canonical);
}

void SessionContext::activate(const ContextCommand& command, uint32_t now) {
    xSemaphoreTake(definitionMutex, portMAX_DELAY);
    ++generation;
    ++revision;
    hash = command.hash;
    userDefined = command.kind == ContextCommand::Custom;
    activatedMs = now;
    awaitingSamples = 15;
    checkpointAllowed = false;
    strcpy(canonical, command.canonical);

    if (!named)
        strcpy(name, command.candidate.plant.name);
    
    xSemaphoreGive(definitionMutex);
}

bool SessionContext::definition(char* output, size_t capacity, uint32_t& currentGeneration) const {
    if (!definitionMutex || xSemaphoreTake(definitionMutex, pdMS_TO_TICKS(20)) != pdTRUE)
        return false;
    
    const size_t n = strlen(canonical);
    bool ok = n && n < capacity;

    if (ok) {
        memcpy(output, canonical, n + 1);
        currentGeneration = generation;
    }

    xSemaphoreGive(definitionMutex);

    return ok;
}

bool SessionContext::personalise(const ContextCommand& command) {
    bool changed = false;

    if (command.hasName && (!named || strcmp(name, command.name))) {
        strcpy(name, command.name);
        named = true;
        changed = true;
    }

    if (changed)
        ++revision;
    
    return changed;
}

void SessionContext::filter(SensorSnapshot& readings) {
    SensorReading* values[] = {&readings.temperature, &readings.airHumidity, &readings.soilMoisture,
                               &readings.light};
    for (unsigned i = 0; i < 4; ++i)
        if (awaitingSamples & (1u << i)) {
            auto& r = *values[i];

            if (r.valid && int32_t(r.timestamp - activatedMs) > 0)
                awaitingSamples &= ~(1u << i);
            else {
                r.valid = false;
                r.value = NAN;
            }
        }
}

void SessionContext::describe(MonitoringSnapshot& snapshot) const {
    snapshot.generation = generation;
    snapshot.configRevision = revision;
    snapshot.userDefined = userDefined;
    snapshot.checkpointAllowed = checkpointAllowed;
    snapshot.profileHash = hash;
    snapshot.awaitingSamples = 0;
    const SensorReading* values[] = {&snapshot.raw.temperature, &snapshot.raw.airHumidity,
                                     &snapshot.raw.soilMoisture, &snapshot.raw.light};
    for (unsigned i = 0; i < 4; ++i)
        if ((awaitingSamples & (1u << i)) && values[i]->valid)
            snapshot.awaitingSamples |= 1u << i;
    
    strcpy(snapshot.plantName, name);
}
