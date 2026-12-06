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
    if (paused || full()) return -1;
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
    if (paused) return false;
    dirty = true;
    const bool caught = action != Action::key;
    if (caught) {
        if (tosses < INT_MAX) ++tosses;
        stir(30);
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
    lastSlot = taste::choose(portions, potStaples, action == Action::heavyToss, focusedRegion, regionServings, preferredSlot);
    lastPortions = portions;
    lastStaples = potStaples;
    discovery = regionServings[lastSlot] == 0;

    auto& reward = lastReward;
    reward = {};
    reward.base = taste::base(lastSlot);
    reward.region = lastSlot / taste::slots;
    reward.slot = lastSlot % taste::slots;
    const auto fee = addOnFee(portions);
    reward.extras = fee.total();
    reward.amountTier = fee.tier;
    reward.tier = std::min(heavyRewardTier(heavyDurationMs), panTier());
    reward.heavy = heavyRewardCoins[reward.tier];
    reward.aroma = std::exchange(aromaBank, 0);
    if (discovery) {
        reward.bonus = taste::bonus(lastSlot);
        regionFirst[lastSlot] = portions;
        regionStaples[lastSlot] = potStaples;
    }
    if (regionServings[lastSlot] < INT_MAX) ++regionServings[lastSlot];
    if (discovery && regionDone(reward.region) == taste::slots) reward.completedRegions = 1u << reward.region;

    tosses = 0;
    setHeavyProgress(0, 0, false);
    portions = {};
    blend = 0;
    potStaples = nextStaples();
    const auto amount = reward.total();
    coins = std::min(coins, std::numeric_limits<std::int64_t>::max() - amount) + amount;
}
