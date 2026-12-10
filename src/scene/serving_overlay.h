#pragma once
#include "kitchen_art.h"
#include "key_label.h"

namespace art {
inline constexpr float receiptDuration = 6.f;

class ServingOverlay {
public:
    ServingOverlay(Graphics& graphics, const Game& game, const Motion& motion)
        : graphics(graphics), game(game), motion(motion) {}

    void draw() const {
        const float age = float(motion.now - motion.lastBox);
        if (age >= 0 && age < receiptDuration && game.lastSlot >= 0 &&
            !(motion.isHeavy() && motion.heavyWorked > 0)) {
            drawReceipt(age);
        } else if (motion.isHeavy()) {
            drawHeavyProgress();
        } else if (game.waitingForStaple()) {
            const auto message=msg::wontonSoupBusy.wide();
            ui_font::TextFont font(message,11,true);
            RectF measured;
            graphics.MeasureString(message,-1,&font.font,PointF(0,0),&measured);
            const float x=(art::width-measured.Width)*.5f;
            roundBox(graphics,0x504238,x-8,303,measured.Width+16,27,7);
            SolidBrush ink(rgb(0xFFF9EB));
            graphics.DrawString(message,-1,&font.font,PointF(x,309),&ink);
        } else if (game.progress || motion.landedPieces || game.controls.usesKeyboard()) {
            drawCookingProgress();
        }
    }

private:
    Graphics& graphics;
    const Game& game;
    const Motion& motion;
    static constexpr auto servingSpot = kitchen::servingCenter;

    void drawReceipt(float boxing) const {
        ScopedGraphicsState receipt(graphics);
        graphics.TranslateTransform(servingSpot.x, servingSpot.y);
        {
            ScopedGraphicsState dish(graphics);
            const auto pop = servingPop(boxing);
            graphics.TranslateTransform(0, 33);
            graphics.ScaleTransform(pop.x, pop.y);
            graphics.TranslateTransform(0, -33);
            servedDish(graphics, &game.lastPortions, &motion.boxedToppings, game.lastStaples, 11,
                       game.lastWrapped, game.lastBoiled, float(game.lastBlend));
        }
        servingCounts(graphics, game.lastPortions);
        const auto& paid = game.lastReward;
        const std::wstring name =
            msg::dishPayout.format(std::wstring(taste::dishes[game.lastSlot]),
                                   paid.total());
        std::vector<std::wstring> lines{msg::dishBasePrice.format(paid.base)};
        if (paid.extras)
            lines.push_back(msg::bonusAmount.format(addOnNames[paid.amountTier], paid.extras));
        if (paid.heavy)
            lines.push_back(msg::bonusAmount.format(heavyRewardNames[paid.tier], paid.heavy));
        if (paid.aroma)
            lines.push_back(msg::aromaBonus.format(paid.aroma));
        if (paid.bonus)
            lines.push_back(msg::discoveryBonus.format(paid.bonus));
        if (paid.completedStalls)
            lines.push_back(msg::regionGiftReady.wide());
        ui_font::TextFont title(name, 13, true);
        RectF titleBounds, detailBounds;
        graphics.MeasureString(name.c_str(), -1, &title.font, PointF(0, 0), &titleBounds);
        float longest = titleBounds.Width;
        for (const auto& row : lines) {
            ui_font::TextFont detail(row, 10.5f, true);
            graphics.MeasureString(row.c_str(), -1, &detail.font, PointF(0, 0), &detailBounds);
            longest = std::max(longest, detailBounds.Width);
        }
        const float width = std::clamp(longest + 16, 164.f, 352.f);
        roundBox(graphics, 0x504238, -width / 2, 35, width, 27 + 17.f * lines.size(), 8);
        StringFormat format;
        format.SetTrimming(StringTrimmingEllipsisCharacter);
        SolidBrush label(rgb(0xFFF9EB)), gold(rgb(0xFFDA8A));
        graphics.DrawString(name.c_str(), -1, &title.font, RectF(-width / 2 + 6, 36, width - 12, 21), &format,
                            &label);
        for (size_t n = 0; n < lines.size(); ++n) {
            ui_font::TextFont detail(lines[n], 10.5f, true);
            graphics.DrawString(lines[n].c_str(), -1, &detail.font,
                                RectF(-width / 2 + 8, 59 + 17.f * n, width - 16, 18), &format, &gold);
        }
        const float life = paid.tier == 1 ? .9f : (paid.tier == 2 ? 1.1f : 1.4f);
        if (paid.tier > 0 && boxing < life) {
            const int count = paid.tier == 1 ? 8 : (paid.tier == 2 ? 14 : 22);
            const float t = boxing / life;
            for (int n = 0; n < count; ++n) {
                float a = n * 2.39996f, xx = std::cos(a) * (62 + 35 * t),
                      yy = -8 - std::abs(std::sin(a)) * 27 - 36 * t + 14 * t * t;
                float radius = (n % 3 + 2.f) * (1 - t * .7f);
                ScopedGraphicsState sparkle(graphics);
                graphics.TranslateTransform(xx, yy);
                if (paid.tier == 3)
                    graphics.RotateTransform(t * 140 + n * 17.f);
                const auto& source=game.registry->prop(plugins::Prop::sparkle);auto asset=source.svg.get();
                graphics.ScaleTransform(radius, radius);
                if(!asset)image(graphics,source,BYTE(255*(1-t)),2);else svg_asset::renderPaint(graphics, *asset, BYTE(255 * (1 - t)),
                                       [&](std::size_t, unsigned c) { return n % 2 ? 0xFFF3CBu : c; });
            }
        }
    }

    struct HeavyPrompt {
        std::wstring title;
        std::wstring status;
    };

    HeavyPrompt heavyPrompt(int tenths) const {
        const bool ready = motion.awaitingHeavyToss();
        const bool finishing = motion.finishingHeavyToss();
        if (!ready && finishing)
            return {msg::heavyWokTossing.wide(), msg::servingOnTheCatch.wide()};
        const auto control = finishing ? TossControl::mouse : game.controls.toss;
        if (control == TossControl::both) {
            if (ready)
                return {msg::heavyWokTossAgain.wide(),
                        msg::flickOrPressKeyToServe.format(keycode::label(game.controls.key))};
            return {msg::shakeOrHoldTossKey.format(keycode::label(game.controls.key)),
                    msg::shakeOrHoldSecondsRemaining.format(tenths / 10, tenths % 10)};
        }
        if (control != TossControl::mouse) {
            if (ready)
                return {msg::releaseAndTapToToss.wide(),
                        msg::pressKeyToServe.format(keycode::label(game.controls.key))};
            return {msg::holdTossKeyToCharge.format(keycode::label(game.controls.key)),
                    msg::holdSecondsRemaining.format(tenths / 10, tenths % 10)};
        }
        if (ready)
            return {msg::heavyWokTossAgain.wide(), msg::pushOutThenSnapBack.wide()};
        return {msg::heavyWokShakeFast.wide(), msg::shakeSecondsRemaining.format(tenths / 10, tenths % 10)};
    }

    void drawHeavyProgress() const {
        const bool keyMode = game.controls.usesKeyboard(), both = game.controls.toss == TossControl::both;
        const float w = both ? 320.f : (keyMode ? 260.f : 174.f);
        const float duration = motion.heavyTarget > 0 ? motion.heavyTarget : motion.heavySeconds();
        const float fraction = std::clamp(motion.heavyWorked / duration, 0.f, 1.f);
        roundBox(graphics, 0x504238, servingSpot.x - w / 2, servingSpot.y - 10, w, 51, 8);
        SolidBrush label(rgb(0xFFF2CA));
        const int tenths = int(std::ceil(std::max(0.f, duration - motion.heavyWorked) * 10));
        const auto [title, status] = heavyPrompt(tenths);
        ui_font::TextFont font(title, 13, true);
        graphics.DrawString(title.c_str(), -1, &font.font,
                            PointF(servingSpot.x - w / 2 + 7, servingSpot.y - 8), &label);
        roundBox(graphics, 0x756458, servingSpot.x - w / 2 + 8, servingSpot.y + 15, w - 16, 8, 4);
        if (fraction > 0)
            roundBox(graphics, 0xFFCF71, servingSpot.x - w / 2 + 8, servingSpot.y + 15,
                     std::max(4.f, (w - 16) * fraction), 8, 4);
        ui_font::TextFont detail(status, 11, true);
        graphics.DrawString(status.c_str(), -1, &detail.font,
                            PointF(servingSpot.x - w / 2 + 7, servingSpot.y + 25), &label);
    }

    void drawCookingProgress() const {
        const int needed = game.requiredTosses();
        std::wstring hint;
        if (game.progress == Game::batchSize)
            hint = msg::tossesUntilServing.format(std::max(1, needed - game.tosses));
        else
            hint = msg::tossAndCookingProgress.format(std::min(needed, game.tosses), needed, game.progress);
        if (game.controls.usesKeyboard())
            hint = (game.controls.toss == TossControl::both
                        ? msg::mouseAndKeyTossHint.format(keycode::label(game.controls.key), hint)
                        : msg::keyTossHint.format(keycode::label(game.controls.key), hint));
        ui_font::TextFont font(hint, 13, true);
        float w = 16.f + std::accumulate(hint.begin(), hint.end(), 0.f, [](float sum, wchar_t c) {
                      return sum + (c >= 0x3000 ? 13.f : 7.8f);
                  });
        roundBox(graphics, 0x504238, servingSpot.x - w / 2, servingSpot.y - 10, w, 23, 8);
        SolidBrush label(rgb(0xFFF2CA));
        graphics.DrawString(hint.c_str(), -1, &font.font,
                            PointF(servingSpot.x - w / 2 + 6, servingSpot.y - 9), &label);
    }
};
}
