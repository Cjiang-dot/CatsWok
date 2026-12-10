#pragma once
#include "input_settings.h"
#include "inventory.h"
#include "stalls.h"
#include <algorithm>
#include <climits>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <random>
#include <string>

namespace kitchen {
enum class ObsMode { off = 0, both = 1, only = 2 };
}

struct Game {
    static constexpr int batchSize = 100, minimumTosses = 3;
    // Every pot starts with ten skins when the main ingredient is a wrapper.
    static constexpr int wrapperCount = 10;
    static constexpr int soupPrice = 260;
    // Seconds the soup pot needs per serving. Settlement already happened, so this is presentation.
    static constexpr double soupSeconds = 3.0;
    enum class Action { key, toss, heavyToss };
    explicit Game(std::filesystem::path path, bool loadExisting = true);
    std::shared_ptr<const plugins::ContentRegistry> registry;
    Inventory inventory;
    int trayPage = 0;
    bool displayed(int id) const { return id >= 0 && id < ingredientCount() && inventory.shown[id]; }
    plugins::Handle foodHandle(int i) const { return registry->of(plugins::Kind::ingredient).at(i); }
    int panTier() const { return inventory.wokTier; }
    int spatulaTier() const { return inventory.spatulaTier; }
    int capacity() const { return panTier() == 1 ? 108 : (panTier() == 2 ? 216 : INT_MAX); }
    bool full() const { return taste::total(portions) >= capacity(); }
    int stallDone(int s) const { return taste::completed(dishServings, s); }
    bool stallDisplayed(int s) const {
        for (int i = 0; i < ingredientCount(); ++i)
            if (taste::seasoningStall(ingredient(i).seasonGroup) == s && displayed(i))
                return true;
        return false;
    }
    bool ownsStallIngredient(int s) const {
        for (int i = 0; i < ingredientCount(); ++i)
            if (taste::seasoningStall(ingredient(i).seasonGroup) == s && inventory.owned[foodHandle(i)])
                return true;
        return false;
    }
    bool claimStall(int s) {
        if (s < 0 || s >= taste::stallCount || stallDone(s) != taste::stallGoal[s] ||
            (claimedStallRewards & (1u << s)))
            return false;
        claimedStallRewards |= 1u << s;
        auto h = registry->gifts[s];
        if (h != plugins::invalid)
            inventory.ownedIds.insert((*registry)[h].id);
        inventory.bind();
        dirty = true;
        return true;
    }
    void focusStall(int s) {
        focusedStall = focusedStall == s ? -1 : s;
        preferredSlot = -1;
        favorite = -1;
        remaining = 0;
        dirty = true;
    }
    void preferDish(int id) {
        if (id < 0 || id >= taste::count)
            return;
        if (preferredSlot == id) {
            preferredSlot = -1;
            focusedStall = -1;
        } else {
            preferredSlot = id;
            focusedStall = taste::stallOf(id);
            favorite = -1;
        }
        remaining = 0;
        dirty = true;
    }
    void setBiasChance(int chance) {
        biasChance = biasRates[biasIndex(chance)];
        remaining = 0;
        dirty = true;
    }
    void clearBias() {
        favorite = preferredSlot = focusedStall = -1;
        remaining = 0;
        dirty = true;
    }
    std::vector<bool> biasPool() const {
        std::vector<bool> pool(ingredientCount());
        for (int i = 0; i < ingredientCount(); ++i)
            if (displayed(i)) {
                if (preferredSlot >= 0)
                    pool[i] = taste::desiredIngredient(preferredSlot, i);
                else if (favorite >= 0)
                    pool[i] = i == favorite;
                else if (focusedStall >= 0)
                    pool[i] = taste::seasoningStall(ingredient(i).seasonGroup) == focusedStall ||
                              (!dishServings[taste::dishAt(focusedStall, 2)] && taste::isEgg(i)) ||
                              (!dishServings[taste::dishAt(focusedStall, 3)] && taste::isVegetable(i)) ||
                              (!dishServings[taste::dishAt(focusedStall, taste::stallSlots[focusedStall] > 7 ? 4 : 5)] &&
                               (taste::isMeatTopping(i) || taste::isSeafoodTopping(i) || taste::isBeefTopping(i)));
            }
        return pool;
    }
    bool biasedIngredient(int id) const { return id >= 0 && id < ingredientCount() && biasPool()[id]; }
    int drawIngredient();
    bool placeStallSeasonings(int s) {
        bool any = false;
        for (int i = 0; i < ingredientCount(); ++i)
            if (taste::seasoningStall(ingredient(i).seasonGroup) == s && inventory.owned[foodHandle(i)]) {
                inventory.shownIds.insert(ingredient(i).id);
                any = true;
            }
        inventory.bind();
        dirty |= any;
        return any;
    }
    int ingredientWeight(int i) const {
        if (!displayed(i))
            return 0;
        int weight = 1 + (i == favorite ? 2 : 0);
        if (focusedStall >= 0) {
            if (taste::seasoningStall(ingredient(i).seasonGroup) == focusedStall)
                weight += 3;
            if (!dishServings[taste::dishAt(focusedStall, 2)] && taste::isEgg(i))
                weight += 2;
            if (!dishServings[taste::dishAt(focusedStall, 3)] && taste::isVegetable(i))
                weight += 2;
            if (!dishServings[taste::dishAt(focusedStall, taste::stallSlots[focusedStall] > 7 ? 4 : 5)] &&
                (taste::isMeatTopping(i) || taste::isSeafoodTopping(i) || taste::isBeefTopping(i)))
                weight += 2;
        }
        return weight;
    }
    int rollAroma() {
        const int tier = spatulaTier(), chance = tier == 3 ? 35 : (tier == 2 ? 20 : 0);
        if (!chance || std::uniform_int_distribution<int>(0, 99)(random) >= chance)
            return 0;
        const int amount = tier == 3 ? 5 : 3;
        aromaBank = std::min(aromaBank, INT_MAX - amount) + amount;
        dirty = true;
        return amount;
    }
    bool prefer(int id) {
        if (!displayed(id))
            return false;
        preferredSlot = focusedStall = -1;
        if (favorite == id) {
            const int index = biasIndex(biasChance);
            if (index == 3)
                favorite = -1;
            else
                biasChance = biasRates[index + 1];
        } else
            favorite = id;
        remaining = 0;
        dirty = true;
        return true;
    }
    // ---- soup pot ---------------------------------------------------------
    plugins::Handle saucepanHandle() const { return registry->find("core:prop/saucepan"); }
    bool ownsSaucepan() const {
        const auto h = saucepanHandle();
        return h != plugins::invalid && inventory.owned[h];
    }
    bool buySaucepan() {
        const auto h = saucepanHandle();
        if (h == plugins::invalid || ownsSaucepan() || coins < soupPrice)
            return false;
        coins -= soupPrice;
        inventory.ownedIds.insert((*registry)[h].id);
        inventory.bind();
        dirty = true;
        return true;
    }
    // ---- stalls -----------------------------------------------------------
    // The stir-fry stall is open from the start. The hot soup stall needs the soup pot, and the
    // griddle and grill stalls open as soon as their main ingredient is bought, so there is no
    // separate unlock step: buying tofu opens the griddle, buying beef cubes opens the grill.
    // A locked stall has no main to cook, so it can never become a candidate anyway; this only
    // tells the cookbook what to say while the stall is still closed.
    bool stallUnlocked(int s) const {
        if (s == 0)
            return true;
        if (s == 1)
            return ownsSaucepan();
        for (int i = 0; i < stapleCount(); ++i)
            if (staple(i).stapleStall == s && ownsStaple(i))
                return true;
        return false;
    }
    // What the player still has to buy before stall `s` opens, for the cookbook hint.
    std::wstring stallGateName(int s) const {
        if (s == 1) {
            const auto h = saucepanHandle();
            return h == plugins::invalid ? std::wstring{} : (*registry)[h].name;
        }
        for (int i = 0; i < stapleCount(); ++i)
            if (staple(i).stapleStall == s)
                return staple(i).name;
        return {};
    }
    // The hot soup stall only takes a pot while the soup pot is owned and idle.
    bool soupOpen() const { return ownsSaucepan() && soupRemaining <= 0; }
    // True while a judged dish is still boiling and has not been paid for yet.
    bool soupWaiting() const { return soupPending; }
    // Whether the dish served by the latest `advance()` went into the soup pot. A dish served
    // while the pot is still busy is not boiled, so this is not the same as `soupWaiting()`.
    bool servedBoiled() const { return lastServeBoiled; }
    // Returns true on the step the pot finishes, which is when the dish is settled and shown.
    bool tickSoup(double seconds) {
        if (soupRemaining <= 0)
            return false;
        soupRemaining = std::max(0.0, soupRemaining - seconds);
        if (soupRemaining > 0)
            return false;
        settleSoup();
        preparePot();
        dirty = true;
        return true;
    }
    // ---- staples ----------------------------------------------------------
    bool ownsStaple(int id) const {
        return id >= 0 && id < stapleCount() && inventory.owned[registry->of(plugins::Kind::staple)[id]];
    }
    // Wrapper skins are only sold once the soup pot exists, so a skin never sits in a pot
    // with no stall able to take it.
    bool wontonBlocked(int id) const { return soupRemaining > 0 && taste::isWontonSkin(id); }
    bool stapleForSale(int id) const { return id >= 0 && id < stapleCount() && !ownsStaple(id) &&
                                              (!taste::isWrapper(id) || ownsSaucepan()) && !wontonBlocked(id); }
    bool buyStaple(int id) {
        if (!stapleForSale(id) || coins < staple(id).price)
            return false;
        coins -= staple(id).price;
        inventory.ownedIds.insert(staple(id).id);
        inventory.bind();
        dirty = true;
        return true;
    }
    bool toggleStaple(int id) {
        if (!ownsStaple(id))
            return false;
        auto &items = selectedStaples.items;
        if (selectedStaples.contains(id)) {
            if (items.size() == 1)
                return false;
            items.erase(std::find(items.begin(), items.end(), id));
        } else {
            items.push_back(id);
            std::sort(items.begin(), items.end());
        }
        selectedStaples.fallback = false;
        const int current = singleStaple(potStaples);
        stapleCursor = current >= 0 ? (current + 1) % stapleCount() : 0;
        dirty = true;
        return true;
    }
    void setMode(StapleMode mode) {
        stapleMode = mode;
        dirty = true;
    }
    // A pot can enter the wok right now. Wonton skins are the only main gated at entry: they
    // have no pan-fried fallback, so they wait for the soup pot instead of a queue.
    bool stapleAdmitted(int id) const {
        return ownsStaple(id) && selectedStaples.contains(id) && !wontonBlocked(id);
    }
    bool waitingForStaple() const { return potStaples.items.empty(); }
    bool preparePot() {
        if (!waitingForStaple())
            return false;
        potStaples = nextStaples();
        if (waitingForStaple())
            return false;
        dirty = true;
        return true;
    }
    Staples nextStaples() {
        const bool wantBase = focusedStall >= 0 && stallDone(focusedStall) < taste::stallGoal[focusedStall];
        auto weight = [&](int id) {
            if (!stapleAdmitted(id))
                return 0;
            return 1 + (wantBase && taste::admits(focusedStall, id) && taste::isRiceNoodle(id) &&
                                staple(id).nonRice
                            ? 2
                            : 0);
        };
        if (stapleMode == StapleMode::ordered)
            for (int offset = 0; offset < stapleCount(); ++offset) {
                const int id = (stapleCursor + offset) % stapleCount();
                if (stapleAdmitted(id)) {
                    stapleCursor = (id + 1) % stapleCount();
                    return Staples(id);
                }
            }
        std::vector<int> weights(stapleCount());
        for (int i = 0; i < stapleCount(); ++i)
            weights[i] = weight(i);
        if (std::accumulate(weights.begin(), weights.end(), 0) == 0) {
            for (int id : selectedStaples.items) {
                if (ownsStaple(id) && wontonBlocked(id)) {
                    Staples waiting;
                    waiting.items.clear();
                    return waiting;
                }
            }
            // Keep the recovery base for a broken or unavailable selection.
            const int rice = registry->local[registry->find("core:staple/rice")];
            return Staples(rice >= 0 ? rice : 0);
        }
        return Staples(std::discrete_distribution<int>(weights.begin(), weights.end())(random));
    }
    bool hasSauce() const {
        for (int k = 0; k < ingredientCount(); ++k)
            if (isWet(k) && portions[k])
                return true;
        return false;
    }
    int season();
    void stir(int amount) {
        if (hasSauce()) {
            blend = std::min(90, blend + amount);
            dirty = true;
        }
    }
    int requiredTosses() const {
        const auto amounts = std::accumulate(portions.begin(), portions.end(), 0LL);
        return minimumTosses + int(std::min(5LL, amounts / 48));
    }
    // ---- wrapper skins ----------------------------------------------------
    bool wrapperPot() const { return taste::isWrapper(taste::potBase(potStaples)); }
    // Skins never accumulate heavy-wok progress, so a dumpling pot can be tossed until it is
    // wrapped or the player serves.
    bool heavyExempt() const { return wrapperPot(); }
    int wrapperLower() const { return panTier() == 1 ? 11 : (panTier() == 2 ? 22 : 43); }
    int wrapperUpper() const { return panTier() == 1 ? 22 : (panTier() == 2 ? 43 : 86); }
    static constexpr int cookSteps = 4;
    bool mainCooked(StaplePart part) const {
        const auto &entry = staple(part.kind);
        // Spread each batch through the pile so cooked pieces show on its surface.
        return entry.cookedArt && (part.ordinal / entry.stride) % cookSteps < mainCookTosses;
    }
    // One toss lets a few skins eat from the pot and swell into dumplings. A skin that cannot
    // reach its lower bound stays a wrapper, which still records as a soup dish.
    void wrapStep() {
        if (!wrapperPot())
            return;
        const int lower = wrapperLower(), upper = wrapperUpper();
        const long long available = taste::total(portions) - wrapSpent;
        const int skins = wrapperCount - wrapped;
        if (skins <= 0 || available < lower)
            return;
        const int feeding = int(std::min<long long>(skins, std::max<long long>(1, available / lower)));
        const int each = int(std::clamp<long long>(available / feeding, lower, upper));
        for (int i = 0; i < feeding; ++i) {
            wrapSize[wrapped] = float(each) / float(upper);
            ++wrapped;
        }
        wrapSpent += static_cast<long long>(each) * feeding;
        dirty = true;
    }
    bool advance(Action action, int completedHeavyMs = 0);
    void setHeavyProgress(int workedMs, int targetMs, bool qualified);
    bool setTraysShown(const std::set<plugins::ContentId>& selected,bool shown) {
        bool changed=false;
        for(const auto& id:selected){
            const auto h=registry->find(id);
            if(h==plugins::invalid || (*registry)[h].kind!=plugins::Kind::ingredient || !inventory.owned[h])
                continue;
            changed|=shown?inventory.shownIds.insert(id).second:inventory.shownIds.erase(id)!=0;
        }
        if(changed)refreshInventory();
        return changed;
    }
    void refreshInventory() {
        inventory.bind();
        if (!displayed(favorite))
            favorite = -1;
        if (!displayed(batchKind)) {
            batchKind = -1;
            remaining = 0;
        }
        dirty = true;
    }
    plugins::Handle purchaseFor(plugins::Handle h) const {
        const auto& item = (*registry)[h];
        if (item.free && !item.cosmeticSkinFor.empty()) {
            const auto equipment = registry->resolve(item.cosmeticSkinFor);
            if (equipment != plugins::invalid && (*registry)[equipment].kind == item.kind)
                return equipment;
        }
        return h;
    }
    bool select(plugins::Handle h) {
        h = registry->slot(h);
        if (h == plugins::invalid)
            return false;
        const auto &item = (*registry)[h];
        const bool remove = inventory.wearing(h);
        const auto purchase = purchaseFor(h);
        if (!remove && !inventory.owned[purchase]) {
            const auto& offer = (*registry)[purchase];
            if (offer.giftRegion >= 0 || coins < offer.price)
                return false;
            coins -= offer.price;
            inventory.ownedIds.insert(offer.id);
        }
        if (item.kind == plugins::Kind::ingredient) {
            if (remove)
                inventory.shownIds.erase(item.id);
            else
                inventory.shownIds.insert(item.id);
        } else
            inventory.equipped.at(item.kind) = remove ? EquippedSlots{}.at(item.kind) : item.id;
        refreshInventory();
        return true;
    }
    bool save();
    PortionBag portions{}, lastPortions{};
    InputSettings controls;
    int preferredSlot = -1, biasChance = 80, soupChance = 35;
    bool alternateSoup = false, lastDualWasSoup = false;
    int focusedStall = -1, stallPage = 0, lastSlot = -1, aromaBank = 0;
    unsigned claimedStallRewards = 0;
    std::array<int, taste::count> dishServings{};
    std::array<PortionBag, taste::count> dishFirst{};
    std::array<Staples, taste::count> dishStaples{};
    ServingReward lastReward;
    std::string missingFavorite, missingBatch, missingCursor;
    int tosses = 0, heavyWorked = 0, heavyTarget = 0;
    int mainCookTosses = 0;
    bool heavyQualified = false;
    Staples selectedStaples, potStaples, lastStaples;
    StapleMode stapleMode = StapleMode::ordered;
    int stapleCursor = 1, kitchenTab = 0;
    int favorite = -1, batchKind = -1, remaining = 0, blend = 0;
    bool discovery = false;
    double soupRemaining = 0;
    int wrapped = 0, lastWrapped = 0;
    long long wrapSpent = 0;
    std::array<float, wrapperCount> wrapSize{}, lastWrapSize{};
    bool lastBoiled = false;
    int lastBlend = 0;
    // The boiled dish judged at the toss and still cooking. It is settled when the pot
    // finishes, so it is kept apart from `last*`: a second dish served meanwhile settles on
    // its own and must not overwrite what the pot is still cooking.
    bool soupPending = false, soupDiscovery = false, lastServeBoiled = false;
    int soupSlot = -1, soupWrapped = 0, soupBlend = 0;
    PortionBag soupPortions{};
    Staples soupStaples;
    std::array<float, wrapperCount> soupWrapSize{};
    ServingReward soupReward;
    std::mt19937 random{std::random_device{}()};
    std::filesystem::path file;
    std::int64_t coins = 0;
    int progress = 0, scale = 100, x = INT_MIN, y = INT_MIN;
    kitchen::ObsMode obsMode = kitchen::ObsMode::off;
    bool paused = false, dirty = false;

  private:
    void serve(Action action, int heavyDurationMs);
    void settle(int slot, const PortionBag &amounts, const Staples &staples, ServingReward &reward,
                bool first);
    void settleSoup();
};
