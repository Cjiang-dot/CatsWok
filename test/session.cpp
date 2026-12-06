#include "core/session.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>

using kitchen::Session;

static void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

// The caller supplies a fresh temporary directory. Exercise the same input
// and frame entry points used by the desktop hosts, including actual landings.
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const auto file = std::filesystem::path(argv[1]) / "session.txt";
    if (std::filesystem::exists(file)) return 2;
    Session session(file);
    int scallion=plugins::content().local.at(plugins::content().find("core:ingredient/scallion"));
    double now = 1.;
    session.startClock(now);
    session.season(now);
    check(session.game.portions[scallion] == 1 && session.game.progress == 1, "seasoning");
    session.game.controls.toss = TossControl::keyboard;
    const int needed = session.game.requiredTosses();
    int servings = 0;
    for (int toss = 0; toss < needed; ++toss) {
        session.pressToss(now);
        for (int frame = 0; frame < 180; ++frame) {
            now += 1. / 120.;
            if (session.step(now, {})) ++servings;
        }
    }
    check(servings == 1 && session.game.coins > 0 && session.game.lastSlot >= 0, "serve exactly once on landing");
    Session restored(file);
    check(restored.game.coins == session.game.coins && restored.game.regionServings[session.game.lastSlot] == 1, "restore payout and album");
    restored.game.paused = true;
    const auto portions = restored.game.portions;
    restored.season(now);
    restored.pressToss(now);
    check(restored.game.portions == portions && restored.motion.tossSerial == 0, "pause gates commands");
    check(restored.restart(now) && restored.game.coins == 0 && !restored.game.paused, "reset persisted game");
    check(Session(file).game.coins == 0, "reopen reset save");

    restored.game.coins=231;
    restored.game.portions[scallion]=6;
    restored.game.controls.gesture=MouseGesture::uniform;
    restored.game.dirty=true;
    check(restored.game.save(), "save active pot");
    Session reopened(file);
    check(reopened.game.coins == 231 && reopened.game.portions[scallion] == 6 &&
          reopened.game.controls.gesture == MouseGesture::uniform, "load reopened save");
    check(reopened.motion.visible == reopened.game.portions, "restore in-progress pot");

    reopened.game.file = file / "unwritable";
    check(!reopened.restart(now) && reopened.game.coins == 231, "failed reset preserves progress");
    std::puts("Session input, landing, payout, persistence, pause and reset passed.");
}
