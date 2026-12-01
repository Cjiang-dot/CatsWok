#pragma once
#include "core/session.h"
#include "kitchen_ui.h"

namespace desktop {

enum class Focus { play, kitchen, textField, menu };

// Native hosts supply key edges and the active input context. Binding values
// use the same codes as the Windows save format; no typed text is needed.
struct Controls {
    kitchen::Session& session;
    backkitchen::UI kitchen;
    unsigned heldToss = 0;
    unsigned captured = 0;

    void release(unsigned code) {
        if (code == heldToss) heldToss = 0;
        if (code == captured) captured = 0;
    }

    void cancelInput() {
        heldToss = captured = 0;
        kitchen.capturingKey = false;
    }

    void changed() {
        if (!session.game.controls.usesKeyboard() || kitchen.capturingKey) heldToss = 0;
        session.syncEquipment();
        if (session.game.dirty) session.game.save();
    }

    bool press(unsigned code, Focus focus, double now, int height) {
        auto& game = session.game;
        if (focus == Focus::textField || focus == Focus::menu) return false;
        if (focus == Focus::kitchen && kitchen.capturingKey) {
            kitchen.capturingKey = false;
            captured = code;
            if (code && code != keycode::escape) {
                game.controls.key = {code, 0, 0};
                game.dirty = true;
                kitchen.note = L"颠锅按键已设为：" + keycode::label(game.controls.key);
            } else {
                kitchen.note = L"已取消改键。";
            }
            changed();
            return true;
        }
        if (captured && code == captured) return true;
        if (game.controls.usesKeyboard() && game.controls.key.vk == code &&
            (focus == Focus::play || game.kitchenTab == 5)) {
            if (!game.paused && !heldToss) {
                heldToss = code;
                session.pressToss(now);
            }
            return true;
        }
        if (focus == Focus::kitchen) {
            if (code != keycode::left && code != keycode::up && code != keycode::right &&
                code != keycode::down && code != keycode::space && code != keycode::enter) return false;
            kitchen.key(game, code, height);
            changed();
            return true;
        }
        session.season(now);
        return true;
    }

    void click(float x, float y, int width, int height) {
        kitchen.click(session.game, x, y, width, height);
        kitchen.constrain(session.game, height);
        changed();
    }

    void scroll(int amount, int height) {
        if (!amount) return;
        if (session.game.kitchenTab == 4) {
            kitchen.flipRegion(session.game, amount > 0 ? 1 : -1);
            changed();
        } else {
            kitchen.moveScroll(session.game, amount, height);
        }
    }
};
}
