#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include "core/game.h"
#include "scene/art.h"
#include "scene/pet_view.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../fixture_content.h"

void require(bool pass,const char* message){if(!pass){std::fprintf(stderr,"%s\n",message);std::exit(1);}}

namespace {
struct Frame { int width=0, height=0; std::vector<unsigned> pixels; };

Frame shoot(const Game& game, const kitchen::Motion& motion, const art::SceneLayout& frame) {
    Gdiplus::Bitmap canvas(frame.width, frame.height, PixelFormat32bppPARGB);
    {
        Gdiplus::Graphics g(&canvas);
        g.Clear(art::rgb(0xF7F1E3));
        g.TranslateTransform(float(-frame.offsetX), float(-frame.offsetY));
        art::draw(g, game, motion);
        g.Flush(Gdiplus::FlushIntentionSync);
    }
    Frame out;
    out.width = frame.width;
    out.height = frame.height;
    out.pixels.resize(size_t(frame.width) * size_t(frame.height));
    Gdiplus::Rect box(0, 0, frame.width, frame.height);
    Gdiplus::BitmapData bits{};
    require(canvas.LockBits(&box, Gdiplus::ImageLockModeRead, PixelFormat32bppPARGB, &bits) == Gdiplus::Ok,
            "Cannot read the rendered frame");
    for (int y = 0; y < frame.height; ++y) {
        const auto *row = reinterpret_cast<const unsigned *>(static_cast<const BYTE *>(bits.Scan0) + size_t(y) * bits.Stride);
        std::copy(row, row + frame.width, out.pixels.begin() + size_t(y) * out.width);
    }
    canvas.UnlockBits(&bits);
    return out;
}
} // namespace

int main() {
    // The butterfly is a sleep cue, so it must not turn up while the cat is still awake, and it
    // must leave as soon as the player does something.
    kitchen::CatPose sleeping;
    for (int frame = 0; frame < 111 * 120; ++frame)
        sleeping.step(1.f / 120, (frame + 1) / 120., 0, 0, 0, false);
    require(sleeping.butterfly == 0, "The butterfly lands before the cat is fully asleep");
    for (int frame = 111 * 120; frame < 117 * 120; ++frame)
        sleeping.step(1.f / 120, (frame + 1) / 120., 0, 0, 0, false);
    require(sleeping.butterfly > .99f && sleeping.closure > .93f, "The butterfly never settles on the sleeping cat");
    for (int frame = 0; frame < 90; ++frame)
        sleeping.step(1.f / 120, 117 + frame / 120., 117, 0, 0, false);
    require(sleeping.butterfly == 0, "The butterfly stays after the player wakes the cat");

    // Headwear decides how much room the butterfly has: a hood swallows the skull, a wide brim
    // stands above it, and a bare head perches highest of all.
    plugins::Entry hood;
    hood.id = "core:hat/pumpkin-cap-mesh";
    plugins::Entry brim;
    brim.id = "core:hat/straw-hat";
    plugins::Entry crown;
    crown.id = "core:hat/crab-crown";
    require(art::butterflyPerchHeight(nullptr) == 70 && art::butterflyPerchHeight(&hood) == 30 &&
                art::butterflyPerchHeight(&brim) == 46 && art::butterflyPerchHeight(&crown) == 45,
            "A hat puts the butterfly at the wrong height");

    Gdiplus::GdiplusStartupInput startup;
    ULONG_PTR token;
    require(Gdiplus::GdiplusStartup(&token, &startup, nullptr) == Gdiplus::Ok, "Graphics startup failed");
    {
        auto root = std::filesystem::temp_directory_path() / L"CatKitchen-butterfly-check";
        std::filesystem::create_directories(root);
        Game game(root / (std::to_wstring(GetCurrentProcessId()) + L".txt"));

        kitchen::Motion waiting(19), landed(19);
        waiting.cat.sleepy = 1.f;
        landed.cat.sleepy = 1.f;
        landed.cat.butterfly = 1.f;
        const auto restFrame = art::sceneLayout(game, waiting);
        const auto framedFrame = art::sceneLayout(game, landed);
        require(framedFrame.height >= restFrame.height, "The window did not make room for the butterfly");

        const auto bare = shoot(game, waiting, framedFrame);
        const auto perched = shoot(game, landed, framedFrame);
        int different = 0, warm = 0, left = bare.width, right = -1, top = bare.height, bottom = -1;
        for (int y = 0; y < bare.height; ++y)
            for (int x = 0; x < bare.width; ++x) {
                const auto i = size_t(y) * size_t(bare.width) + size_t(x);
                if (bare.pixels[i] == perched.pixels[i])
                    continue;
                ++different;
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = std::max(bottom, y);
                const auto pixel = perched.pixels[i];
                const int r = int((pixel >> 16) & 255), g = int((pixel >> 8) & 255), b = int(pixel & 255);
                if (r >= 200 && g >= 120 && b <= 140 && r - b >= 80)
                    ++warm;
            }
        std::printf("Sleeping butterfly: %d changed pixels, %d amber, box %d,%d to %d,%d in %dx%d.\n",
                    different, warm, left, top, right, bottom, bare.width, bare.height);
        require(different > 400 && warm > 120, "The sleeping butterfly is not drawn in its amber colours");
        require(top > 0 && right < bare.width - 1 && bottom < bare.height - 1 && left > 0,
                "The sleeping butterfly is clipped by the window edge");

        // Pausing freezes the scene, so the butterfly must not be painted at all.
        game.paused = true;
        const auto pausedBare = shoot(game, waiting, framedFrame);
        const auto pausedPerched = shoot(game, landed, framedFrame);
        require(pausedBare.pixels == pausedPerched.pixels, "The butterfly is drawn while the game is paused");
    }
    Gdiplus::GdiplusShutdown(token);
    std::printf("Sleeping butterfly timing, headwear heights, amber rendering and pause handling passed.\n");
    return 0;
}
