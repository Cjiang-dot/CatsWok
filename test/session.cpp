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
    {
        Game legacy(file.parent_path()/"legacy-black-cat.txt",false);
        legacy.inventory.equipped.character="core:character/black-cat";
        check(legacy.save(),"save legacy black cat");
        const Game restored(legacy.file);
        const auto& character=(*restored.registry)[restored.inventory.slot(plugins::Kind::character)];
        check(character.id=="core:character/black-cat-mesh" && character.mesh,
              "A saved black cat still uses the legacy SVG");
    }
    int scallion=plugins::content().local.at(plugins::content().find("core:ingredient/scallion"));
    double now = 1.;
    session.startClock(now);
    session.season(now);
    check(session.game.portions[scallion] == 1 && session.game.progress == 1, "seasoning");
    const auto arrangement=session.motion.trayArrangements;
    check(arrangement[scallion]==1 && std::count(arrangement.begin(),arrangement.end(),0u)==int(arrangement.size())-1,
          "A pickup rearranges only the tray it came from");
    {
        Session full(file.parent_path()/"full-wok.txt");
        full.game.portions[scallion]=full.game.capacity();
        const auto before=full.motion.trayArrangements;
        full.season(now);
        check(full.game.portions[scallion]==full.game.capacity() && full.motion.trayArrangements==before,
              "A refused pickup leaves all tray arrangements alone");
    }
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
    check(session.motion.trayArrangements==arrangement,"Serving a dish preserves tray arrangements");
    Session restored(file);
    check(restored.game.coins == session.game.coins && restored.game.dishServings[session.game.lastSlot] == 1, "restore payout and album");
    restored.game.paused = true;
    const auto portions = restored.game.portions;
    restored.season(now);
    restored.pressToss(now);
    check(restored.game.portions == portions && restored.motion.tossSerial == 0 &&
          restored.motion.trayArrangements[scallion]==0, "pause gates commands and tray arrangements start fresh");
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

    const auto soupFile=file.parent_path()/"wonton-session.txt";
    Session wontons(soupFile);
    auto& game=wontons.game;
    const int wonton=game.registry->local.at(game.registry->find("core:staple/wonton-wrapper"));
    game.coins=1000;
    check(game.buySaucepan() && game.buyStaple(wonton),"buy wonton skins");
    game.selectedStaples=game.potStaples=Staples(wonton);
    game.controls.toss=TossControl::both;
    const auto slot=taste::dishAt(1,5);
    game.preferredSlot=slot;
    wontons.startClock(now);
    auto tossBatch=[&]{
        const int tossCount=game.requiredTosses();
        for(int toss=0;toss<tossCount;++toss){
            const int before=game.tosses;
            const auto serial=wontons.motion.tossSerial;
            wontons.pressToss(now);
            check(wontons.motion.tossSerial>serial,"wonton key toss starts");
            for(int frame=0;frame<180 && game.tosses==before;++frame){
                now+=1./120.;
                wontons.step(now,{});
            }
            check(game.tosses!=before,"wonton toss landed");
        }
    };
    wontons.season(now);
    tossBatch();
    check(game.soupWaiting() && game.potStaples==Staples(wonton) && game.heavyExempt() && !wontons.motion.isHeavy(),
          "second wonton batch enters the wok");
    const auto firstTimer=game.soupRemaining;
    const auto coinsBefore=game.coins;
    const auto wokPosition=wontons.motion.wokPose().center;
    for(int i=0;i<8;++i){
        now+=1./120.;
        wontons.step(now,{{.5f,0.f}});
    }
    check((wontons.motion.wokPose().center-wokPosition).length()>.1f,"wok drag while the soup pot boils");
    wontons.season(now);
    wontons.season(now);
    check(game.portions[scallion]==2 && wontons.motion.trayArrangements[scallion]==3,
          "Consecutive pickups each rearrange the sampled tray while soup boils");
    tossBatch();
    check(game.queuedSoups()==1 && game.soupRemaining<firstTimer && game.soupPortions[scallion]==1 &&
          game.coins==coinsBefore && game.dishServings[slot]==0 && wontons.motion.lastBox<0,
          "second wonton order waits while the first keeps boiling");
    now+=game.soupRemaining+.01;
    check(wontons.step(now,{}) && game.queuedSoups()==0 && game.soupWaiting() &&
          game.dishServings[slot]==1 && game.lastPortions[scallion]==1 && game.soupPortions[scallion]==2 &&
          wontons.motion.boxedToppings.count==3 && wontons.motion.soupToppings.count==6,
          "first wonton order pays and the second starts on the same frame");
    const auto firstPayout=game.coins;
    now+=game.soupRemaining+.01;
    check(wontons.step(now,{}) && !game.soupWaiting() && game.dishServings[slot]==2 &&
          game.lastPortions[scallion]==2 && game.lastReward.bonus==0 &&
          game.coins==firstPayout+game.lastReward.total(),"second wonton order pays once");
    check(!wontons.step(now+4,{}) && Session(soupFile).game.dishServings[slot]==2,"settled wontons survive reopening");

    reopened.game.file = file / "unwritable";
    check(!reopened.restart(now) && reopened.game.coins == 231, "failed reset preserves progress");
    std::puts("Session input, landing, payout, persistence, pause and reset passed.");
}
