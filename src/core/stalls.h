#pragma once
#include "core/messages.h"
#include "economy.h"
#include <climits>
#include <string_view>

namespace taste {

// The cookbook is four street-food stalls. Dish indices run stall by stall:
// stir-fry 0-14, hot soup 15-22, griddle 23-29, grill 30-36.
constexpr int stallCount = 4, count = 37;
inline constexpr int stallFirst[] = {0, 15, 23, 30};
inline constexpr int stallSlots[] = {15, 8, 7, 7};
// Collection thresholds. The stir-fry stall's extra pan-fried dumpling slot is not counted.
inline constexpr int stallGoal[] = {14, 8, 7, 7};

inline int stallOf(int dish) {
    int s = stallCount - 1;
    while (s > 0 && dish < stallFirst[s])
        --s;
    return s;
}
inline int slotOf(int dish) { return dish - stallFirst[stallOf(dish)]; }
inline int dishAt(int stall, int slot) { return stallFirst[stall] + slot; }

inline constexpr i18n::Message names[] = {msg::stirFryStall, msg::soupStall, msg::griddleStall,
                                          msg::grillStall};
inline constexpr i18n::Message shortNames[] = {msg::stirFryStallShort, msg::soupStallShort,
                                               msg::griddleStallShort, msg::grillStallShort};
inline constexpr i18n::Message giftNames[] = {msg::giftStirFryStall, msg::giftSoupStall,
                                              msg::giftGriddleStall, msg::giftGrillStall};
inline constexpr i18n::Message dishes[count] = {
    msg::plainRice,          msg::scallionSaltRice,  msg::eggFriedRice,       msg::gardenFriedRice,
    msg::porkFriedRice,      msg::shrimpFriedRice,    msg::houseFriedRice,     msg::garlicNoodleToss,
    msg::lardNoodleToss,     msg::eggChowFun,         msg::greensRiceCake,     msg::porkRiceNoodle,
    msg::crabFriedNoodles,   msg::signatureNoodles,   msg::panFriedDumplings,  msg::clearSoupNoodles,
    msg::richSoupVermicelli, msg::eggDropSoup,        msg::greensRiceSoup,     msg::threeSeafoodSoup,
    msg::wontonSoup,         msg::boiledDumplings,    msg::houseSoupPot,       msg::soyGriddle,
    msg::sauceGriddleFry,    msg::griddleEggs,        msg::oysterGriddleGreens, msg::griddleSquid,
    msg::griddleBeef,        msg::signatureGriddle,   msg::mildSkewers,        msg::chiliOilSkewers,
    msg::spicySkeweredEggs,  msg::spicySkeweredGreens, msg::seafoodSkewers,    msg::charcoalBeef,
    msg::fireSignatureSkewers};
inline constexpr i18n::Message hints[count] = {
    msg::hintRice,          msg::hintScallionSalt,   msg::hintEgg,             msg::hintVeg,
    msg::hintMeat,          msg::hintSeafood,        msg::hintRiceSignature,   msg::hintNoodle,
    msg::hintGarlicLard,    msg::hintEgg,            msg::hintVeg,             msg::hintMeat,
    msg::hintSeafood,       msg::hintNoodleSignature, msg::hintPanFriedDumpling, msg::hintSoupBase,
    msg::hintSoupFlavor,    msg::hintEgg,            msg::hintVeg,             msg::hintSeafood,
    msg::hintWonton,        msg::hintBoiledDumpling, msg::hintSignature,       msg::hintGriddleBase,
    msg::hintGriddleFlavor, msg::hintEgg,            msg::hintVeg,             msg::hintSeafood,
    msg::hintBeefCube,      msg::hintSignature,      msg::hintGrillBase,       msg::hintGrillFlavor,
    msg::hintEgg,           msg::hintVeg,            msg::hintSeafood,         msg::hintBeefCube,
    msg::hintSignature};

// Old 35-slot saves map slot by slot; the Beijing/Shanxi/Shaanxi page has no successor.
inline constexpr int legacySlot[35] = {0,  1,  2,  3,  4,  5,  6,  30, 31, 32, 33, 34, 35, 36,
                                       23, 24, 25, 26, 27, 28, 29, 7,  8,  9,  10, 11, 12, 13,
                                       -1, -1, -1, -1, -1, -1, -1};

// Seasoning group ids live on the plugin entries: 0 stir-fry rice half, 1 stir-fry noodle half,
// 2 griddle, 3 grill, 4 hot soup.
inline int seasoningStall(int group) {
    return group < 0 ? -1 : (group < 2 ? 0 : (group == 4 ? 1 : group));
}
inline int stallSeasoning(int stall, bool riceHalf) {
    return stall == 0 ? (riceHalf ? 0 : 1) : (stall == 1 ? 4 : stall);
}

// Topping classes. The vegetable whitelist is matched by content ID on purpose: the plugin
// "vegetable" tag also covers cilantro, pickled beans and preserved mustard, which own no slot.
inline bool isSlug(int id, std::string_view slug) {
    const auto &full = ingredient(id).id;
    const std::string_view tail = ":ingredient/";
    if (full.size() < tail.size() + slug.size() ||
        std::string_view(full).substr(full.size() - tail.size() - slug.size(), tail.size()) != tail)
        return false;
    return std::string_view(full).substr(full.size() - slug.size()) == slug;
}
inline bool isVegetable(int id) {
    return isSlug(id, "sprouts") || isSlug(id, "cabbage") || isSlug(id, "greens") ||
           isSlug(id, "chinese-chive");
}
inline bool isEgg(int id) { return ingredient(id).egg; }
inline bool isMeatTopping(int id) { return ingredient(id).meat && !ingredient(id).seafood; }
inline bool isSeafoodTopping(int id) { return ingredient(id).seafood; }
inline bool isBeefTopping(int id) { return isSlug(id, "beef") || isSlug(id, "offal"); }

// Main ingredients: 0 rice/noodle, 1 wrapper skin, 2 non-staple main.
inline bool isRiceNoodle(int s) { return staple(s).stapleKind == 0; }
inline bool isWrapper(int s) { return staple(s).stapleKind == 1; }
inline bool isSide(int s) { return staple(s).stapleKind == 2; }
inline bool isWontonSkin(int s) { return staple(s).wrapperType == 1; }
inline bool isDumplingSkin(int s) { return staple(s).wrapperType == 2; }
inline bool isRiceBase(int s) { return isRiceNoodle(s) && !staple(s).nonRice; }

// A pot holds exactly one main ingredient.
inline int potBase(const Staples &s) { return s.items.empty() ? 0 : s.items.front(); }

inline long long total(const PortionBag &p) {
    return std::accumulate(p.begin(), p.end(), 0LL);
}
inline long long seasoningPortions(const PortionBag &p, int group) {
    long long n = 0;
    for (int i = 0; i < ingredientCount(); ++i)
        if (p[i] && ingredient(i).seasonGroup == group)
            n += p[i];
    return n;
}

// Which stall can take this pot at all, before any soup-pot gate.
inline bool admits(int stall, int base) {
    if (stall == 0)
        return isRiceNoodle(base) || isDumplingSkin(base);
    if (stall == 1)
        return isRiceNoodle(base) || isWrapper(base);
    return isSide(base) && staple(base).stapleStall == stall;
}

// One bit per slot of `stall`. `soupOpen` carries the cross-stall gate: the hot soup stall only
// takes a pot while the soup pot is owned and idle.
inline unsigned matches(int stall, const PortionBag &p, const Staples &staples, bool heavy,
                        bool soupOpen = false) {
    const int base = potBase(staples);
    if (!admits(stall, base))
        return 0;
    if (isWrapper(base))
        heavy = false; // Skins never accumulate heavy-wok progress, so they never serve heavy.
    const long long all = total(p);
    bool egg = false, veg = false, meat = false, seafood = false, beef = false;
    for (int i = 0; i < ingredientCount(); ++i)
        if (p[i] > 0) {
            egg |= isEgg(i);
            veg |= isVegetable(i);
            meat |= isMeatTopping(i);
            seafood |= isSeafoodTopping(i);
            beef |= isBeefTopping(i);
        }
    bool conditions[15]{};
    if (stall == 0) {
        if (isDumplingSkin(base)) {
            // Pan-fried dumplings: the skin alone decides, toppings never move the slot.
            conditions[14] = true;
        } else {
            const bool riceHalf = isRiceBase(base);
            const long long r = seasoningPortions(p, riceHalf ? 0 : 1);
            const int at = riceHalf ? 0 : 7;
            conditions[at + 0] = true;
            conditions[at + 1] = r >= 14 || (all > 0 && r * 100 >= all * 35);
            conditions[at + 2] = egg;
            conditions[at + 3] = veg;
            conditions[at + 4] = meat;
            conditions[at + 5] = seafood;
            conditions[at + 6] = (heavy && r >= 15) || (r >= 24 && r * 100 >= all * 70);
        }
    } else if (stall == 1) {
        if (!soupOpen)
            return 0;
        const long long r = seasoningPortions(p, 4);
        const bool rich = r >= 14 || (all > 0 && r * 100 >= all * 35);
        conditions[1] = rich;
        conditions[2] = egg;
        conditions[3] = veg;
        conditions[4] = seafood;
        if (isRiceNoodle(base)) {
            conditions[0] = true;
            conditions[7] = (heavy && r >= 15) || (r >= 24 && r * 100 >= all * 70);
        } else {
            // Skins own their own slot and only reach the signature through the seasoning path.
            conditions[isWontonSkin(base) ? 5 : 6] = true;
            conditions[7] = r >= 24 && r * 100 >= all * 70;
        }
    } else {
        const long long r = seasoningPortions(p, stallSeasoning(stall, false));
        conditions[0] = true;
        conditions[1] = r >= 14 || (all > 0 && r * 100 >= all * 35);
        conditions[2] = egg;
        conditions[3] = veg;
        conditions[4] = seafood;
        conditions[5] = beef;
        conditions[6] = (heavy && r >= 15) || (r >= 24 && r * 100 >= all * 70);
    }
    unsigned bits = 0;
    for (int s = 0; s < stallSlots[stall]; ++s)
        if (conditions[s])
            bits |= 1u << s;
    return bits;
}

// The slot a main ingredient falls back to when no stall can take the pot.
inline int homeSlot(int base) {
    if (isWontonSkin(base))
        return dishAt(1, 5);
    if (isDumplingSkin(base))
        return dishAt(0, 14);
    if (isSide(base))
        return dishAt(staple(base).stapleStall, 0);
    return 0;
}

inline int pickSlot(int stall, unsigned bits, const std::array<int, count> &records) {
    for (bool missing : {true, false})
        for (int s = stallSlots[stall] - 1; s >= 0; --s)
            if ((bits & (1u << s)) && (!missing || records[stallFirst[stall] + s] == 0))
                return stallFirst[stall] + s;
    return stallFirst[stall];
}

// `soupDraw` resolves the cross-stall draw when both the stir-fry and hot soup stalls can take
// the pot; the caller rolls it against the soup-pot chance setting.
inline int choose(const PortionBag &p, const Staples &staples, bool heavy, int focused,
                  const std::array<int, count> &records, int preferred = -1, bool soupOpen = false,
                  bool soupDraw = false, int requiredStall = -1) {
    const int base = potBase(staples);
    if (isWrapper(base))
        heavy = false;
    auto bitsFor = [&](int stall) {
        return requiredStall < 0 || stall == requiredStall ? matches(stall, p, staples, heavy, soupOpen) : 0u;
    };
    if (preferred >= 0 && preferred < count) {
        const int stall = stallOf(preferred);
        if ((bitsFor(stall) & (1u << slotOf(preferred))))
            return preferred;
    }
    if (focused >= 0 && focused < stallCount && bitsFor(focused))
        return pickSlot(focused, bitsFor(focused), records);
    const bool stir = bitsFor(0) != 0, soup = bitsFor(1) != 0;
    int stall = -1;
    if (stir && soup)
        stall = soupDraw ? 1 : 0;
    else if (stir)
        stall = 0;
    else if (soup)
        stall = 1;
    else
        for (int s : {2, 3})
            if (bitsFor(s))
                stall = s;
    if (stall < 0)
        return homeSlot(base);
    return pickSlot(stall, bitsFor(stall), records);
}

// Which toppings the bias sampler should favour when the player targets one dish.
inline bool desiredIngredient(int dish, int id) {
    const int stall = stallOf(dish), slot = slotOf(dish);
    const auto &e = ingredient(id);
    if (stall == 0) {
        if (slot == 14)
            return false; // Skins take no toppings of their own.
        const bool mine = e.seasonGroup == (slot < 7 ? 0 : 1);
        switch (slot % 7) {
        case 2:
            return e.egg || mine;
        case 3:
            return isVegetable(id) || mine;
        case 4:
            return isMeatTopping(id) || mine;
        case 5:
            return isSeafoodTopping(id) || mine;
        default:
            return mine;
        }
    }
    const bool mine = e.seasonGroup == stallSeasoning(stall, false);
    switch (slot) {
    case 2:
        return e.egg || mine;
    case 3:
        return isVegetable(id) || mine;
    case 4:
        return isSeafoodTopping(id) || mine;
    case 5:
        return (stall != 1 && isBeefTopping(id)) || mine;
    default:
        return mine;
    }
}

inline PortionBag iconAmounts(int dish, const PortionBag &original) {
    auto amounts = original;
    std::vector<bool> major(ingredientCount());
    const int peak = *std::max_element(original.begin(), original.end());
    if (peak > 0)
        for (int k = 0; k < ingredientCount(); ++k)
            if (original[k] > 0)
                amounts[k] = std::max(1, int(1000LL * original[k] / peak));
    long long mainTotal = 0, otherTotal = 0;
    for (int k = 0; k < ingredientCount(); ++k) {
        const bool main = desiredIngredient(dish, k);
        major[k] = main;
        if (main && amounts[k] > 0)
            amounts[k] *= 3;
        if (main)
            mainTotal += amounts[k];
        else
            otherTotal += amounts[k];
    }
    if (mainTotal > 0 && otherTotal * 2 > mainTotal)
        for (int k = 0; k < ingredientCount(); ++k)
            if (major[k] && amounts[k] > 0)
                amounts[k] = int((amounts[k] * otherTotal * 2 + mainTotal - 1) / mainTotal);
    return amounts;
}

inline int completed(const std::array<int, count> &records, int stall) {
    int n = 0;
    for (int s = 0; s < stallSlots[stall]; ++s) {
        if (stall == 0 && s == 14)
            continue; // The extra pan-fried dumpling slot stays outside the threshold.
        n += records[stallFirst[stall] + s] > 0;
    }
    return n;
}

inline constexpr int basicPrices[] = {10, 12, 15, 14, 16, 22, 28};
inline constexpr int flavorPrices[] = {14, 18, 20, 18, 26, 38, 48};
// The stir-fry stall keeps its two halves: the rice half is the starter price list, and its extra
// pan-fried dumpling slot pays the top flavour price. The hot soup stall has eight slots, so its two
// wrapper dishes share the specialty price and its signature pot takes the top one.
inline int priceSlot(int id) {
    const int stall = stallOf(id), s = slotOf(id);
    if (stall == 0)
        return s < 7 ? s : (s == 14 ? 6 : s - 7);
    if (stall == 1)
        return s < 5 ? s : (s < 7 ? 5 : 6);
    return s;
}
inline bool starterHalf(int id) { return stallOf(id) == 0 && slotOf(id) < 7; }
inline int base(int id) {
    return starterHalf(id) ? basicPrices[priceSlot(id)] : flavorPrices[priceSlot(id)];
}
inline int bonus(int id) {
    const int k = priceSlot(id);
    return starterHalf(id) ? (k < 5 ? 15 : 25) : (k < 5 ? 20 : 35);
}

} // namespace taste
