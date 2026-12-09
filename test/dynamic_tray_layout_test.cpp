#include "core/plugin_loader.h"
#include "scene/layout.h"
#include <cassert>
#include <iostream>
int main(int argc, char **argv) {
    assert(argc == 2);
    Game game(std::filesystem::path(argv[1]) / "tray-profile" / "save.txt");
    auto original = plugins::snapshot();
    const int baseCount = int(original->of(plugins::Kind::ingredient).size());
    for (int extra : {0, 9, 41}) {
        const int count = baseCount + extra;
        auto r = std::make_shared<plugins::ContentRegistry>(*original);
        for (int i = baseCount; i < count; ++i) {
            auto item = r->at(plugins::Kind::ingredient, 0);
            item.id = "core:ingredient/extra-" + std::to_string(i);
            item.seasoning = i % 2;
            r->add({item});
        }
        r->finish(true);
        plugins::install(r);
        game.registry = r;
        for (auto h : r->of(plugins::Kind::ingredient)) {
            game.inventory.ownedIds.insert((*r)[h].id);
            game.inventory.shownIds.insert((*r)[h].id);
        }
        game.inventory.bind();
        auto broadcast = art::obsSceneLayout(game);
        assert(broadcast.height - broadcast.offsetY >= 520);
        std::set<int> visited;
        for (int page = 0; page < (count + 47) / 48; ++page) {
            game.trayPage = page;
            art::TrayLayout layout(game);
            auto window = art::sceneLayout(game);
            const auto output = art::obsSceneLayout(game);
            assert(output.width == broadcast.width && output.height == broadcast.height &&
                   output.offsetX == broadcast.offsetX && output.offsetY == broadcast.offsetY);
            assert(layout.pages == (count + 47) / 48 && layout.order.size() <= 48);
            for (int id : layout.order) {
                assert(visited.insert(id).second);
                auto p = layout.trays.at(id).center;
                float x = art::faceX + (p.x - art::faceX) * .92f, y = 240 + (p.y - 218) * .92f;
                assert(x + window.offsetX > 0 && x + window.offsetX < window.width && y + window.offsetY > 0 &&
                       y + window.offsetY < window.height);
                assert(art::hitTray(game, x, y) == id);
            }
            assert(art::hitTray(game, -10000, -10000) == -1);
        }
        assert(int(visited.size()) == count);
        if (count > art::TrayLayout::capacity) {
            game.trayPage = 0;
            game.portions = PortionBag{};
            game.batchKind = game.inventory.trayOrder.back();
            game.remaining = 1;
            assert(!art::TrayLayout(game).visible[game.batchKind]);
            assert(game.season() == game.batchKind);
            assert(art::TrayLayout(game).visible[game.batchKind]);
        }
    }
    std::cout << "Tray paging and picking passed for the real pantry plus 9 and 41 extra items\n";
}
