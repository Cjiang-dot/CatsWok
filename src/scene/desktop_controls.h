#pragma once
#include "core/messages.h"
#include "kitchen_ui.h"
#include "plugin_folder.h"
#include "player_tools.h"
#include <set>

namespace desktop {

enum class Focus { play, kitchen, textField, menu };

struct Controls {
    kitchen::Session& session;
    backkitchen::UI kitchen;
    std::optional<TossKey> captured;

    // Device and physical key identify independently held keyboards.
    using KeyId = std::pair<std::uintptr_t, unsigned>;
    std::set<KeyId> held;

    static KeyId identity(const TossKey& key, std::uintptr_t device) {
        const unsigned physical = key.scan ? 0x10000u | (key.scan << 3) | (key.flags & 6) : key.vk;
        return {device, physical};
    }

    void release(TossKey key, std::uintptr_t device) {
        held.erase(identity(key, device));
        releaseCapture(key);
    }
    void release(unsigned code, std::uintptr_t device = 0) { release({code,0,0}, device); }
    bool releaseCapture(TossKey key) {
        if (!captured || !captured->matches(key.vk, key.scan, key.flags)) return false;
        captured.reset();
        return true;
    }
    void removeDevice(std::uintptr_t device) {
        for (auto it = held.begin(); it != held.end();) {
            if (it->first == device) it = held.erase(it);
            else ++it;
        }
    }
    void cancelInput() {
        held.clear();
        captured.reset();
        kitchen.capturingKey = false;
        kitchen.cancelPointer();
    }
    void changed() {
        if (!session.game.controls.usesKeyboard() || kitchen.capturingKey) held.clear();
        session.syncEquipment();
        if (session.game.dirty) session.game.save();
    }
    void openPanel(double now) {
        cancelInput();
        session.motion.season(now, -1);
    }

    bool capture(TossKey key) {
        if (!kitchen.capturingKey) return false;
        if (!key.vk || key.vk >= 255) {
            kitchen.note = msg::invalidTossKeyHint.wide();
            return true;
        }
        held.clear();
        captured = key;
        kitchen.capturingKey = false;
        if (key.vk == keycode::escape) {
            kitchen.note = msg::tossKeyUnchanged.wide();
        } else {
            session.game.controls.key = key;
            session.game.dirty = true;
            kitchen.note = msg::tossKeySet.format(keycode::label(key));
        }
        changed();
        return true;
    }
    bool acceptsToss(Focus focus) const {
        return !kitchen.capturingKey && !captured && !kitchen.trayMode(session.game) &&
            (focus == Focus::play || (focus == Focus::kitchen && session.game.kitchenTab == 5));
    }
    bool isTossKey(TossKey key) const {
        const auto& settings = session.game.controls;
        return settings.usesKeyboard() && settings.key.matches(key.vk, key.scan, key.flags);
    }
    bool holdingToss(Focus focus) const { return !held.empty() && acceptsToss(focus); }

    // A host with separate raw and window event streams can dispatch the two
    // halves independently. Hosts with a single stream use press().
    bool playKey(TossKey key, std::uintptr_t device, Focus focus, double now) {
        if (kitchen.capturingKey || captured || kitchen.trayMode(session.game) || (focus != Focus::play && focus != Focus::kitchen)) return false;
        if (isTossKey(key) && acceptsToss(focus)) {
            if (!session.game.paused && held.insert(identity(key, device)).second) session.pressToss(now);
            return true;
        }
        if (focus != Focus::play) return false;
        session.season(now);
        return true;
    }
    bool navigate(TossKey key, int height) {
        if (capture(key) || captured || (isTossKey(key) && acceptsToss(Focus::kitchen))) return true;
        const unsigned code = key.vk;
        if (code != keycode::left && code != keycode::up && code != keycode::right &&
            code != keycode::down && code != keycode::space && code != keycode::enter && code != keycode::escape) return false;
        if(code==keycode::escape)return kitchen.exitTrayMode(session.game);
        kitchen.key(session.game, code, height);
        changed();
        return true;
    }
    bool press(unsigned code, Focus focus, double now, int height, std::uintptr_t device = 0) {
        const TossKey key{code,0,0};
        if (playKey(key, device, focus, now)) return true;
        return focus == Focus::kitchen && navigate(key, height);
    }
    void mouseButton(unsigned bit, Focus focus, double now) {
        if (focus == Focus::play && !kitchen.capturingKey && !kitchen.trayMode(session.game) && (session.game.controls.mouseAdd & bit))
            session.season(now);
    }
    bool click(float x, float y, int width, int height) {
        const bool updated = kitchen.click(session.game, x, y, width, height);
        if(std::exchange(kitchen.folderRequested,false)&&!openFolder(session.game.registry->directory))kitchen.note=msg::pluginOpenError.wide();
        if(std::exchange(kitchen.reloadRequested,false)){
            cancelInput();
            bool ok=session.reload(std::exchange(kitchen.pending,{}));
            kitchen.note=ok?msg::pluginReady.wide():msg::pluginFailure.wide();
            kitchen.scroll=kitchen.focus=kitchen.detailPage=0;
        }
        kitchen.constrain(session.game, height);
        changed();
        return updated;
    }
    bool pointerUp(float x,float y,int width,int height,double now) {
        if(!kitchen.pointerUp(session.game,x,y,width,height,now))return click(x,y,width,height);
        changed();return true;
    }
    bool flipAlbumPage(int amount) {
        if (!amount || session.game.kitchenTab != 4) return false;
        kitchen.flipStall(session.game, amount > 0 ? 1 : -1);
        changed();
        return true;
    }
    void scroll(int amount, int height) {
        if (amount && !flipAlbumPage(amount)) kitchen.moveScroll(session.game, amount, height);
    }
    void togglePause(double now) {
        cancelInput();
        session.togglePause(now);
    }
    template<class Confirm>
    kitchen::ToolResult tool(kitchen::ToolAction action, double now, Confirm confirmRestart) {
        auto result = kitchen::applyTool(session, action, now, confirmRestart);
        if (result == kitchen::ToolResult::applied && action == kitchen::ToolAction::restart) {
            cancelInput();
            kitchen = {};
        }
        return result;
    }
};
}
