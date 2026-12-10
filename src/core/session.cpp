#include "session.h"
#include "plugin_loader.h"

namespace kitchen {

Session::Session(std::filesystem::path saveFile) : game(std::move(saveFile)) {
    syncEquipment();
    motion.restorePot(game.portions, game.tosses, game.heavyWorked, game.heavyTarget, game.heavyQualified);
}

void Session::startClock(double now) {
    previousFrame = motion.activity = motion.now = now;
    motion.cat.nextBlink = now + 3;
    nextSave = now;
}

void Session::syncEquipment() {
    const int pan = game.panTier();
    const int spatula = game.spatulaTier();
    motion.heavyTier = pan;
    // Skins never accumulate heavy-wok progress, so a wrapper pot stays an ordinary toss pot.
    motion.heavyAllowed = !game.heavyExempt() && !game.waitingForStaple();
    motion.heavyCapacity = pan < 3 && motion.heavyAllowed ? game.capacity() : 0;
    motion.heavyEfficiency = spatula == 1 ? 1.f : (spatula == 2 ? 1.15f : 1.30f);
    motion.controls(game.controls.usesMouse(), game.controls.usesKeyboard(),
                    game.controls.gesture == MouseGesture::slowFast);
}

void Session::season(double now) {
    if (game.paused || game.waitingForStaple()) return;
    const int ingredient = game.season();
    if (ingredient < 0 && game.full() && now - motion.lastFull > .65) motion.lastFull = now;
    motion.season(now, ingredient);
    game.advance(Game::Action::key);
}

void Session::awardAroma() {
    const int amount = game.rollAroma();
    if (amount) {
        motion.lastAroma = motion.now;
        motion.aromaFlash = amount;
    }
}

void Session::pressToss(double now) {
    if (game.paused || game.waitingForStaple()) return;
    syncEquipment();
    motion.now = now;
    if (motion.keyToss()) awardAroma();
}

bool Session::step(double now, const FrameInput& input) {
    const double elapsed = now - previousFrame;
    const float dt = float(std::clamp(elapsed, 0., .1));
    previousFrame = motion.now = now;

    bool served = false;
    if (!game.paused) {
        const bool wasWaiting = game.waitingForStaple();
        // The pot finishing is what pays for a boiled dish, so it counts as a serving too.
        if (game.tickSoup(elapsed)) {
            motion.boxedToppings = motion.soupToppings;
            motion.lastBox = now;
            served = true;
        }
        if (wasWaiting) {
            game.preparePot();
            if (!game.waitingForStaple())
                motion.stapleAt = now;
        }
        syncEquipment();
        motion.cat.idleSides = 0;
        for (int id = 0; id < ingredientCount(); ++id) {
            if (game.displayed(id)) motion.cat.idleSides |= isSeasoning(id) ? 1u : 2u;
        }
        if (input.gazeFromEyes) motion.cat.lookAt(input.gazeFromEyes->x, input.gazeFromEyes->y);
        const auto beforeToss = motion.tossSerial;
        motion.animateMeshes(game.inventory.resolved,dt);
        const bool canCook = !game.waitingForStaple();
        motion.updateInput(canCook && elapsed < .12 ? input.pointerDelta : Vec{}, dt, canCook && input.tossKeyHeld);
        if (motion.tossSerial != beforeToss) awardAroma();

        const int steps = std::max(1, int(std::ceil(dt * 240.f)));
        int folded = game.wrapped;
        for (int i = 0; i < steps; ++i) {
            if (!motion.step(dt / steps)) continue;
            const auto action = motion.completedHeavy ? Game::Action::heavyToss : Game::Action::toss;
            const int duration = int(std::lround(motion.heavyTarget * 1000));
            const bool servedNow = game.advance(action, duration);
            // A skin that just ate its share swells into a dumpling: that is a shape change,
            // so it springs the way the served box does.
            while (folded < game.wrapped && folded < kitchen::Motion::foldedSlots)
                motion.foldedAt[folded++] = now;
            if (servedNow) {
                if (game.servedBoiled()) {
                    // Only judged: the pot takes the heap and the serving box stays empty
                    // until the boil finishes.
                    motion.soupToppings = motion.toppings;
                    motion.lastBox = -100;
                    motion.potLandedAt = now;
                } else {
                    motion.lastBox = now;
                }
                motion.finishPot();
                // The next pot's main ingredient drops into the empty wok and settles.
                motion.stapleAt = game.waitingForStaple() ? -100 : now;
                syncEquipment();
                folded = 0;
                served = true;
            }
        }
        const int worked = int(std::lround(motion.heavyWorked * 1000));
        const int target = int(std::lround(motion.heavyTarget * 1000));
        game.setHeavyProgress(worked, target, motion.heavyQualified());
    }
    if (game.dirty && (served || now >= nextSave)) {
        game.save();
        nextSave = now + 1.5;
    }
    return served;
}

void Session::togglePause(double now) {
    game.paused = !game.paused;
    motion.activity = now;
    game.dirty = true;
    game.save();
}

void Session::setScale(int percent) {
    if (std::find(std::begin(windowScales), std::end(windowScales), percent) == std::end(windowScales)) return;
    game.scale = percent;
    game.dirty = true;
    game.save();
}

bool Session::setObsMode(ObsMode mode, bool canHide) {
    if (mode == ObsMode::only && !canHide) mode = ObsMode::both;
    const bool ready = mode == ObsMode::off || obs.start();
    if (!ready) mode = ObsMode::off;
    if (mode == ObsMode::off) obs.stop();
    if (game.obsMode != mode) {
        game.obsMode = mode;
        game.dirty = true;
        game.save();
    }
    return ready;
}

void Session::setWindowPosition(int x, int y) {
    if (game.x == x && game.y == y) return;
    game.x = x;
    game.y = y;
    game.dirty = true;
}

bool Session::preferIngredient(int id) {
    if (!game.prefer(id)) return false;
    game.save();
    return true;
}

bool Session::reload(const std::vector<plugins::Preference>& changes){
    auto old=game.registry;
    if(!game.save())return false;
    if(!changes.empty()&&!plugins::configure(old->directory,changes))return false;
    try{
        plugins::initialize(old->directory);
        Game fresh(game.file);
        Motion reset;
        reset.restorePot(fresh.portions,fresh.tosses,fresh.heavyWorked,fresh.heavyTarget,fresh.heavyQualified);
        double now=motion.now;
        fresh.obsMode=game.obsMode;
        game=std::move(fresh);motion=std::move(reset);
        syncEquipment();startClock(now);
        return true;
    }catch(const std::exception&){
        plugins::install(old);
        if(!changes.empty())plugins::configure(old->directory,old->preferences);
        return false;
    }
}

bool Session::restart(double now) {
    Game fresh(game.file, false);
    if (!fresh.save()) return false;
    game = std::move(fresh);
    obs.stop();
    motion = Motion{};
    syncEquipment();
    motion.restorePot(game.portions);
    startClock(now);
    return true;
}

}
