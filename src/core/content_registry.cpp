#include "i18n.h"
#include "plugin_loader.h"
namespace plugins {
using json_min::require;
Version::Version(std::string_view s) {
    for (int i = 0; i < 3; ++i) {
        auto n = s.find('.');
        auto part = s.substr(0, n);
        require((i == 2) == (n == s.npos) && part.size() && part.size() <= 9 &&
                    (part.size() == 1 || part.front() != '0'),
                "expected major.minor.patch");
        for (char c : part) {
            require(c >= '0' && c <= '9', "invalid version");
            parts[i] = parts[i] * 10 + unsigned(c - '0');
        }
        if (i != 2)
            s.remove_prefix(n + 1);
    }
}
std::string Version::str() const {
    return std::to_string(parts[0]) + "." + std::to_string(parts[1]) + "." + std::to_string(parts[2]);
}
void ContentRegistry::add(const std::vector<Entry> &batch) {
    // Validate the entire transaction before assigning any handles.
    std::set<std::string> incoming, targets;
    for (auto &e : batch) {
        require(!ids.count(e.id) && incoming.insert(e.id).second, "duplicate content " + e.id);
        if (!e.target.empty()) {
            auto h = resolve(e.target);
            require(h != invalid && entries[h].kind == e.kind, "missing override target " + e.target);
            require(targets.insert(entries[h].id).second, "duplicate override " + e.target);
        }
    }
    for (auto &e : batch) {
        const auto h = Handle(entries.size());
        const auto target = resolve(e.target);
        ids.emplace(e.id, h);
        entries.push_back(e);
        slots.push_back(target == invalid ? h : target);
        if (target == invalid) {
            if (e.id == "core:character/black-cat")
                baseRig = e.rig;
            if(e.id=="core:wok/iron")baseWok=e.art;
            groups[size_t(e.kind)].push_back(h);
        } else {
            auto &item = entries[target];
            auto stable = item.id;
            const auto gift = item.giftRegion;
            item = e;
            item.id = std::move(stable);
            item.giftRegion = gift;
            item.free = !item.price && gift < 0;
        }
    }
}
void ContentRegistry::finish(bool game) {
    props.fill(invalid);
    gifts.fill(invalid);
    local.resize(entries.size(), -1);
    for (auto &group : groups)
        for (int i = 0; i < int(group.size()); ++i) {
            auto h = group[i];
            local[h] = i;
            int r = entries[h].giftRegion;
            if (r >= 0)
                gifts.at(r) = h;
        }
    for (Handle h = 0; h < entries.size(); ++h)
        local[h] = local[slot(h)];
    for (size_t i = 0; i < props.size(); ++i)
        props[i] = find(std::string("core:prop/") + propIds[i]);
    auto blackCat = find("core:character/black-cat-mesh");
    if (blackCat == invalid)
        blackCat = find("core:character/black-cat");
    defaults = {blackCat, invalid, find("core:wok/iron"), find("core:spatula/steel")};
    if (game)
        require(bool(baseRig), "missing core character rig");
    if (!game)
        return;
    for (auto h : props)
        require(h != invalid, "core.catplugins missing a scene prop");
    for (int i : {0, 2, 3})
        require(defaults[i] != invalid, "core.catplugins missing default equipment");
    require(find("core:staple/rice") != invalid && !of(Kind::ingredient).empty(), "core.catplugins missing food");
}
static std::shared_ptr<const ContentRegistry> current;
bool hasDirectory(const fs::path &dir) {
    return current && current->directory == dir;
}
void install(std::shared_ptr<const ContentRegistry> r) {
    require(bool(r), "empty registry");
    current = std::move(r);
}
void initialize(const fs::path &user) {
    install(discover(builtinDirectory(), user, i18n::preferences()));
}
const ContentRegistry &content() {
    if (!current)
        initialize({});
    return *current;
}
std::shared_ptr<const ContentRegistry> snapshot() {
    content();
    return current;
}
} // namespace plugins
