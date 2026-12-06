#pragma once

#include "game.h"
#include "obs_stream.h"
#include "wok_motion.h"
#include <optional>

namespace kitchen {

inline constexpr int windowScales[] = {65, 80, 100, 120, 140};

struct FrameInput {
    Vec pointerDelta{};
    std::optional<Vec> gazeFromEyes;
    bool tossKeyHeld = false;
};

// A single cooking session drives every desktop host. Time is monotonic seconds,
// pointer deltas are desktop points, and gaze is in unscaled scene coordinates.
class Session {
public:
    explicit Session(std::filesystem::path saveFile);

    void startClock(double now);
    void syncEquipment();
    void season(double now);
    void pressToss(double now);
    bool step(double now, const FrameInput& input);
    bool restart(double now);
    bool reload(const std::vector<plugins::Preference>& changes);
    void togglePause(double now);
    void setScale(int percent);
    bool setObsMode(ObsMode mode, bool canHide);
    void setWindowPosition(int x, int y);
    bool preferIngredient(int id);

    Game game;
    Motion motion;
    ObsStream obs;

private:
    void awardAroma();

    double previousFrame = 0;
    double nextSave = 0;
};

}
