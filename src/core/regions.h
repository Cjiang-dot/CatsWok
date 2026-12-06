#pragma once
#include "core/messages.h"
#include "economy.h"
#include <climits>

namespace taste {
constexpr int regionCount = 5, slots = 7, count = 35;
inline constexpr i18n::Message names[] = {
    msg::neighborhood, msg::spiceTrailSichuanHunanJiangxi, msg::southernCoastGuangdongHongKongFujian,
    msg::lowerYangtzeJiangsuZhejiangShanghai, msg::northernAlleysBeijingShanxiShaanxi};
inline constexpr i18n::Message shortNames[] = {msg::neighborhood, msg::spiceTrail, msg::southernCoast,
                                               msg::lowerYangtze, msg::northernAlleys};
inline constexpr i18n::Message giftNames[] = {msg::scallionSproutHood, msg::firecrackerChiliHood,
                                              msg::seasonedCantoneseWok, msg::crabHood, msg::wideHutongSpatula};
inline constexpr i18n::Message dishes[count] = {
    msg::simpleStirFry,     msg::scallionStirFry,      msg::goldenEggToss,       msg::gardenGreens,
    msg::kitchenNoodles,    msg::homestyleMeatStirFry, msg::everythingInTheWok,  msg::mildChiliStirFry,
    msg::chiliOilSizzle,    msg::hunanChiliEggs,       msg::chiliCrispGreens,    msg::jiangxiChiliSlurp,
    msg::sizzlingChiliMeat, msg::fireBreathingWok,     msg::savorySoyToss,       msg::smokySoyToss,
    msg::silkySoyEggs,      msg::oysterSauceVeg,       msg::dryChowFun,          msg::seafoodAndMeatSizzle,
    msg::midnightMarketWok, msg::garlicLardToss,       msg::garlicSizzle,        msg::velvetyEggs,
    msg::jiangnanGreens,    msg::shanghaiNianGao,      msg::jiangnanMeatAndCrab, msg::shanghaisLoadedWok,
    msg::soyVinegarToss,    msg::agedVinegarToss,      msg::hutongSoyEggs,       msg::tangyGreens,
    msg::hutongNoodles,     msg::beijingBeanSauceMeat, msg::nightMarketWok};
inline constexpr i18n::Message starterHints[] = {
    msg::plainStirFry,     msg::plentyOfScallions,      msg::addEgg, msg::vegBesidesScallions, msg::addANonRiceBase,
    msg::anyMeatOrSeafood, msg::mixedBases3ItemsOrHeavy};
inline constexpr i18n::Message flavorHints[] = {msg::anyLocalSeasoning,
                                                msg::extraLocalSeasoning,
                                                msg::localSeasoningEgg,
                                                msg::localSeasoningVeg,
                                                msg::localNonRiceBase,
                                                msg::localSeasoningMeatOrSeafood,
                                                msg::heavyLocalWokOrExtraSeasoning};
inline constexpr int basicPrices[] = {10, 12, 15, 14, 16, 22, 28}, flavorPrices[] = {14, 18, 20, 18, 26, 38, 48};
inline int regionFor(int id) {
    return ingredient(id).region;
}
inline bool vegetable(int id, bool includeScallion) {
    return ingredient(id).vegetable || (includeScallion && ingredient(id).scallion);
}
inline bool meat(int id) {
    return ingredient(id).meat;
}
inline bool desiredIngredient(int dish, int id) {
    const int region = dish / 7, slot = dish % 7;
    const bool ticket = regionFor(id) == region;
    if (slot == 0 || slot == 1 || slot == 4 || (slot == 6 && region > 0))
        return region == 0 && slot == 1 ? ingredient(id).scallion : ticket;
    if (slot == 2)
        return ingredient(id).egg || (region > 0 && ticket);
    if (slot == 3)
        return vegetable(id, region > 0) || (region > 0 && ticket);
    if (slot == 5)
        return meat(id) || (region > 0 && ticket);
    return regionFor(id) <= 0;
}
inline PortionBag iconAmounts(int dish, const PortionBag &original) {
    auto amounts = original;
    const int slot = dish % 7;
    std::vector<bool> major(ingredientCount());
    const int peak = *std::max_element(original.begin(), original.end());
    if (peak > 0)
        for (int k = 0; k < ingredientCount(); ++k)
            if (original[k] > 0)
                amounts[k] = std::max(1, int(1000LL * original[k] / peak));
    long long mainTotal = 0, otherTotal = 0;
    for (int k = 0; k < ingredientCount(); ++k) {
        const bool main = (slot == 2 && ingredient(k).egg) || (slot == 3 && vegetable(k, dish / 7 > 0)) ||
                          (slot == 5 && meat(k)) ||
                          ((slot == 0 || slot == 1 || slot == 6) && regionFor(k) == dish / 7);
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
inline long long total(const PortionBag &p) {
    return std::accumulate(p.begin(), p.end(), 0LL);
}
inline std::array<long long, regionCount> amounts(const PortionBag &p) {
    std::array<long long, regionCount> out{};
    for (int i = 0; i < ingredientCount(); ++i) {
        int r = regionFor(i);
        if (r >= 0)
            out[r] += p[i];
    }
    return out;
}
inline int completed(const std::array<int, count> &records, int region) {
    int n = 0;
    for (int s = 0; s < slots; ++s)
        n += records[region * slots + s] > 0;
    return n;
}
inline unsigned matches(int region, const PortionBag &p, const Staples &staples, bool heavy) {
    const auto a = amounts(p);
    const long long all = total(p), r = a[region];
    bool veg = false, protein = false;
    int kinds = 0;
    for (int i = 0; i < ingredientCount(); ++i)
        if (p[i] > 0) {
            veg |= vegetable(i, region != 0);
            protein |= meat(i);
            ++kinds;
        }
    const bool nonRice =
        std::any_of(staples.items.begin(), staples.items.end(), [](int i) { return staple(i).nonRice; });
    long long onion = 0, eggs = 0;
    for (int i = 0; i < ingredientCount(); ++i) {
        if (ingredient(i).scallion)
            onion += p[i];
        if (ingredient(i).egg)
            eggs += p[i];
    }
    bool conditions[slots]{};
    if (region == 0) {
        conditions[0] = true;
        conditions[1] = onion >= 12 || (all > 0 && 100LL * onion >= all * 35);
        conditions[2] = eggs > 0;
        conditions[3] = veg;
        conditions[4] = nonRice;
        conditions[5] = protein;
        conditions[6] = stapleNumber(staples) > 1 || kinds >= 3 || heavy;
    } else {
        conditions[0] = r >= 1;
        conditions[1] = r >= 14 || (all > 0 && r * 100 >= all * 35);
        conditions[2] = r >= 1 && eggs > 0;
        conditions[3] = r >= 1 && veg;
        conditions[4] = r >= 1 && nonRice;
        conditions[5] = r >= 1 && protein;
        conditions[6] = (heavy && r >= 15) || (r >= 24 && r * 100 >= all * 70);
    }
    unsigned bits = 0;
    for (int s = 0; s < slots; ++s)
        if (conditions[s])
            bits |= 1u << s;
    return bits;
}
inline int pickSlot(int region, unsigned bits, const std::array<int, count> &records) {
    for (bool missing : {true, false})
        for (int s = slots - 1; s >= 0; --s)
            if ((bits & (1u << s)) && (!missing || records[region * slots + s] == 0))
                return region * slots + s;
    return region * slots;
}
inline int choose(const PortionBag &p, const Staples &staples, bool heavy, int focused,
                  const std::array<int, count> &records, int preferred = -1) {
    const auto a = amounts(p);
    const auto strong = a[1] + a[2] + a[3] + a[4], all = total(p);
    std::array<bool, regionCount> candidates{};
    candidates[0] = strong == 0 || strong * 100 < all * 15;
    for (int r = 1; r < regionCount; ++r)
        candidates[r] = a[r] > 0;
    if (preferred >= 0 && preferred < count && candidates[preferred / 7] &&
        (matches(preferred / 7, p, staples, heavy) & (1u << (preferred % 7))))
        return preferred;
    if (focused >= 0 && focused < regionCount && candidates[focused])
        return pickSlot(focused, matches(focused, p, staples, heavy), records);
    int best = -1;
    bool bestNew = false;
    // Flavor regions precede the starter region on equal amounts.
    for (int r : {1, 2, 3, 4, 0})
        if (candidates[r]) {
            const auto bits = matches(r, p, staples, heavy);
            const int slot = pickSlot(r, bits, records);
            const bool fresh = records[slot] == 0;
            if (best < 0 || (fresh && !bestNew) || (fresh == bestNew && a[r] > a[best])) {
                best = r;
                bestNew = fresh;
            }
        }
    if (best < 0)
        best = 0;
    return pickSlot(best, matches(best, p, staples, heavy), records);
}
inline int base(int id) {
    return id < slots ? basicPrices[id % slots] : flavorPrices[id % slots];
}
inline int bonus(int id) {
    return id < slots ? (id % slots < 5 ? 15 : 25) : (id % slots < 5 ? 20 : 35);
}
} // namespace taste
