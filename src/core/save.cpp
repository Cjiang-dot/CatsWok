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
Staples bases(const J &v) {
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
    if (b.items.empty()) {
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
void backup(const fs::path &file) {
    auto target = file.parent_path() / "save.legacy.bak";
    for (int i = 1; fs::exists(target); ++i)
        target = file.parent_path() / ("save.legacy." + std::to_string(i) + ".bak");
    fs::rename(file, target);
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
    if (v.at("format").integer() != 5) {
        backup(file);
        if (!save())
            throw std::runtime_error(msg::invalidSaveFile.utf8());
        return;
    }
    auto number = [&](const char *k, int lo = 0, int hi = INT_MAX) { return int(v.at(k).integer(lo, hi)); };
    inventory.ownedIds = ids(v.at("owned"));
    inventory.shownIds = ids(v.at("shown"));
    for (int i = 0; i < 4; ++i)
        inventory.equipped.at(Kind(i)) = stable(v.at("equipped").at(kinds[i]), true);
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
    blend = number("blend", 0, 90);
    favorite = readIndex(v.at("favorite"), Kind::ingredient, missingFavorite);
    batchKind = readIndex(v.at("batch"), Kind::ingredient, missingBatch);
    remaining = number("remaining");
    portions = bag(v.at("pot"));
    lastPortions = bag(v.at("lastPot"));
    selectedStaples = bases(v.at("selected"));
    potStaples = bases(v.at("bases"));
    lastStaples = bases(v.at("lastBases"));
    stapleCursor = std::max(0, readIndex(v.at("cursor"), Kind::staple, missingCursor));
    stapleMode = StapleMode(number("mode", 0, 2));
    kitchenTab = number("tab", 0, 5);
    trayPage = number("trayPage");
    focusedRegion = number("region", -1, 4);
    regionPage = number("page", 0, 4);
    lastSlot = number("lastSlot", -1, taste::count - 1);
    preferredSlot = number("preferred", -1, taste::count - 1);
    biasChance = biasRates[biasIndex(number("bias"))];
    claimedRegionRewards = unsigned(number("claimed", 0, 31));
    aromaBank = number("aroma");
    controls.toss = TossControl(number("tossMode", 0, 2));
    controls.key = {unsigned(number("vk", 0, 65535)), unsigned(number("scan", 0, 65535)),
                    unsigned(number("flags", 0, 65535))};
    controls.mouseAdd = unsigned(number("mouse", 0, 7));
    controls.gesture = MouseGesture(number("gesture", 0, 1));
    for (auto &record : v.at("dishes").list(0, taste::count)) {
        int i = int(record.at("slot").integer(0, taste::count - 1));
        regionServings[i] = int(record.at("count").integer(1, INT_MAX));
        regionFirst[i] = bag(record.at("pot"));
        regionStaples[i] = bases(record.at("bases"));
    }
    dirty = false;
}
bool Game::save() {
    if (!dirty)
        return true;
    J v;
    v["format"] = 5;
    v["owned"] = ids(inventory.ownedIds);
    v["shown"] = ids(inventory.shownIds);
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
    v["region"] = focusedRegion;
    v["page"] = regionPage;
    v["lastSlot"] = lastSlot;
    v["preferred"] = preferredSlot;
    v["bias"] = biasChance;
    v["claimed"] = int(claimedRegionRewards);
    v["aroma"] = aromaBank;
    v["tossMode"] = int(controls.toss);
    v["vk"] = int(controls.key.vk);
    v["scan"] = int(controls.key.scan);
    v["flags"] = int(controls.key.flags);
    v["mouse"] = int(controls.mouseAdd);
    v["gesture"] = int(controls.gesture);
    J::Array records;
    for (int i = 0; i < taste::count; ++i)
        if (regionServings[i])
            records.emplace_back(J::Object{{"slot", i},
                                           {"count", regionServings[i]},
                                           {"pot", bag(regionFirst[i])},
                                           {"bases", bases(regionStaples[i])}});
    v["dishes"] = std::move(records);
    if (!player_files::writeAtomic(file, v.dump(true) + "\n"))
        return false;
    dirty = false;
    return true;
}
