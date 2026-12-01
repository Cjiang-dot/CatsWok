#pragma once
#include "core/messages.h"
#include "core/player_tools.h"

namespace desktop::tools {
inline constexpr auto title = kitchen::debugTools ? msg::debugToolsTitle : msg::restart;
inline constexpr auto restart = kitchen::debugTools ? msg::resetSaveAndStartOver : msg::restart;
inline constexpr auto addCoins = msg::addDebugCoins;
inline constexpr auto confirmTitle = msg::restartPromptTitle;
inline constexpr auto confirmMessage = msg::restartPromptBody;
inline constexpr auto confirmButton = msg::restart;
inline constexpr auto cancel = msg::cancel;
inline constexpr auto saveError = msg::progressRetainedAfterSaveFailure;

inline std::wstring description(const Game& game) {
    if constexpr (kitchen::debugTools) return msg::currentBalance.format(game.coins);
    return msg::restartDescription.wide();
}
}
