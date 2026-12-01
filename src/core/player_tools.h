#pragma once
#include "session.h"
#include <limits>

namespace kitchen {

enum class ToolAction { restart, addCoins };
enum class ToolResult { applied, cancelled, unavailable, saveFailed };

#if defined(CATSWOK_DEBUG_TOOLS) && CATSWOK_DEBUG_TOOLS
inline constexpr bool debugTools = true;
#else
inline constexpr bool debugTools = false;
#endif

// The build chooses the available commands. All platforms execute them here.
template<class Confirm>
ToolResult applyTool(Session& session, ToolAction action, double now, Confirm confirmRestart) {
    if (action == ToolAction::restart) {
        if (!confirmRestart()) return ToolResult::cancelled;
        return session.restart(now) ? ToolResult::applied : ToolResult::saveFailed;
    }
    if constexpr (debugTools) {
        if (action == ToolAction::addCoins) {
            auto& game = session.game;
            const auto previous = game.coins;
            constexpr std::int64_t amount = 1000;
            game.coins = std::min(previous, std::numeric_limits<std::int64_t>::max() - amount) + amount;
            game.dirty = true;
            if (game.save()) return ToolResult::applied;
            game.coins = previous;
            return ToolResult::saveFailed;
        }
    }
    return ToolResult::unavailable;
}

}
