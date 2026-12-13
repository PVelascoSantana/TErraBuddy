// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file ContextTransition.h
 *  @brief Owner-loop hot reset with explicit storage prerequisites.
 */

#pragma once

#include "SessionContext.h"
#include "UtcLightTracker.h"

namespace ContextTransition {
    /** @brief Applies a validated command or leaves the active context untouched on failure. */
    const char* apply(
        const ContextCommand& command,
        SessionContext& context,
        BotanicalProfile& profile,
        HistoryManager& history,
        UtcLightTracker& daily,
        StateManager& states,
        AlertManager& alerts,
        PersistentData& saved,
        bool (*invalidate)(void*),
        bool (*metadata)(void*, const ContextCommand&, uint32_t),
        uint32_t (*clock)(),
        void* user,
        bool& reset,
        bool& noop
    );
}
