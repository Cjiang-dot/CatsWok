#pragma once
#include "food_catalog.h"

struct EquippedSlots {
    std::string character = "core:character/black-cat-mesh", hat, wok = "core:wok/iron", spatula = "core:spatula/steel";
    std::string &at(plugins::Kind k) {
        switch (k) {
        case plugins::Kind::character:
            return character;
        case plugins::Kind::hat:
            return hat;
        case plugins::Kind::wok:
            return wok;
        case plugins::Kind::spatula:
            return spatula;
        default:
            throw std::logic_error("invalid slot");
        }
    }
};
struct TrayPosition {
    static constexpr int gridLimit = 36, topLayer = 8;
    int gx = 0, gy = 0, layer = 0;
    bool flipped = false;
    bool valid() const {
        return gx >= -gridLimit && gx <= gridLimit && gy >= -gridLimit && gy <= gridLimit &&
               layer >= 0 && layer <= topLayer;
    }
    bool operator==(const TrayPosition& other) const {
        return gx == other.gx && gy == other.gy && layer == other.layer && flipped == other.flipped;
    }
};
struct Inventory {
    std::set<std::string> ownedIds, shownIds;
    std::map<plugins::ContentId, TrayPosition> trayPositions;
    EquippedSlots equipped;
    std::array<plugins::Handle, 4> resolved{};
    std::vector<bool> owned, shown;
    static constexpr int traysPerPage = 48;
    std::vector<int> trayOrder, pageOf;
    int wokTier = 1, spatulaTier = 1;
    void bind() {
        using namespace plugins;
        auto &r = content();
        owned.assign(r.entries.size(), false);
        shown.assign(ingredientCount(), false);
        wokTier = spatulaTier = 1;
        for (auto &id : ownedIds)
            if (auto h = r.resolve(id); h != invalid)
                owned[h] = true;
        for (plugins::Handle h = 0; h < r.entries.size(); ++h) {
            if (r.slot(h) != h)
                continue;
            auto &e = r[h];
            if (e.free) {
                owned[h] = true;
                ownedIds.insert(e.id);
            }
            if (!owned[h] || !e.cosmeticSkinFor.empty())
                continue;
            if (e.kind == Kind::wok)
                wokTier = std::max(wokTier, 1 + e.tier);
            if (e.kind == Kind::spatula)
                spatulaTier = std::max(spatulaTier, 1 + e.tier);
        }
        for (auto &id : shownIds)
            if (auto h = r.resolve(id); h != invalid && owned[h] && r[h].kind == Kind::ingredient)
                shown[r.local[h]] = true;
        trayOrder.clear();
        pageOf.assign(shown.size(), -1);
        for (int i = 0; i < int(shown.size()); ++i)
            if (shown[i])
                trayOrder.push_back(i);
        std::stable_sort(trayOrder.begin(), trayOrder.end(), [](int a, int b) {
            return ingredient(a).trayOrder < ingredient(b).trayOrder;
        });
        for (int i = 0; i < int(trayOrder.size()); ++i)
            pageOf[trayOrder[i]] = i / traysPerPage;
        for (plugins::Handle h = 0; h < r.entries.size(); ++h)
            owned[h] = owned[r.slot(h)];
        for (size_t i = 0; i < 4; ++i) {
            auto k = Kind(i);
            auto h = r.resolve(equipped.at(k));
            resolved[i] = h != invalid && r[h].kind == k && owned[h] ? h : r.defaults[i];
        }
    }
    plugins::Handle slot(plugins::Kind kind) const { return resolved.at(size_t(kind)); }
    bool wearing(plugins::Handle h) const {
        auto &r = plugins::content();
        h = r.slot(h);
        auto k = r[h].kind;
        return k == plugins::Kind::ingredient ? shown[r.local[h]] : slot(k) == h;
    }
    void reset(plugins::Kind k) {
        equipped.at(k) = EquippedSlots{}.at(k);
        bind();
    }
};
