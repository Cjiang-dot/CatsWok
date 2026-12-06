#pragma once
#include "input_settings.h"
#include "inventory.h"
#include "regions.h"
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
    enum class Action { key, toss, heavyToss };
    explicit Game(std::filesystem::path path, bool loadExisting = true);
    std::shared_ptr<const plugins::ContentRegistry> registry;
    Inventory inventory;
    int trayPage = 0;
    bool displayed(int id) const { return id >= 0 && id < ingredientCount() && inventory.shown[id]; }
    plugins::Handle foodHandle(int i) const { return registry->of(plugins::Kind::ingredient).at(i); }
    int panTier() const { return inventory.wokTier; }
    int spatulaTier() const { return inventory.spatulaTier; }
    int capacity() const { return panTier() == 1 ? 48 : (panTier() == 2 ? 108 : INT_MAX); }
    bool full() const { return taste::total(portions) >= capacity(); }
    int regionDone(int r) const { return taste::completed(regionServings, r); }
    bool regionDisplayed(int r) const {
        if (r == 0)
            return true;
        for (int i = 0; i < ingredientCount(); ++i)
            if (taste::regionFor(i) == r && displayed(i))
                return true;
        return false;
    }
    bool ownsRegionIngredient(int r) const {
        for (int i = 0; i < ingredientCount(); ++i)
            if (taste::regionFor(i) == r && inventory.owned[foodHandle(i)])
                return true;
        return false;
    }
    bool claimRegion(int r) {
        if (r < 0 || r >= 5 || regionDone(r) != 7 || (claimedRegionRewards & (1u << r)))
            return false;
        claimedRegionRewards |= 1u << r;
        auto h = registry->gifts[r];
        if (h != plugins::invalid)
            inventory.ownedIds.insert((*registry)[h].id);
        inventory.bind();
        dirty = true;
        return true;
    }
    void focusRegion(int r) {
        focusedRegion = focusedRegion == r ? -1 : r;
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
            focusedRegion = -1;
        } else {
            preferredSlot = id;
            focusedRegion = id / 7;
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
        favorite = preferredSlot = focusedRegion = -1;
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
                else if (focusedRegion >= 0) {
                    const int r = focusedRegion, at = r * 7;
                    pool[i] = taste::regionFor(i) == r || (!regionServings[at + 2] && ingredient(i).egg) ||
                              (!regionServings[at + 3] && taste::vegetable(i, r != 0)) ||
                              (!regionServings[at + 5] && taste::meat(i));
                }
            }
        return pool;
    }
    bool biasedIngredient(int id) const { return id >= 0 && id < ingredientCount() && biasPool()[id]; }
    int drawIngredient();
    bool placeRegion(int r) {
        bool any = false;
        for (int i = 0; i < ingredientCount(); ++i)
            if (taste::regionFor(i) == r && inventory.owned[foodHandle(i)]) {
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
        if (focusedRegion >= 0) {
            const int r = focusedRegion, offset = r * 7;
            if (taste::regionFor(i) == r)
                weight += 3;
            if (!regionServings[offset + 2] && ingredient(i).egg)
                weight += 2;
            if (!regionServings[offset + 3] && taste::vegetable(i, r != 0))
                weight += 2;
            if (!regionServings[offset + 5] && taste::meat(i))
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
        preferredSlot = focusedRegion = -1;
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
    bool ownsStaple(int id) const {
        return id >= 0 && id < stapleCount() && inventory.owned[registry->of(plugins::Kind::staple)[id]];
    }
    bool buyStaple(int id) {
        if (id < 0 || id >= stapleCount() || ownsStaple(id) || coins < staple(id).price)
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
    Staples nextStaples() {
        if (stapleMode == StapleMode::mixed)
            return selectedStaples;
        if (stapleMode == StapleMode::ordered) {
            for (int offset = 0; offset < stapleCount(); ++offset) {
                const int id = (stapleCursor + offset) % stapleCount();
                if (selectedStaples.contains(id)) {
                    stapleCursor = (id + 1) % stapleCount();
                    return Staples(id);
                }
            }
        }
        std::vector<int> weights(stapleCount());
        for (int i : selectedStaples.items)
            weights[i] = 1 + (focusedRegion >= 0 &&
                                      (!regionServings[focusedRegion * 7 + 4] ||
                                       (preferredSlot >= 0 && preferredSlot % 7 == 4)) &&
                                      staple(i).nonRice
                                  ? 2
                                  : 0);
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
    bool advance(Action action, int completedHeavyMs = 0);
    void setHeavyProgress(int workedMs, int targetMs, bool qualified);
    bool select(plugins::Handle h) {
        h = registry->slot(h);
        if (h == plugins::invalid)
            return false;
        const auto &item = (*registry)[h];
        const bool remove = inventory.wearing(h);
        if (!inventory.owned[h]) {
            if (item.giftRegion >= 0 || coins < item.price)
                return false;
            coins -= item.price;
            inventory.ownedIds.insert(item.id);
        }
        if (item.kind == plugins::Kind::ingredient) {
            if (remove)
                inventory.shownIds.erase(item.id);
            else
                inventory.shownIds.insert(item.id);
        } else
            inventory.equipped.at(item.kind) = remove ? EquippedSlots{}.at(item.kind) : item.id;
        inventory.bind();
        if (!displayed(favorite))
            favorite = -1;
        if (!displayed(batchKind)) {
            batchKind = -1;
            remaining = 0;
        }
        dirty = true;
        return true;
    }
    bool save();
    PortionBag portions{}, lastPortions{};
    InputSettings controls;
    int preferredSlot = -1, biasChance = 80;
    int focusedRegion = -1, regionPage = 0, lastSlot = -1, aromaBank = 0;
    unsigned claimedRegionRewards = 0;
    std::array<int, taste::count> regionServings{};
    std::array<PortionBag, taste::count> regionFirst{};
    std::array<Staples, taste::count> regionStaples{};
    ServingReward lastReward;
    std::string missingFavorite, missingBatch, missingCursor;
    int tosses = 0, heavyWorked = 0, heavyTarget = 0;
    bool heavyQualified = false;
    Staples selectedStaples, potStaples, lastStaples;
    StapleMode stapleMode = StapleMode::ordered;
    int stapleCursor = 1, kitchenTab = 0;
    int favorite = -1, batchKind = -1, remaining = 0, blend = 0;
    bool discovery = false;
    std::mt19937 random{std::random_device{}()};
    std::filesystem::path file;
    std::int64_t coins = 0;
    int progress = 0, scale = 100, x = INT_MIN, y = INT_MIN;
    kitchen::ObsMode obsMode = kitchen::ObsMode::off;
    bool paused = false, dirty = false;

  private:
    void serve(Action action, int heavyDurationMs);
};
