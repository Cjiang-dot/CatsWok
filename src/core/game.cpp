#include "game.h"
#include <numeric>
#include <utility>

namespace {
void fillRemainingWrappers(Game::WrapSizes& sizes, int folded, long long available, int upper) {
    const int remaining = Game::wrapperCount - folded;
    if (remaining <= 0)
        return;
    available = std::clamp(available, 0LL, static_cast<long long>(remaining) * upper);
    const auto share = available / remaining;
    const auto extra = available % remaining;
    for (int i = 0; i < remaining; ++i)
        sizes[folded+i] = float(share + (i < extra)) / float(upper);
}
}

Game::WrapSizes Game::platedWrapSizes(const PortionBag& amounts, int folded, WrapSizes sizes) const {
    const int upper = wrapperUpper();
    long long available = taste::total(amounts);
    // Older snapshots may have stopped folding before serving.
    for (int i = 0; i < folded; ++i)
        available -= std::lround(sizes[i] * upper);
    fillRemainingWrappers(sizes, folded, available, upper);
    return sizes;
}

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
    const bool canOrderSoup = soup || (ownsSaucepan() && taste::isWontonSkin(base));
    const bool dual = soup && taste::admits(0, base) && taste::admits(1, base);
    const int requiredStall = alternateSoup && dual ? int(!lastDualWasSoup) : -1;
    const bool draw = requiredStall < 0 &&
                      (preferredSlot >= 0 ? taste::stallOf(preferredSlot) == 1
                                          : std::uniform_int_distribution<int>(0, 99)(random) < soupChance);
    auto ordered = dishServings;
    if(soupPending && soupSlot>=0)ordered[soupSlot]=1;
    for(const auto& order:soupQueue)ordered[order.slot]=1;
    const int slot = taste::choose(portions, potStaples, heavy, focusedStall, ordered, preferredSlot,
                                   canOrderSoup, draw, requiredStall);
    const bool boiled = taste::stallOf(slot) == 1;
    if (dual)
        lastDualWasSoup = boiled;
    const bool first = dishServings[slot] == 0;
    lastServeBoiled = boiled;
    if (wrapperPot()) {
        fillRemainingWrappers(wrapSize, wrapped, taste::total(portions)-wrapSpent, wrapperUpper());
        wrapped = wrapperCount;
    }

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

    if (boiled) {
        SoupOrder order{slot, wrapped, blend, portions, potStaples, wrapSize, reward};
        if(soupRemaining>0)
            soupQueue.push_back(std::move(order));
        else
            startSoup(std::move(order));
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

void Game::startSoup(SoupOrder&& order) {
    soupPending = true;
    soupSlot = order.slot;
    soupPortions = std::move(order.portions);
    soupStaples = std::move(order.staples);
    soupWrapped = order.wrapped;
    soupWrapSize = order.wrapSize;
    soupBlend = order.blend;
    soupReward = order.reward;
    // An earlier order of the same dish may have been the first discovery.
    soupDiscovery = dishServings[soupSlot] == 0;
    soupReward.bonus = soupDiscovery ? taste::bonus(soupSlot) : 0;
    soupRemaining = soupSeconds;
}

bool Game::tickSoup(double seconds) {
    if(soupRemaining<=0)return false;
    soupRemaining=std::max(0.0,soupRemaining-seconds);
    if(soupRemaining>0)return false;
    const bool paid=soupPending;
    settleSoup();
    if(!soupQueue.empty()){
        startSoup(std::move(soupQueue.front()));
        soupQueue.pop_front();
    }
    dirty=true;
    return paid;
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
