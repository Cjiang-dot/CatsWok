#pragma once
#include "core/game.h"

namespace fixture {
inline plugins::Handle handle(std::string_view id) {
    const auto h = plugins::content().find(id);
    if (h == plugins::invalid)
        throw std::runtime_error("Missing fixture asset " + std::string(id));
    return h;
}
inline int food(const char *slug) {
    return plugins::content().local.at(handle(std::string("core:ingredient/") + slug));
}
inline int base(const char *slug) {
    return plugins::content().local.at(handle(std::string("core:staple/") + slug));
}
inline void grant(Game &game, std::string id) {
    handle(id);
    game.inventory.ownedIds.insert(id);
    game.inventory.bind();
}
inline void showAll(Game &game) {
    for (auto h : game.registry->of(plugins::Kind::ingredient)) {
        const auto &id = (*game.registry)[h].id;
        game.inventory.ownedIds.insert(id);
        game.inventory.shownIds.insert(id);
    }
    game.inventory.bind();
}
inline void allStaples(Game &game) {
    game.selectedStaples.items.clear();
    for (int i = 0; i < stapleCount(); ++i) {
        game.inventory.ownedIds.insert(staple(i).id);
        game.selectedStaples.items.push_back(i);
    }
    game.inventory.bind();
}
inline bool starter(const Game &game) {
    return game.inventory.shownIds == std::set<std::string>{"core:ingredient/scallion"} &&
           !game.inventory.owned[game.foodHandle(food("egg"))] &&
           game.inventory.resolved == game.registry->defaults && game.selectedStaples == Staples(base("rice")) &&
           !game.ownsStaple(base("instant-noodles"));
}
} // namespace fixture
