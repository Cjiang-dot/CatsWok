#include "game.h"
#include "plugin_loader.h"
#include "save_file.h"
#include <fstream>
namespace {
using namespace plugins;
using J = json_min::Value;
using json_min::require;
std::shared_ptr<const ContentRegistry> bindDirectory(const fs::path &file) {
    auto dir = file.parent_path();
    if (!hasDirectory(dir))
        initialize(dir);
    return snapshot();
}
std::string stable(const J &v, bool optional = false) {
    auto id = v.str();
    require((optional && id.empty()) || validId(id), "invalid content ID");
    return id;
}
J ids(const std::set<std::string> &set) {
    J::Array out;
    for (auto &id : set)
        out.emplace_back(id);
    return out;
}
std::set<std::string> ids(const J &v) {
    std::set<std::string> out;
    for (auto &x : v.list())
        out.insert(stable(x));
    return out;
}
int local(const std::string &id, Kind k) {
    auto &r = content();
    auto h = r.find(id);
    return h != invalid && r[h].kind == k ? r.local[h] : -1;
}
J bag(const PortionBag &p) {
    J out = J::Object{};
    for (auto &[id, n] : p.missing)
        out[id] = n;
    for (int i = 0; i < ingredientCount(); ++i)
        if (p[i])
            out[ingredient(i).id] = p[i];
    return out;
}
PortionBag bag(const J &v) {
    PortionBag p;
    for (auto &[id, x] : v.object()) {
        require(validId(id), "bad portion ID");
        int i = local(id, Kind::ingredient), n = int(x.integer(0, INT_MAX));
        if (i < 0)
            p.missing[id] = n;
        else
            p[i] = n;
    }
    return p;
}
J bases(const Staples &b) {
    auto saved = b.missing;
    if (!b.fallback)
        for (int i : b.items)
            saved.insert(staple(i).id);
    return ids(saved);
}
Staples bases(const J &v, bool allowEmpty = false) {
    Staples b;
    b.items.clear();
    for (auto &id : ids(v)) {
        int i = local(id, Kind::staple);
        if (i < 0)
            b.missing.insert(id);
        else
            b.items.push_back(i);
    }
    std::sort(b.items.begin(), b.items.end());
    if (b.items.empty() && (!allowEmpty || !b.missing.empty())) {
        b.fallback = !b.missing.empty();
        b.items.push_back(local("core:staple/rice", Kind::staple));
    }
    return b;
}
int readIndex(const J &j, Kind k, std::string &missing) {
    auto id = stable(j, true);
    int i = local(id, k);
    if (i < 0)
        missing = id;
    return i;
}
// A frozen reward, so a dish still boiling when the game closed is paid for on reopening.
ServingReward reward(const J &v) {
    ServingReward r;
    r.base = int(v.at("base").integer(0, INT_MAX));
    r.bonus = int(v.at("bonus").integer(0, INT_MAX));
    r.heavy = int(v.at("heavy").integer(0, INT_MAX));
    r.tier = int(v.at("tier").integer(0, 3));
    r.extras = int(v.at("extras").integer(0, INT_MAX));
    r.amountTier = int(v.at("amountTier").integer(0, 5));
    r.aroma = int(v.at("aroma").integer(0, INT_MAX));
    r.stall = int(v.at("stall").integer(-1, taste::stallCount - 1));
    r.slot = int(v.at("slot").integer(-1, taste::count - 1));
    return r;
}
J reward(const ServingReward &r) {
    return J::Object{{"base", r.base},   {"bonus", r.bonus},   {"heavy", r.heavy},
                     {"tier", r.tier},   {"extras", r.extras}, {"amountTier", r.amountTier},
                     {"aroma", r.aroma}, {"stall", r.stall},   {"slot", r.slot}};
}
void backup(const fs::path &file) {
    auto target = file.parent_path() / "save.legacy.bak";
    for (int i = 1; fs::exists(target); ++i)
        target = file.parent_path() / ("save.legacy." + std::to_string(i) + ".bak");
    fs::rename(file, target);
}
// Format 5 stored five regions of seven slots. Move each record to its new stall slot.
int migrateSlot(int legacy) {
    return legacy >= 0 && legacy < 35 ? taste::legacySlot[legacy] : -1;
}
unsigned migrateClaims(unsigned legacy) {
    // Old regions 0 and 3 both became the stir-fry stall; 1 the grill, 2 the griddle.
    return ((legacy & 1u) ? 1u : 0u) | ((legacy & 2u) ? 8u : 0u) | ((legacy & 4u) ? 4u : 0u) |
           ((legacy & 8u) ? 1u : 0u);
}
} // namespace
Game::Game(fs::path path, bool loadExisting) : registry(bindDirectory(path)), file(std::move(path)) {
    inventory.shownIds.insert("core:ingredient/scallion");
    inventory.bind();
    dirty = true;
    if (!loadExisting || !fs::exists(file))
        return;
    if (!fs::is_regular_file(file) || fs::file_size(file) > 32 * zip_reader::MiB)
        throw std::runtime_error(msg::invalidSaveFile.utf8());
    std::ifstream in(file, std::ios::binary);
    if (!in)
        throw std::runtime_error(msg::saveUnreadable.utf8());
    std::string data{std::istreambuf_iterator<char>(in), {}};
    in.close();
    auto first = data.find_first_not_of(" \t\r\n");
    if (first == data.npos || data[first] != '{') {
        backup(file);
        if (!save())
            throw std::runtime_error(msg::invalidSaveFile.utf8());
        return;
    }
    auto v = json_min::parse(data, true);
    const auto format = v.at("format").integer();
    if (format != 5 && format != 6) {
        backup(file);
        if (!save())
            throw std::runtime_error(msg::invalidSaveFile.utf8());
        return;
    }
    const bool legacy = format == 5;
    auto number = [&](const char *k, int lo = 0, int hi = INT_MAX) { return int(v.at(k).integer(lo, hi)); };
    inventory.ownedIds = ids(v.at("owned"));
    inventory.shownIds = ids(v.at("shown"));
    if (v.has("trayPositions")) {
        for (const auto &[id, saved] : v.at("trayPositions").object()) {
            if (!validId(id))
                continue;
            const auto &values = saved.list(4, 4);
            TrayPosition position{int(values[0].integer(-TrayPosition::gridLimit, TrayPosition::gridLimit)),
                                  int(values[1].integer(-TrayPosition::gridLimit, TrayPosition::gridLimit)),
                                  int(values[2].integer(0, TrayPosition::topLayer)), values[3].flag()};
            inventory.trayPositions.emplace(id, position);
        }
    }
    for (int i = 0; i < 4; ++i)
        inventory.equipped.at(Kind(i)) = stable(v.at("equipped").at(kinds[i]), true);
    if (inventory.equipped.character == "core:character/black-cat" &&
        registry->find("core:character/black-cat-mesh") != invalid)
        inventory.equipped.character = "core:character/black-cat-mesh";
    inventory.bind();
    coins = v.at("coins").integer(0);
    progress = number("progress", 0, batchSize);
    scale = number("scale", 65, 140);
    if (const auto* mode = std::get_if<int64_t>(&v.get("obsMode").data); mode && *mode >= 0 && *mode <= 2)
        obsMode = kitchen::ObsMode(*mode);
    x = number("x", INT_MIN);
    y = number("y", INT_MIN);
    paused = v.boolean("paused");
    heavyTarget = number("heavyTarget");
    heavyWorked = number("heavyWorked");
    heavyQualified = v.boolean("heavyQualified");
    tosses = number("tosses");
    mainCookTosses = v.has("mainCookTosses") ? number("mainCookTosses", 0, cookSteps) : 0;
    blend = number("blend", 0, 90);
    favorite = readIndex(v.at("favorite"), Kind::ingredient, missingFavorite);
    batchKind = readIndex(v.at("batch"), Kind::ingredient, missingBatch);
    remaining = number("remaining");
    portions = bag(v.at("pot"));
    lastPortions = bag(v.at("lastPot"));
    selectedStaples = bases(v.at("selected"));
    potStaples = bases(v.at("bases"), !legacy);
    lastStaples = bases(v.at("lastBases"));
    stapleCursor = std::max(0, readIndex(v.at("cursor"), Kind::staple, missingCursor));
    // Format 5 could store the removed mixed mode; it now behaves as random.
    stapleMode = StapleMode(number("mode", 0, 1));
    kitchenTab = number("tab", 0, 5);
    trayPage = number("trayPage");
    if (legacy) {
        focusedStall = migrateSlot(number("region", -1, 4));
        stallPage = std::clamp(migrateSlot(number("page", 0, 4)), 0, taste::stallCount - 1);
        lastSlot = migrateSlot(number("lastSlot", -1, 34));
        preferredSlot = migrateSlot(number("preferred", -1, 34));
        claimedStallRewards = migrateClaims(unsigned(number("claimed", 0, 31)));
    } else {
        focusedStall = number("stall", -1, taste::stallCount - 1);
        stallPage = number("page", 0, taste::stallCount - 1);
        lastSlot = number("lastSlot", -1, taste::count - 1);
        preferredSlot = number("preferred", -1, taste::count - 1);
        claimedStallRewards = unsigned(number("claimed", 0, 15));
        soupChance = number("soupChance", 0, 100);
        alternateSoup = v.boolean("alternateSoup");
        lastDualWasSoup = v.boolean("lastDualWasSoup");
        soupRemaining = v.has("soupLeft") ? double(v.at("soupLeft").integer(0, 60000)) / 1000.0 : 0.0;
        wrapped = number("wrapped", 0, wrapperCount);
        wrapSpent = v.has("wrapSpent") ? v.at("wrapSpent").integer(0, INT_MAX) : 0;
        lastWrapped = number("lastWrapped", 0, wrapperCount);
        lastBoiled = v.boolean("lastBoiled");
        // Saves written before the dark-soy tint was stored carry no such field.
        lastBlend = v.has("lastBlend") ? number("lastBlend", 0, 90) : 0;
        // Older saves may carry a shorter list, or none at all, than the current wrapper count.
        const J::Array sizes = v.has("wrapSize") ? v.at("wrapSize").list(0, wrapperCount) : J::Array{};
        const J::Array lastSizes = v.has("lastWrapSize") ? v.at("lastWrapSize").list(0, wrapperCount) : J::Array{};
        for (int i = 0; i < wrapperCount; ++i) {
            wrapSize[i] = i < int(sizes.size()) ? float(sizes[i].integer(0, 1000)) / 1000.f : 0.f;
            lastWrapSize[i] = i < int(lastSizes.size()) ? float(lastSizes[i].integer(0, 1000)) / 1000.f : 0.f;
        }
        // A dish judged but not yet paid for. Saves written before boiling deferred its
        // payout carry no such record, so they are already settled and must not pay again.
        soupPending = v.boolean("soupPending");
        if (soupPending) {
            soupSlot = number("soupSlot", -1, taste::count - 1);
            soupPortions = bag(v.at("soupPot"));
            soupStaples = bases(v.at("soupBases"));
            soupWrapped = number("soupWrapped", 0, wrapperCount);
            soupBlend = number("soupBlend", 0, 90);
            soupDiscovery = v.boolean("soupDiscovery");
            soupReward = reward(v.at("soupReward"));
            const J::Array soupSizes =
                v.has("soupWrapSize") ? v.at("soupWrapSize").list(0, wrapperCount) : J::Array{};
            for (int i = 0; i < wrapperCount; ++i)
                soupWrapSize[i] = i < int(soupSizes.size()) ? float(soupSizes[i].integer(0, 1000)) / 1000.f : 0.f;
        }
        if (v.has("soupQueue")) {
            for (const auto& saved : v.at("soupQueue").list()) {
                const int slot = int(saved.at("slot").integer(taste::dishAt(1,0), taste::dishAt(1,taste::stallSlots[1]-1)));
                SoupOrder order{slot, int(saved.at("wrapped").integer(0,wrapperCount)),
                                int(saved.at("blend").integer(0,90)), bag(saved.at("pot")),
                                bases(saved.at("bases")), {}, reward(saved.at("reward"))};
                const auto& sizes=saved.at("wrapSize").list(wrapperCount,wrapperCount);
                for(int i=0;i<wrapperCount;++i)
                    order.wrapSize[i]=float(sizes[i].integer(0,1000))/1000.f;
                soupQueue.push_back(std::move(order));
            }
        }
    }
    biasChance = biasRates[biasIndex(number("bias"))];
    aromaBank = number("aroma");
    controls.toss = TossControl(number("tossMode", 0, 2));
    controls.key = {unsigned(number("vk", 0, 65535)), unsigned(number("scan", 0, 65535)),
                    unsigned(number("flags", 0, 65535))};
    controls.mouseAdd = unsigned(number("mouse", 0, 7));
    controls.gesture = MouseGesture(number("gesture", 0, 1));
    for (auto &record : v.at("dishes").list(0, 4096)) {
        int i = int(record.at("slot").integer(0, legacy ? 34 : taste::count - 1));
        if (legacy) {
            i = migrateSlot(i);
            if (i < 0)
                continue; // The Beijing/Shanxi/Shaanxi page has no successor.
        }
        dishServings[i] = int(record.at("count").integer(1, INT_MAX));
        dishFirst[i] = bag(record.at("pot"));
        dishStaples[i] = bases(record.at("bases"));
    }
    // An earlier build saved an empty wok while the selected wonton skins were blocked.
    const bool emptyWok=potStaples.items.empty();
    if(emptyWok)potStaples=nextStaples();
    const bool resumeSoup=soupRemaining<=0 && (soupPending || !soupQueue.empty());
    if(resumeSoup)soupRemaining=.001;
    dirty=legacy || emptyWok || resumeSoup;
}
bool Game::save() {
    if (!dirty)
        return true;
    J v;
    v["format"] = 6;
    v["owned"] = ids(inventory.ownedIds);
    v["shown"] = ids(inventory.shownIds);
    J positions = J::Object{};
    for (const auto &[id, p] : inventory.trayPositions)
        positions[id] = J::Array{p.gx, p.gy, p.layer, p.flipped};
    v["trayPositions"] = std::move(positions);
    for (int i = 0; i < 4; ++i)
        v["equipped"][std::string(kinds[i])] = inventory.equipped.at(Kind(i));
    v["coins"] = coins;
    v["progress"] = progress;
    v["scale"] = scale;
    v["obsMode"] = int(obsMode);
    v["x"] = x;
    v["y"] = y;
    v["paused"] = paused;
    v["heavyTarget"] = heavyTarget;
    v["heavyWorked"] = heavyWorked;
    v["heavyQualified"] = heavyQualified;
    v["tosses"] = tosses;
    v["mainCookTosses"] = mainCookTosses;
    v["blend"] = blend;
    v["favorite"] = favorite < 0 ? missingFavorite : ingredient(favorite).id;
    v["batch"] = batchKind < 0 ? missingBatch : ingredient(batchKind).id;
    v["remaining"] = remaining;
    v["pot"] = bag(portions);
    v["lastPot"] = bag(lastPortions);
    v["selected"] = bases(selectedStaples);
    v["bases"] = bases(potStaples);
    v["lastBases"] = bases(lastStaples);
    v["cursor"] = missingCursor.empty() ? staple(stapleCursor % stapleCount()).id : missingCursor;
    v["mode"] = int(stapleMode);
    v["tab"] = kitchenTab;
    v["trayPage"] = trayPage;
    v["stall"] = focusedStall;
    v["page"] = stallPage;
    v["lastSlot"] = lastSlot;
    v["preferred"] = preferredSlot;
    v["bias"] = biasChance;
    v["soupChance"] = soupChance;
    v["alternateSoup"] = alternateSoup;
    v["lastDualWasSoup"] = lastDualWasSoup;
    v["soupLeft"] = std::int64_t(std::lround(soupRemaining * 1000));
    v["wrapped"] = wrapped;
    v["wrapSpent"] = wrapSpent;
    v["lastWrapped"] = lastWrapped;
    v["lastBoiled"] = lastBoiled;
    v["lastBlend"] = lastBlend;
    // The unpaid dish is written in the same save as its countdown, so reopening either
    // resumes the boil and pays once, or finds it already paid and does nothing.
    v["soupPending"] = soupPending;
    if (soupPending) {
        v["soupSlot"] = soupSlot;
        v["soupPot"] = bag(soupPortions);
        v["soupBases"] = bases(soupStaples);
        v["soupWrapped"] = soupWrapped;
        v["soupBlend"] = soupBlend;
        v["soupDiscovery"] = soupDiscovery;
        v["soupReward"] = reward(soupReward);
        J::Array soupSizes;
        for (int i = 0; i < wrapperCount; ++i)
            soupSizes.emplace_back(int(std::lround(soupWrapSize[i] * 1000)));
        v["soupWrapSize"] = std::move(soupSizes);
    }
    if(!soupQueue.empty()){
        J::Array queued;
        for(const auto& order:soupQueue){
            J::Array sizes;
            for(float size:order.wrapSize)sizes.emplace_back(int(std::lround(size*1000)));
            queued.emplace_back(J::Object{{"slot",order.slot},{"wrapped",order.wrapped},{"blend",order.blend},
                                          {"pot",bag(order.portions)},{"bases",bases(order.staples)},
                                          {"wrapSize",std::move(sizes)},{"reward",reward(order.reward)}});
        }
        v["soupQueue"]=std::move(queued);
    }
    J::Array sizes, lastSizes;
    for (int i = 0; i < wrapperCount; ++i) {
        sizes.emplace_back(int(std::lround(wrapSize[i] * 1000)));
        lastSizes.emplace_back(int(std::lround(lastWrapSize[i] * 1000)));
    }
    v["wrapSize"] = std::move(sizes);
    v["lastWrapSize"] = std::move(lastSizes);
    v["claimed"] = int(claimedStallRewards);
    v["aroma"] = aromaBank;
    v["tossMode"] = int(controls.toss);
    v["vk"] = int(controls.key.vk);
    v["scan"] = int(controls.key.scan);
    v["flags"] = int(controls.key.flags);
    v["mouse"] = int(controls.mouseAdd);
    v["gesture"] = int(controls.gesture);
    J::Array records;
    for (int i = 0; i < taste::count; ++i)
        if (dishServings[i])
            records.emplace_back(J::Object{{"slot", i},
                                           {"count", dishServings[i]},
                                           {"pot", bag(dishFirst[i])},
                                           {"bases", bases(dishStaples[i])}});
    v["dishes"] = std::move(records);
    if (!player_files::writeAtomic(file, v.dump(true) + "\n"))
        return false;
    dirty = false;
    return true;
}
