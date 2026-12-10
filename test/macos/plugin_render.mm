#include "scene/desktop_controls.h"
#include "scene/pet_view.h"
#include <cassert>
#include <cstdio>

namespace {
struct Canvas {
    std::vector<unsigned char> rgba;
    CGContextRef context;
    macdraw::Graphics graphics{nullptr};

    Canvas(int width, int height) : rgba(size_t(width) * height * 4) {
        auto space = CGColorSpaceCreateDeviceRGB();
        context =
            CGBitmapContextCreate(rgba.data(), width, height, 8, width * 4, space, kCGImageAlphaPremultipliedLast);
        CGColorSpaceRelease(space);
        assert(context);
        CGContextTranslateCTM(context, 0, height);
        CGContextScaleCTM(context, 1, -1);
        graphics.ctx = context;
        [NSGraphicsContext saveGraphicsState];
        NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithCGContext:context flipped:YES];
    }
    ~Canvas() {
        [NSGraphicsContext restoreGraphicsState];
        CGContextRelease(context);
    }
};

void renderWardrobe(Game &game) {
    using namespace plugins;
    art::Motion motion(42);
    motion.restorePot(game.portions);
    art::NoodleVisuals noodles;
    art::PetWindowLayout layout;
    for (const auto &e : game.registry->entries)
        game.inventory.ownedIds.insert(e.id);
    for (auto kind : {Kind::character, Kind::hat, Kind::wok, Kind::spatula}) {
        for (auto h : game.registry->of(kind)) {
            const auto &e = (*game.registry)[h];
            game.inventory.equipped.at(kind) = e.id;
            game.inventory.bind();
            assert(game.inventory.slot(kind) == h);
            std::vector<unsigned char> front;
            for (float angle : {0.f, -1.f, 1.f}) {
                motion.cat.yaw.value = motion.cat.pitch.value = angle;
                auto s = layout.update(game, motion);
                Canvas c(s.width, s.height);
                art::PetViewport view{s, float(s.width), float(s.height)};
                view.draw(c.graphics, game, motion, noodles, -1);
                int ink = 0, gold = 0;
                for (size_t i = 0; i < c.rgba.size(); i += 4) {
                    ink += c.rgba[i + 3] > 128;
                    gold += c.rgba[i] > 220 && c.rgba[i + 1] > 145 && c.rgba[i + 2] < 90;
                }
                assert(ink > 5000);
                // The shark's dark inner backing must leave the black cat's gold eyes visible.
                if (angle == 0 && e.id == "core:hat/shark-hood")
                    assert(gold > 300);
                if (angle == 0)
                    front = c.rgba;
                else
                    assert(c.rgba != front);
            }
        }
        game.inventory.reset(kind);
    }
}

void manage(kitchen::Session &session) {
    using namespace plugins;
    auto &game = session.game;
    desktop::Controls controls{session};
    auto &ui = controls.kitchen;
    const std::string id = "p:9567d56f144e/alien-cat:character/alien-cat";
    assert(game.select(game.registry->find(id)));
    ui.setTab(game, 5);
    controls.click(340, 142, 820, 650);
    assert(ui.trayEditor(game));
    ui.settingsPage = 2;
    auto findPack = [&] {
        for (size_t i = 0; i < game.registry->packs.size(); ++i)
            if (game.registry->packs[i].key == "9567d56f144e/alien-cat")
                return int(i);
        return -1;
    };
    ui.packIndex = findPack();
    assert(ui.packIndex >= 0);
    controls.click(80, 496, 820, 650);
    assert(game.registry->find(id) == invalid && game.inventory.equipped.character == id);
    assert(game.inventory.slot(Kind::character) == game.registry->defaults[0]);
    ui.packIndex = findPack();
    controls.click(80, 496, 820, 650);
    assert(game.registry->find(id) != invalid && game.inventory.slot(Kind::character) == game.registry->find(id));
    controls.click(231, 190, 820, 650);
    assert(game.inventory.slot(Kind::character) == game.registry->find(id));
    for (int tab = 0; tab < 6; ++tab) {
        Canvas c(820, 650);
        ui.setTab(game, tab);
        ui.paint(c.graphics, game, 820, 650);
        assert(std::any_of(c.rgba.begin(), c.rgba.end(), [](auto x) { return x != 0; }));
    }
}
} // namespace
int main(int argc, char **argv) {
    @autoreleasepool {
        assert(argc == 2);
        auto dir = std::filesystem::path(argv[1]) / "profile";
        std::filesystem::create_directories(dir);
        kitchen::Session session(dir / "save.txt");
        renderWardrobe(session.game);
        manage(session);
        std::puts("Core Graphics wardrobe poses, headwear occlusion, kitchen tabs and live plugin reload passed.");
    }
}
