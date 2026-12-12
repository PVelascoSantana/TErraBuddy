/** @brief Volatile configuration and one-command owner mailbox. No GPSAM evaluation. */
#pragma once

#include "ProfileStore.h"
#include "MonitoringPublisher.h"
#include <freertos/semphr.h>

constexpr size_t CONTEXT_JSON_CAPACITY = 4096;

struct ContextCommand {
    enum Kind : uint8_t {
        Select,
        Custom,
        Personalise
    } kind = Select;

    uint32_t boot = 0, generation = 0, revision = 0, hash = 0;

    char id[37]{}, name[48]{}, pack[8]{};
    bool newContext = false, hasName = false, hasPack = false;

    BotanicalProfile candidate{};
    char canonical[CONTEXT_JSON_CAPACITY]{};
};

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

class ContextMailbox {
public:
    bool begin();
    const char* submit(const ContextCommand& command);
    bool take(ContextCommand& command);
    void finish(const char* error, uint32_t generation, uint32_t revision, bool noop = false);
    ContextOperation result() const;

private:
    SemaphoreHandle_t mutex = nullptr;
    ContextCommand pending{};
    ContextOperation operation{};
};

class SessionContext {
public:
    bool begin(uint32_t boot, const BotanicalProfile& profile, uint32_t hash, const char* canonical);

    bool matches(const ContextCommand& command) const;
    bool same(const ContextCommand& command) const;

    void activate(const ContextCommand& command, uint32_t now);
    bool personalise(const ContextCommand& command);

    void filter(SensorSnapshot& readings);
    void describe(MonitoringSnapshot& snapshot) const;

    bool definition(char* output, size_t capacity, uint32_t& currentGeneration) const;

    uint32_t boot = 0, generation = 1, revision = 0, hash = 0, activatedMs = 0;

    bool checkpointAllowed = true, userDefined = false;
    uint8_t awaitingSamples = 0;

    char name[48]{}, pack[8] = "kawaii", canonical[CONTEXT_JSON_CAPACITY]{};

private:
    bool named = false;
    SemaphoreHandle_t definitionMutex = nullptr;
};
