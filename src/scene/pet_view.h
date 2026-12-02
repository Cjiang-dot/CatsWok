#pragma once
#include "core/messages.h"
#include "art.h"

namespace art {

inline character::Bounds posedHeadBounds(const Motion& motion,const character::Skin& skin){
    character::Bounds bounds;
    const HeadSurface head(motion,skin);
    const auto& ink=skin.paints[character::head]->layers[0];
    const float brace=motion.bracePulse();
    const auto seat=skin.points[character::seat];
    character::includePath(bounds,ink,[&](float x,float y){
        const auto p=head.artRim(x,y);
        return character::Point{p.X+(p.X-seat.x)*.022f*brace,p.Y-(p.Y-seat.y)*.033f*brace};
    },1.f+(ink.stroke==svg_asset::none?0.f:ink.width*.511f));
    return bounds;
}
inline SceneLayout sceneLayout(const Game& game,const Motion& motion,const character::Skin& skin=character::active()){
    const double age = motion.now - motion.lastBox;
    const bool receipt=age>=0 && age<receiptDuration;
    // The standard stage has a four-point top bleed for an ear flick at full tilt.
    // Preserve that framing for every master. Beyond it, keep the complete posed
    // outline and retain the extra space when the character returns to rest.
    static const character::Skin* previous=nullptr;
    static character::Bounds envelope;
    if(previous!=&skin){previous=&skin;envelope=skin.window;}
    const auto posed=posedHeadBounds(motion,skin);
    envelope.left=std::min(envelope.left,posed.left);envelope.right=std::max(envelope.right,posed.right);
    envelope.bottom=std::max(envelope.bottom,posed.bottom);
    if(posed.top<(envelope.top==0?-4.f:envelope.top))envelope.top=posed.top;
    return sceneLayout(game,receipt,envelope);
}

// The host supplies its drawing area and pointer in the same pixel or point units.
struct PetViewport {
    SceneLayout scene;
    float width, height;

    kitchen::Vec scenePoint(float x, float y) const {
        return {x * scene.width / std::max(1.f, width) - scene.offsetX,
                y * scene.height / std::max(1.f, height) - scene.offsetY};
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
        g.TranslateTransform(float(scene.offsetX),float(scene.offsetY));
        art::draw(g, game, motion, &noodles);
        g.Restore(state);
        if (!game.displayed(hovered)) return;

        const auto tray = TrayLayout(game.equipped).trays[hovered];
        const float center = (scene.offsetX + faceX + (tray.center.x - faceX) * .92f) * sx;
        const float top = (scene.offsetY + 240 + (tray.center.y - 15 * tray.scale - 218) * .92f) * sy;
        std::wstring caption = catalog[hovered].name.wide();
        if (game.biasedIngredient(hovered)) {
            caption = game.preferredSlot >= 0 || game.focusedRegion >= 0
                ? msg::groupTrayPreference.format(caption, game.biasChance)
                : msg::singleTrayPreference.format(caption, game.biasChance);
        }
        ui_font::TextFont font(caption,std::max(14.f,15.f*sy),true);
        RectF bounds;
        g.MeasureString(caption.c_str(), -1, &font.font, PointF(0, 0), &bounds);
        const float w = std::ceil(bounds.Width) + 12, h = std::ceil(bounds.Height) + 4;
        const float x = std::clamp(center - w / 2, 2.f, std::max(2.f, width - w - 2));
        const float y = std::max(2.f, top - h - 4);
        roundBox(g, 0x433B34, x, y, w, h, 7);
        SolidBrush label(rgb(0xFFF8E9));
        g.DrawString(caption.c_str(), -1, &font.font, PointF(x + 6, y + 2), &label);
    }
};
}
