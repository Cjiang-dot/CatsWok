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
// Each desktop window retains its own maximum posed extent until it changes character.
class PetWindowLayout {
public:
    SceneLayout update(const Game& game,const Motion& motion){return update(game,motion,character::selected(game));}
    SceneLayout update(const Game& game, const Motion& motion, const character::Skin& skin) {
        auto body=game.inventory.slot(plugins::Kind::character),hat=game.inventory.slot(plugins::Kind::hat);
        if (previous_ != &skin || body!=body_ || hat!=hat_) {
            body_=body;hat_=hat;
            previous_ = &skin;
            envelope_ = equipmentBounds(game,skin);
        }
        const auto head = posedHeadBounds(motion, skin);
        envelope_.left = std::min(envelope_.left, head.left);
        envelope_.right = std::max(envelope_.right, head.right);
        envelope_.bottom = std::max(envelope_.bottom, head.bottom);
        // The sleeping butterfly hovers above the crown and out to one side, higher and further
        // out than any ear flick, so the frame grows while it is around and keeps that room
        // instead of clipping its wings on the window edge.
        if (motion.cat.butterfly > 0) {
            const auto *headwear = hat == plugins::invalid ? nullptr : &(*game.registry)[hat];
            const auto perch = HeadSurface(motion, skin).rim(kitchen::faceX, butterflyPerchHeight(headwear));
            envelope_.top = std::min(envelope_.top, perch.Y - 62.f);
            envelope_.right = std::max(envelope_.right, perch.X + 122.f);
        }
        // The standard frame allows a four-point ear flick above its top edge.
        const float top = envelope_.top == 0 ? -4.f : envelope_.top;
        if (head.top < top) envelope_.top = head.top;

        const double age = motion.now - motion.lastBox;
        return sceneLayout(game, age >= 0 && age < receiptDuration, envelope_);
    }

private:
    plugins::Handle body_=plugins::invalid,hat_=plugins::invalid;
    const character::Skin* previous_ = nullptr;
    character::Bounds envelope_;
};

// Standalone renderers frame one animation sequence on the calling thread.
inline SceneLayout sceneLayout(const Game& game, const Motion& motion, const character::Skin& skin) {
    thread_local PetWindowLayout framing;
    return framing.update(game, motion, skin);
}
inline SceneLayout sceneLayout(const Game& game, const Motion& motion) {
    return sceneLayout(game, motion, character::selected(game));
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

    void draw(Graphics& g, const Game& game, const Motion& motion, NoodleVisuals& noodles, int hovered,
              art::TrayLayer* trayLayer = nullptr, int rasterW = 0, int rasterH = 0) const {
        if (width <= 0 || height <= 0) return;
        const float sx = width / scene.width, sy = height / scene.height;
        {
            ScopedGraphicsState transform(g);
            g.ScaleTransform(sx, sy);
            g.TranslateTransform(float(scene.offsetX),float(scene.offsetY));
            art::draw(g, game, motion, &noodles, character::selected(game), trayLayer, rasterW, rasterH);
        }
        if (!game.displayed(hovered)) return;

        const TrayLayout layout(game);
        if (!layout.visible[hovered]) return;
        const auto tray = layout.trays[hovered];
        const float center = (scene.offsetX + faceX + (tray.center.x - faceX) * .92f) * sx;
        const float top = (scene.offsetY + 240 + (trayCorner(layout.positions[hovered]).y - 218) * .92f) * sy;
        std::wstring caption = ingredient(hovered).name;
        if (game.biasedIngredient(hovered)) {
            caption = game.preferredSlot >= 0 || game.focusedStall >= 0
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

class ObsViewport {
public:
    PetViewport update(const Game& game) {
        const auto body=game.inventory.slot(plugins::Kind::character);
        const auto hat=game.inventory.slot(plugins::Kind::hat);
        if (registry_!=game.registry.get() || body_!=body || hat_!=hat || trays_!=game.inventory.trayOrder) {
            registry_=game.registry.get();
            body_=body;
            hat_=hat;
            trays_=game.inventory.trayOrder;
            scene_=obsSceneLayout(game);
        }
        const auto scale=std::min({std::max(1.0,game.scale/100.0),8192.0/scene_.width,8192.0/scene_.height});
        return {scene_,float(std::max(1,int(std::lround(scene_.width*scale)))),
                float(std::max(1,int(std::lround(scene_.height*scale))))};
    }

private:
    const plugins::ContentRegistry* registry_=nullptr;
    plugins::Handle body_=plugins::invalid,hat_=plugins::invalid;
    std::vector<int> trays_;
    SceneLayout scene_;
};
}
