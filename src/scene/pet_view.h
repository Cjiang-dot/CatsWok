#pragma once
#include "core/messages.h"
#include "art.h"

namespace art {

inline SceneLayout sceneLayout(const Game& game, const Motion& motion) {
    const double age = motion.now - motion.lastBox;
    return sceneLayout(game, age >= 0 && age < receiptDuration);
}

// The host supplies its drawing area and pointer in the same pixel or point units.
struct PetViewport {
    SceneLayout scene;
    float width, height;

    kitchen::Vec scenePoint(float x, float y) const {
        return {x * scene.width / std::max(1.f, width) - scene.offsetX,
                y * scene.height / std::max(1.f, height)};
    }

    kitchen::Vec gaze(float x, float y) const {
        const auto point = scenePoint(x, y);
        return {point.x - faceX, point.y - eyeY};
    }

    int ingredientAt(const Game& game, float x, float y) const {
        if (x < 0 || y < 0 || x >= width || y >= height) return -1;
        const auto point = scenePoint(x, y);
        return hitTray(game, point.x, point.y);
    }

    void draw(Graphics& g, const Game& game, const Motion& motion, NoodleVisuals& noodles, int hovered) const {
        if (width <= 0 || height <= 0) return;
        const float sx = width / scene.width, sy = height / scene.height;
        const auto state = g.Save();
        g.ScaleTransform(sx, sy);
        g.TranslateTransform(float(scene.offsetX), 0);
        art::draw(g, game, motion, &noodles);
        g.Restore(state);
        if (!game.displayed(hovered)) return;

        const auto tray = TrayLayout(game.equipped).trays[hovered];
        const float center = (scene.offsetX + faceX + (tray.center.x - faceX) * .92f) * sx;
        const float top = (240 + (tray.center.y - 15 * tray.scale - 218) * .92f) * sy;
        std::wstring caption = catalog[hovered].name.wide();
        if (game.biasedIngredient(hovered)) {
            caption = game.preferredSlot >= 0 || game.focusedRegion >= 0
                ? msg::groupTrayPreference.format(caption, game.biasChance)
                : msg::singleTrayPreference.format(caption, game.biasChance);
        }
        FontFamily family(ui_font::name());
        Font font(&family, std::max(14.f, 15.f * sy), ui_font::style(true), UnitPixel);
        RectF bounds;
        g.MeasureString(caption.c_str(), -1, &font, PointF(0, 0), &bounds);
        const float w = std::ceil(bounds.Width) + 12, h = std::ceil(bounds.Height) + 4;
        const float x = std::clamp(center - w / 2, 2.f, std::max(2.f, width - w - 2));
        const float y = std::max(2.f, top - h - 4);
        roundBox(g, 0x433B34, x, y, w, h, 7);
        SolidBrush label(rgb(0xFFF8E9));
        g.DrawString(caption.c_str(), -1, &font, PointF(x + 6, y + 2), &label);
    }
};
}
