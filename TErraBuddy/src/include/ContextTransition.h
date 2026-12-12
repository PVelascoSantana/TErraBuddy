/** @brief Owner-only hot reset; storage/log prerequisites are injected for testing. */
#pragma once

#include "SessionContext.h"
#include "UtcLightTracker.h"

namespace ContextTransition {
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
