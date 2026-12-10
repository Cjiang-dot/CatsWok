#include "core/plugin_loader.h"
#include "scene/layout.h"
#include <cassert>
#include <iostream>
int main(int argc, char **argv) {
    assert(argc == 2);
    Game game(std::filesystem::path(argv[1]) / "tray-profile" / "save.txt");
    assert(game.inventory.trayPositions.empty());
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
            std::vector<TrayPosition> positions;
            for (int id : layout.order) {
                assert(visited.insert(id).second);
                const auto& position=layout.positions[id];
                for(const auto& other:positions)assert(!art::trayOccupies(position,other));
                positions.push_back(position);
                const auto faces=art::trayFaces(position);
                bool hit=false;
                for(int u=0;u<10 && !hit;++u)for(int v=0;v<10 && !hit;++v){
                    const auto& face=faces[0];
                    const auto p=face[0]+(face[1]-face[0])*((u+.5f)/10)+(face[3]-face[0])*((v+.5f)/10);
                    float x = art::faceX + (p.x - art::faceX) * .92f, y = 240 + (p.y - 218) * .92f;
                    assert(x + window.offsetX > 0 && x + window.offsetX < window.width && y + window.offsetY > 0 &&
                           y + window.offsetY < window.height);
                    hit=art::hitTray(game,x,y)==id;
                }
                assert(hit);
            }
            assert(art::traysVisible(positions));
            assert(art::hitTray(game, -10000, -10000) == -1);
        }
        assert(int(visited.size()) == count);
        if(!extra){
            const art::TrayLayout layout(game);
            const int moved=layout.order.back(), other=layout.order.front();
            auto position=layout.positions[moved];position.gx+=3;position.gy-=3;position.flipped=!position.flipped;
            assert(layout.canMove(moved,position));
            assert(!layout.canMove(moved,layout.positions[other]));
            layout.saveMove(game,moved,position);
            const art::TrayLayout after(game);
            assert(after.positions[moved]==position && after.positions[other]==layout.positions[other]);
            assert(game.save());
            Game restored(game.file);
            assert(art::TrayLayout(restored).positions[moved]==position);
            game.inventory.trayPositions.clear();
            const auto shown=game.inventory.shownIds;
            std::vector<int> seasonings;
            for(int id:game.inventory.trayOrder)if(isSeasoning(id))seasonings.push_back(id);
            assert(seasonings.size()>1);
            const int first=seasonings[0],second=seasonings[1];
            game.inventory.shownIds={ingredient(first).id};game.inventory.bind();
            const auto reserved=art::traySlot(true,1);
            art::TrayLayout(game).saveMove(game,first,reserved);
            assert(game.setTraysShown({ingredient(second).id},true));
            const art::TrayLayout withNew(game);
            assert(withNew.positions[first]==reserved && !art::trayOccupies(withNew.positions[second],reserved));
            game.inventory.shownIds=shown;game.inventory.trayPositions.clear();game.inventory.bind();
        }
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
