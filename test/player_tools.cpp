#include "core/player_tools.h"
#include <cstdio>
#include <stdexcept>

static void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const auto file = std::filesystem::path(argv[1]) / "player-tools.txt";
    if (std::filesystem::exists(file)) return 2;
    kitchen::Session session(file);
    session.startClock(1.);
    session.season(1.);
    session.game.coins = 41;
    require(session.game.save(), "write starting game");
    const auto initialPot = session.game.portions;
    int confirmations = 0;
    auto cancel = [&] { ++confirmations; return false; };
    using kitchen::ToolAction;
    using kitchen::ToolResult;

    const auto credit = kitchen::applyTool(session, ToolAction::addCoins, 2., cancel);
    const int balance = kitchen::debugTools ? 1041 : 41;
    require(credit == (kitchen::debugTools ? ToolResult::applied : ToolResult::unavailable), "edition access");
    require(confirmations == 0 && session.game.coins == balance && Game(file).coins == balance, "persisted credit");
    require(session.game.portions == initialPot && session.game.progress == 1, "credit preserves current pot");
    require(kitchen::applyTool(session, ToolAction::restart, 3., cancel) == ToolResult::cancelled, "cancel reset");
    require(confirmations == 1 && Game(file).coins == balance && Game(file).portions == initialPot, "cancel preserves save");

    if constexpr (kitchen::debugTools) {
        session.game.coins = std::numeric_limits<std::int64_t>::max() - 3;
        require(kitchen::applyTool(session, ToolAction::addCoins, 4., cancel) == ToolResult::applied &&
                Game(file).coins == std::numeric_limits<std::int64_t>::max(), "saturate balance");
    }
    const auto previous = session.game.coins;
    session.game.file = file / "unwritable";
    require(kitchen::applyTool(session, ToolAction::addCoins, 5., cancel) ==
            (kitchen::debugTools ? ToolResult::saveFailed : ToolResult::unavailable), "failed credit");
    require(kitchen::applyTool(session, ToolAction::restart, 5., [] { return true; }) == ToolResult::saveFailed,
            "failed reset");
    require(session.game.coins == previous && session.game.portions == initialPot, "save failure preserves game");
    session.game.file = file;
    require(kitchen::applyTool(session, ToolAction::restart, 6., [] { return true; }) == ToolResult::applied,
            "confirmed reset");
    kitchen::Session restored(file);
    require(restored.game.coins == 0 && restored.game.progress == 0 && restored.game.portions == PortionBag{},
            "reload reset game");
    std::puts(kitchen::debugTools ? "DEBUG player tools passed." : "Distribution player tools passed.");
}
