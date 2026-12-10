#include "game.h"
#include <numeric>
#include <utility>

int Game::drawIngredient() {
    const auto preferred = biasPool();
    int inside = 0, outside = 0, alternatives = 0;
    for (int id = 0; id < ingredientCount(); ++id) {
        if (!displayed(id)) continue;
        if (preferred[id]) ++inside;
        else ++outside;
        if (id != batchKind) ++alternatives;
    }
    const bool pickPreferred = inside > 0 &&
        (outside == 0 || std::bernoulli_distribution(biasChance / 100.0)(random));
    std::vector<int> weights(ingredientCount());
    for (int id = 0; id < ingredientCount(); ++id) {
        if (!displayed(id)) continue;
        const bool eligible = inside ? preferred[id] == pickPreferred : (id != batchKind || !alternatives);
        if (eligible) weights[id] = ingredientWeight(id);
    }
    if (std::accumulate(weights.begin(), weights.end(), 0) == 0) return -1;
    return std::discrete_distribution<int>(weights.begin(), weights.end())(random);
}

int Game::season() {
    if (paused || waitingForStaple() || full()) return -1;
    if (hasSauce()) stir(2);
    if (remaining <= 0 || !displayed(batchKind)) {
        batchKind = drawIngredient();
        if (batchKind < 0) {
            remaining = 0;
            return -1;
        }
        remaining = std::uniform_int_distribution<int>(2, 4)(random);
    }
    --remaining;
    if (portions[batchKind] == INT_MAX) return -1;
    trayPage = inventory.pageOf[batchKind];
    ++portions[batchKind];
    dirty = true;
    return batchKind;
}

void Game::setHeavyProgress(int workedMs, int targetMs, bool qualified) {
    if (heavyWorked == workedMs && heavyTarget == targetMs && heavyQualified == qualified) return;
    heavyWorked = workedMs;
    heavyTarget = targetMs;
    heavyQualified = qualified;
    dirty = true;
}

bool Game::advance(Action action, int completedHeavyMs) {
    if (paused || waitingForStaple()) return false;
    dirty = true;
    const bool caught = action != Action::key;
    if (caught) {
        if (tosses < INT_MAX) ++tosses;
        stir(30);
        wrapStep();
        if (mainCookTosses < cookSteps && std::any_of(potStaples.items.begin(), potStaples.items.end(),
                                                       [](int id) { return bool(staple(id).cookedArt); }))
            ++mainCookTosses;
    }

    const int needed = requiredTosses();
    if (progress < batchSize) progress += caught ? (batchSize + needed - 1) / needed : 1;
    const bool heavy = action == Action::heavyToss;
    if (!heavy && (progress < batchSize || !caught || tosses < needed)) {
        progress = std::min(progress, batchSize);
        return false;
    }

    const int duration = heavy ? (completedHeavyMs > 0 ? completedHeavyMs : heavyTarget) : 0;
    progress = heavy ? 0 : progress - batchSize;
    serve(action, duration);
    return true;
}

void Game::serve(Action action, int heavyDurationMs) {
    // Skins never enter the heavy-wok state, so a wrapper pot settles without its subsidy.
    const bool heavy = action == Action::heavyToss && !heavyExempt();
    const bool soup = soupOpen();
    const int base = taste::potBase(potStaples);
    const bool dual = soup && taste::admits(0, base) && taste::admits(1, base);
    const int requiredStall = alternateSoup && dual ? int(!lastDualWasSoup) : -1;
    const bool draw = requiredStall < 0 &&
                      (preferredSlot >= 0 ? taste::stallOf(preferredSlot) == 1
                                          : std::uniform_int_distribution<int>(0, 99)(random) < soupChance);
    const int slot = taste::choose(portions, potStaples, heavy, focusedStall, dishServings, preferredSlot,
                                   soup, draw, requiredStall);
    const bool boiled = taste::stallOf(slot) == 1;
    if (dual)
        lastDualWasSoup = boiled;
    const bool first = dishServings[slot] == 0;
    lastServeBoiled = boiled;

    ServingReward reward;
    reward.base = taste::base(slot);
    reward.stall = taste::stallOf(slot);
    reward.slot = taste::slotOf(slot);
    const auto fee = addOnFee(portions);
    reward.extras = fee.total();
    reward.amountTier = fee.tier;
    reward.tier = heavy ? std::min(heavyRewardTier(heavyDurationMs), panTier()) : 0;
    reward.heavy = heavyRewardCoins[reward.tier];
    reward.aroma = std::exchange(aromaBank, 0);
    if (first)
        reward.bonus = taste::bonus(slot);

    // A boiled dish is only judged here. Its coins, cookbook record and serving box wait for
    // the pot to finish, so the player sees the dish cook before it is paid for. The snapshot
    // is kept apart from `last*` because a second dish served meanwhile must not overwrite it.
    if (boiled) {
        soupPending = true;
        soupSlot = slot;
        soupPortions = portions;
        soupStaples = potStaples;
        soupWrapped = wrapped;
        soupWrapSize = wrapSize;
        soupBlend = blend;
        soupReward = reward;
        soupDiscovery = first;
        soupRemaining = soupSeconds;
    } else {
        lastSlot = slot;
        lastPortions = portions;
        lastStaples = potStaples;
        lastWrapped = wrapped;
        lastWrapSize = wrapSize;
        lastBlend = blend;
        lastBoiled = false;
        discovery = first;
        lastReward = reward;
        settle(slot, portions, potStaples, lastReward, first);
    }

    tosses = 0;
    mainCookTosses = 0;
    setHeavyProgress(0, 0, false);
    portions = {};
    blend = 0;
    wrapped = 0;
    wrapSpent = 0;
    wrapSize.fill(0);
    potStaples = nextStaples();
    dirty = true;
}

// What the pot owed the player once it finished boiling: the cookbook record, the first-time
// bonus and the coins. Everything it needs was frozen when the dish was judged.
void Game::settle(int slot, const PortionBag &amounts, const Staples &staples, ServingReward &reward,
                  bool first) {
    if (first) {
        dishFirst[slot] = amounts;
        dishStaples[slot] = staples;
    }
    if (dishServings[slot] < INT_MAX) ++dishServings[slot];
    if (first && stallDone(reward.stall) == taste::stallGoal[reward.stall])
        reward.completedStalls = 1u << reward.stall;
    const auto amount = reward.total();
    coins = std::min(coins, std::numeric_limits<std::int64_t>::max() - amount) + amount;
}

// The pot finished boiling, so the dish it was given becomes the served dish and is paid for.
// Clearing `soupPending` in the same step as the payout keeps a reload from paying twice.
void Game::settleSoup() {
    if (!soupPending)
        return;
    lastSlot = soupSlot;
    lastPortions = soupPortions;
    lastStaples = soupStaples;
    lastWrapped = soupWrapped;
    lastWrapSize = soupWrapSize;
    lastBlend = soupBlend;
    lastBoiled = true;
    discovery = soupDiscovery;
    lastReward = soupReward;
    settle(soupSlot, soupPortions, soupStaples, lastReward, soupDiscovery);
    soupPending = false;
    soupSlot = -1;
    dirty = true;
}
