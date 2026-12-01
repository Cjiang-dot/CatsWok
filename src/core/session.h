#pragma once

#include "game.h"
#include "wok_motion.h"
#include <optional>

namespace kitchen {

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

    Game game;
    Motion motion;

private:
    void awardAroma();

    double previousFrame = 0;
    double nextSave = 0;
};

}
