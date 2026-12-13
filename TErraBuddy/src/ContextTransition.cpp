// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file ContextTransition.cpp
 *  @brief Applies a hot reset only after checkpoint and log checks pass.
 */

#include "include/ContextTransition.h"

const char* ContextTransition::apply(const ContextCommand& command, SessionContext& context,
                                     BotanicalProfile& profile, HistoryManager& history,
                                     UtcLightTracker& daily, StateManager& states, AlertManager& alerts,
                                     PersistentData& saved, bool (*invalidate)(void*),
                                     bool (*metadata)(void*, const ContextCommand&, uint32_t),
                                     uint32_t (*clock)(), void* user, bool& reset, bool& noop) {
    reset = false;
    noop = false;

    if (!context.matches(command))
        return "CONTEXT_CONFLICT";
    if (command.kind == ContextCommand::Personalise) {
        noop = !context.personalise(command);

        return nullptr;
    }

    if (context.same(command) && !command.newContext) {
        noop = true;

        return nullptr;
    }

    if (!invalidate(user))
        return "CHECKPOINT_INVALIDATION_FAILED";
    context.checkpointAllowed = false;

    if (!metadata(user, command, context.generation + 1))
        return "CONTEXT_METADATA_FAILED";
    profile = command.candidate;
    history.reset();
    daily.reset();
    states.reset();
    alerts.reset();
    StorageManager::initialize(saved, command.hash);
    context.activate(command, clock());
    reset = true;

    return nullptr;
}
