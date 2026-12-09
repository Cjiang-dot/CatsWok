#include "core/game.h"
#include "core/plugin_loader.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace plugins;
static std::string read(const fs::path &file) {
    std::ifstream in(file);
    return {std::istreambuf_iterator<char>(in), {}};
}
int main(int argc, char **argv) {
    assert(argc == 2);
    auto dir = fs::path(argv[1]) / "profile";
    fs::create_directories(dir);
    auto file = dir / "save.txt", pack = dir / "addon.catplugins";
    std::ofstream(file) << "format 4\ncoins 99\n";
    Game fresh(file);
    assert(fresh.coins == 0 && read(dir / "save.legacy.bak").find("coins 99") != std::string::npos);
    auto archive = zip_reader::store(
        {{"manifest.json",
          R"({"format":1,"author":{"name":"Example","url":"https://example.org"},"pack":{"id":"extra","version":"1.0.0","license":"MIT","name":"title"},"hats":[{"id":"blue","mode":"svg-pair","front":"assets/test.svg","name":"title","price":12}],"ingredients":[{"id":"berry","name":"title","morsel":"assets/test.svg","tags":["vegetable"],"tasteStall":"griddle"}],"staples":[{"id":"bread","name":"title","icon":"assets/test.svg","morsel":"assets/test.svg"}]})"},
         {"strings/en-US.yaml", "title: Blue"},
         {"assets/test.svg",
          R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 2 2"><path fill="#445599" d="M 0 0 L 1 1 Z"/></svg>)"}});
    std::ofstream(pack, std::ios::binary) << archive;
    initialize(dir);
    auto prefix = "p:" + Author("Example", "https://example.org").packKey("extra") + ":";
    auto hat = prefix + "hat/blue", berry = prefix + "ingredient/berry", bread = prefix + "staple/bread";
    {
        Game game(file);
        game.coins = 20;
        assert(game.select(content().find(hat)));
        assert(game.coins == 8);
        auto i = content().local.at(content().find(berry));
        game.portions[i] = 6;
        game.potStaples = Staples(content().local.at(content().find(bread)));
        assert(taste::seasoningStall(ingredient(i).seasonGroup) == 2 && ingredient(i).vegetable);
        assert(game.save());
    }
    fs::rename(pack, dir / "disabled");
    initialize(dir);
    {
        Game game(file);
        assert(game.inventory.slot(Kind::hat) == invalid && game.inventory.equipped.hat == hat &&
               game.inventory.ownedIds.count(hat));
        assert(game.potStaples.fallback);
        game.coins++;
        game.dirty = true;
        assert(game.save());
    }
    assert(read(file).find(berry) != std::string::npos);
    json_min::parse(read(file), true);
    fs::rename(dir / "disabled", pack);
    initialize(dir);
    Game back(file);
    assert(back.coins == 9 && back.inventory.slot(Kind::hat) == content().find(hat));
    assert(back.portions[content().local.at(content().find(berry))] == 6);
    assert(staple(singleStaple(back.potStaples)).id == bread);
    std::cout << "Save backup, dynamic food and equipment restoration passed\n";
}
