// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file SessionContext.h
 *  @brief Volatile profile and personalisation context.
 */

#pragma once

#include "ProfileStore.h"
#include "MonitoringPublisher.h"
#include <freertos/semphr.h>

constexpr size_t CONTEXT_JSON_CAPACITY = 4096;

/** @brief Bounded request applied by the backend owner between evaluations. */
struct ContextCommand {
    enum Kind : uint8_t {
        Select,
        Custom,
        Personalise
    } kind = Select;

    uint32_t boot = 0, generation = 0, revision = 0, hash = 0;

    char id[37]{}, name[48]{};
    bool newContext = false, hasName = false;

    BotanicalProfile candidate{};
    char canonical[CONTEXT_JSON_CAPACITY]{};
};

/** @brief Result of the latest queued configuration request. */
struct ContextOperation {
    enum Status : uint8_t {
        None,
        Queued,
        Running,
        Succeeded,
        Failed
    } status = None;

    char id[37]{};
    const char* error = nullptr;
    uint32_t generation = 1, revision = 0;
    bool noop = false;
};

/** @brief Transfers at most one configuration command to the owner loop. */
class ContextMailbox {
public:
    /** @brief Creates the mutex for cross-task command exchange. */
    bool begin();
    /** @brief Rejects a busy queue or a reused request identifier. */
    const char* submit(const ContextCommand& command);
    /** @brief Takes the pending command for owner-loop application. */
    bool take(ContextCommand& command);
    /** @brief Publishes the result after the owner has applied the command. */
    void finish(const char* error, uint32_t generation, uint32_t revision, bool noop = false);
    ContextOperation result() const;

private:
    SemaphoreHandle_t mutex = nullptr;
    ContextCommand pending{};
    ContextOperation operation{};
};

/** @brief Tracks the active RAM-only profile generation and display name. */
class SessionContext {
public:
    /** @brief Initialises the boot-default monitoring context. */
    bool begin(uint32_t boot, const BotanicalProfile& profile, uint32_t hash, const char* canonical);

    bool matches(const ContextCommand& command) const;
    bool same(const ContextCommand& command) const;

    void activate(const ContextCommand& command, uint32_t now);
    bool personalise(const ContextCommand& command);

    /** @brief Excludes pre-switch readings until each sensor produces a new sample. */
    void filter(SensorSnapshot& readings);
    /** @brief Copies context metadata into the published snapshot. */
    void describe(MonitoringSnapshot& snapshot) const;

    bool definition(char* output, size_t capacity, uint32_t& currentGeneration) const;

    uint32_t boot = 0, generation = 1, revision = 0, hash = 0, activatedMs = 0;

    bool checkpointAllowed = true, userDefined = false;
    uint8_t awaitingSamples = 0;

    char name[48]{}, canonical[CONTEXT_JSON_CAPACITY]{};

private:
    bool named = false;
    SemaphoreHandle_t definitionMutex = nullptr;
};
