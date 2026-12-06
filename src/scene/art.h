#pragma once
#include "character_art.h"
#include "serving_overlay.h"

namespace art {
class SceneFrame {
    using IdleAction = kitchen::CatPose::IdleAction;

public:
    SceneFrame(Graphics& graphics, const Game& game, const Motion& motion, NoodleVisuals* noodles,
               const character::Skin& skin)
        : graphics(graphics), game(game), motion(motion), noodles(noodles), skin(skin), layout(game),
          idle(game.paused ? IdleAction::none : motion.cat.idleAction),
          idleWeight(game.paused ? 0 : motion.cat.idleWeight), idleTray(pokedTray()),
          spoonAge(float(motion.now - motion.scoopStart)), scooping(spoonAge >= 0 && spoonAge < .30f),
          brace(motion.bracePulse()) {}

    void draw() const {
        if (noodles && !game.paused)
            noodles->update(motion, game.potStaples);
        graphics.SetSmoothingMode(SmoothingModeAntiAlias);
        graphics.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        graphics.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        {
            ScopedGraphicsState backTrays(graphics);
            graphics.TranslateTransform(faceX, 240);
            graphics.ScaleTransform(.92f, .92f);
            graphics.TranslateTransform(-faceX, -218);
            drawTrays(true);
        }
        GraphicsPath face;
        drawCharacter(face);
        drawKitchen(face);
    }

private:
    Graphics& graphics;
    const Game& game;
    const Motion& motion;
    NoodleVisuals* noodles;
    const character::Skin& skin;
    const plugins::Entry& equipped(plugins::Kind kind)const{return (*game.registry)[game.inventory.slot(kind)];}
    const plugins::Entry& body()const{return equipped(plugins::Kind::character);}
    TrayLayout layout;
    IdleAction idle;
    float idleWeight;
    int idleTray;
    float spoonAge;
    bool scooping;
    float brace;

    int pokedTray() const {
        int nearestTray = -1;
        float nearest = 10000;
        if (idle == IdleAction::pokeLeft || idle == IdleAction::pokeRight) {
            const bool left = idle == IdleAction::pokeLeft;
            const kitchen::Vec root{left ? 134.f : 246.f, 186};
            for (int id : layout.order)
                if (game.displayed(id) && isSeasoning(id) == left) {
                    const float distance = (layout.trays[id].center - root).length();
                    if (distance < nearest) {
                        nearestTray = id;
                        nearest = distance;
                    }
                }
        }
        return nearestTray;
    }
    void drawTrays(bool behind) const {
        for (int id : layout.order)
            if (game.displayed(id) && (layout.trays[id].center.y < 180) == behind)
                tray(graphics, layout.trays[id], id, game.biasedIngredient(id),
                     !scooping || id != motion.scoopKind, id == idleTray ? motion.cat.idleTap : 0,
                     game.biasChance);
    }
    void drawCharacter(GraphicsPath& face) const {
        const HeadSurface head(motion, skin);
        head.outline(face);
        Matrix bodyPose;
        bodyPose.Translate(skin.points[character::seat].x, skin.points[character::seat].y);
        bodyPose.Scale(1.f + .022f * brace, 1.f - .033f * brace);
        bodyPose.Translate(-skin.points[character::seat].x, -skin.points[character::seat].y);
        {
            ScopedGraphicsState bracing(graphics);
            graphics.MultiplyTransform(&bodyPose);
            auto hat=game.inventory.slot(plugins::Kind::hat);
            dressedCat(graphics,body(),hat==plugins::invalid?nullptr:&(*game.registry)[hat],game.paused,head,face,motion.springs[0],motion.springs[1]);
        }
        face.Transform(&bodyPose);
        drawEffort(head);
    }
    void drawEffort(const HeadSurface& head) const {
        const float sweatAge = float(motion.now - motion.lastEffort);
        if (sweatAge >= 0 && sweatAge < .40f && !game.paused) {
            for (int side : {-1, 1})
                for (int n = 0; n < 2; ++n) {
                    float t = (sweatAge - n * .065f) / .33f;
                    if (t < 0 || t >= 1)
                        continue;
                    auto at = head.rim(faceX + side * 76, 82 + n * 13);
                    float x = at.X + side * (8 + 25 * t), y = at.Y - 17 * t + 11 * t * t;
                    ScopedGraphicsState droplet(graphics);
                    graphics.TranslateTransform(x, y);
                    graphics.RotateTransform(side * (55.f + n * 14));
                    graphics.ScaleTransform(1.f - .6f * t, 1.f - .6f * t);
                    image(graphics,game.registry->prop(plugins::Prop::sweat),255,10);
                }
        }
    }
    void drawKitchen(GraphicsPath& face) const {
        ScopedGraphicsState kitchenState(graphics);
        Matrix kitchenToScene;
        kitchenToScene.Translate(faceX, 240);
        kitchenToScene.Scale(.92f, .92f);
        kitchenToScene.Translate(-faceX, -218);
        graphics.MultiplyTransform(&kitchenToScene);
        kitchenToScene.Invert();
        face.Transform(&kitchenToScene);
        drawTrays(false);
        const auto& wokAppearance=equipped(plugins::Kind::wok);
        const Bowl bowl(motion, wokAppearance);
        const auto pose = motion.wokPose();
        Matrix panPose;
        panPose.Translate(pose.center.x, pose.center.y);
        panPose.Rotate(pose.angle * 57.2957795f);
        panPose.Translate(-190, -218);

        drawWok(bowl, wokAppearance, panPose);
        const float x = pose.center.x;
        const float y = pose.center.y + 28;
        drawForelegs(bowl, pose, panPose, face, x, y);
        rice(graphics, motion, game, FoodLayer::exposed, noodles);
        drawSprinkles(x, y);
        rice(graphics, motion, game, FoodLayer::inAir, noodles);
        drawWokCues(bowl, panPose, x, y);
        ServingOverlay(graphics, game, motion).draw();
    }
    void drawWok(const Bowl& bowl, const plugins::Entry& wokAppearance, Matrix& panPose) const {
        {
            ScopedGraphicsState pot(graphics);
            graphics.MultiplyTransform(&panPose);
            wokInterior(graphics, bowl, wokAppearance,motion.springs[2]);
        }
        rice(graphics, motion, game, FoodLayer::inWok, noodles);
        ScopedGraphicsState front(graphics);
        graphics.MultiplyTransform(&panPose);
        wokFront(graphics, bowl, wokAppearance,motion.springs[2]);
    }
    void drawForelegs(const Bowl& bowl, const kitchen::WokPose& pose, Matrix& panPose, GraphicsPath& face,
                      float x, float y) const {
        PointF handle = bowl.handlePoint(1.45f);
        panPose.TransformPoints(&handle, 1);
        const float shoulderShift = motion.cat.lean.value * .25f;
        auto shoulder = [&](character::Anchor a) {
            const auto at = skin.points[a];
            return PointF{faceX + (at.x - faceX) / .92f + shoulderShift, 218.f + (at.y - 240.f) / .92f};
        };
        PointF leftRoot = shoulder(character::shoulderL), rightRoot = shoulder(character::shoulderR);
        leftRoot.Y += 4.4f * brace;
        rightRoot.Y += 4.4f * brace;
        const float left = motion.cat.leftReach.value, right = motion.cat.rightReach.value;
        PointF rightGrip{246, 182};
        panPose.TransformPoints(&rightGrip, 1);
        float inspectTilt = 0;
        if (idle == IdleAction::inspectSpatula) {
            const float age = float(motion.now - motion.cat.idleStart);
            rightGrip.Y -= idleWeight * (15 + 2 * std::sin(age * 2.8f));
            inspectTilt = idleWeight * (-16 + 6 * std::sin(age * 2.3f));
        }
        {
            ScopedGraphicsState utensil(graphics);
            graphics.TranslateTransform(rightGrip.X, rightGrip.Y);
            graphics.RotateTransform(pose.angle * 57.2957795f + inspectTilt);
            spatula(graphics,equipped(plugins::Kind::spatula),motion.springs[3]);
        }
        auto leftTray = layout.trays[motion.handTray[0]].center,
             rightTray = layout.trays[motion.handTray[1]].center;
        if (scooping) {
            leftTray = layout.trays[motion.scoopKind].center;
            float t = std::clamp((spoonAge - .07f) / .18f, 0.f, 1.f);
            leftTray = leftTray + (kitchen::Vec{x - 13, y - 29} - leftTray) * t;
            leftTray.y -= 14 * std::sin(3.14159f * t);
            const float spoonScale = layout.trays[motion.scoopKind].scale;
            spoon(graphics, leftTray.x, leftTray.y, 24 * t, t < .7f, spoonScale,
                  ingredient(motion.scoopKind).color,motion.scoopKind);
            leftTray.x += 9 * spoonScale;
            leftTray.y -= 12 * spoonScale;
        }
        const float spoonReach = scooping ? std::max(left, std::min(1.f, spoonAge / .045f) *
                                                               std::clamp((.30f - spoonAge) / .05f, 0.f, 1.f))
                                          : left;
        handle.X += (leftTray.x - handle.X) * spoonReach;
        handle.Y += (leftTray.y - handle.Y) * spoonReach;
        rightGrip.X += (rightTray.x - rightGrip.X) * right;
        rightGrip.Y += (rightTray.y - rightGrip.Y) * right;
        if (idleTray >= 0) {
            const auto& box = layout.trays[idleTray];
            PointF touch{box.center.x + (box.mirrored ? -4.f : 4.f) * box.scale,
                         box.center.y - 3 + motion.cat.idleTap * 2};
            auto& grip = idle == IdleAction::pokeLeft ? handle : rightGrip;
            grip.X += (touch.X - grip.X) * idleWeight;
            grip.Y += (touch.Y - grip.Y) * idleWeight;
        }
        ScopedGraphicsState arms(graphics);
        graphics.SetClip(&face, CombineModeExclude);
        paw(graphics, handle, leftRoot, -1, body(), skin);
        paw(graphics, rightGrip, rightRoot, 1, body(), skin);
    }
    void drawSprinkles(float x, float y) const {
        // Short individual bursts overlap, so a fast typist gets a continuous rain.
        constexpr kitchen::Vec servingSpot = kitchen::servingCenter;
        for (const auto& burst : motion.rain) {
            float age = float(motion.now - burst.start);
            if (age < 0 || age > .30f || (burst.landed && !burst.forBox))
                continue;
            int id = burst.variety;
            auto origin = layout.trays[id].center;
            if (needsSpoon(id))
                origin = {x - 20, y - 34};
            int count = sprinklePieces(id);
            for (int i = 0; i < count; ++i) {
                auto piece = burst.firstPiece + i;
                auto dest =
                    wokToppingPoint(motion, piece, bottomRow(std::max(motion.landedPieces, piece + 1), 36));
                if (needsSpoon(id))
                    dest = grainPoint(motion, motion.grains[5 + i * 3]);
                if (burst.forBox)
                    dest = {servingSpot.x, servingSpot.y};
                float delay = (needsSpoon(id) ? .18f : 0.f) + i * .013f;
                float t = (age - delay) / (.30f - delay);
                if (t < 0 || t > 1)
                    continue;
                float u = 1 - t;
                morsel(graphics, id, u * origin.x + t * dest.X,
                       u * origin.y + t * dest.Y - 4 * t * u * (needsSpoon(id) ? 5 : 30),
                       kitchenPieceScale(id), (needsSpoon(id) ? 0.f : t * 100 + i * 40));
            }
        }
    }
    void drawWokCues(const Bowl& bowl, Matrix& panPose, float x, float y) const {
        const float aromaAge = float(motion.now - motion.lastAroma);
        if (aromaAge >= 0 && aromaAge < .75f) {
            for (int n = 0; n < 5; ++n) {
                float t = aromaAge / .75f;
                float xx = x - 30 + n * 15, yy = y - 50 - 24 * t - 4 * std::sin(n * 2.f);
                line(graphics, 0xF2B65D, 3 * (1 - t), xx, yy + 5, xx + 2, yy - 4, BYTE(255 * (1 - t)));
            }
            const auto aroma = msg::aromaFlash.format(motion.aromaFlash);
            ui_font::TextFont font(aroma, 15, true);
            SolidBrush gold(rgb(0xD8943E, BYTE(255 * (1 - aromaAge / .75f))));
            graphics.DrawString(aroma.c_str(), -1, &font.font, PointF(x - 25, y - 70 - aromaAge * 22), &gold);
        }
        const float fullAge = float(motion.now - motion.lastFull);
        if (fullAge >= 0 && fullAge < .65f) {
            {
                ScopedGraphicsState cue(graphics);
                graphics.MultiplyTransform(&panPose);
                graphics.TranslateTransform(std::sin(fullAge * 55) * 1.2f, 0);
                GraphicsPath rim;
                bowl.rim(rim);
                Pen flash(rgb(0xE5BD67, BYTE(200 * (1 - fullAge / .65f))), 2);
                graphics.DrawPath(&flash, &rim);
            }
            ui_font::TextFont font(msg::wokFullHint.wide(), 12, true);
            SolidBrush inkBrush(rgb(0x715B39));
            graphics.DrawString(msg::wokFullHint.wide(), -1, &font.font, PointF(x - 64, y + 48), &inkBrush);
        }
    }
};

inline void draw(Graphics& graphics, const Game& game, const Motion& motion, NoodleVisuals* noodles,
                 const character::Skin& skin) {
    SceneFrame(graphics, game, motion, noodles, skin).draw();
}
inline void draw(Graphics& g,const Game& game,const Motion& motion,NoodleVisuals* noodles=nullptr){
    draw(g,game,motion,noodles,character::selected(game));
}
}
