#pragma once

// IRaceCars over the app's one car (PhysicsSession's car 0): what
// RaceManager reads of and does to a CarAvatar, from the ported pieces.
// Not ported, given as the CarAvatar constructor leaves them: the black
// flag (false), the physics state's isRetired (false), the compound short
// name (empty), CarAvatar::isConnected (true offline), the mandatory-pit
// reset's lockControlsUntilTime / resetPenalty (penalties not ported).
// setControlsLock is recorded: the app keeps the measured brake 1 until
// the ESC menu's Drive (start_game), as before.

#include "camera_mode_start.h"
#include "physics_session.h"
#include "race_cars.h"

namespace oac::app {

class PhysicsRaceCars : public IRaceCars {
public:
    PhysicsRaceCars(PhysicsSession& s, std::string guiName) : s_(s), guiName_(std::move(guiName)) {}
    int count() const override { return 1; }
    RaceCarInfo info(int) const override {
        RaceCarInfo i;
        const auto& t = s_.car().transponder();
        i.isInPit = isInPit(0);
        i.physicsLapCount = t.lapCount; // Car::getPhysicsState: transponder.lapCount
        i.physicsBestLap = t.bestLap;
        i.physicsLastLap = t.lastLap;
        return i;
    }
    // CarAvatar::isInPit (0x1400d8bd0), as camera_mode_start has it.
    bool isInPit(int) const override { return app::isInPit(s_.worldMatrix(), s_.pitPosition()); }
    bool isConnected(int) const override { return true; }
    bool isRetired(int) const override { return retired_; }
    float normalizedSplinePosition(int) const override { return s_.car().splineLocatorData().npos; }
    int spawnPositionIndex(int, const std::string&) const override { return 0; }
    void goToSpawnPosition(int, const std::string& set) override { s_.goToSpawnPosition(set); }
    void setControlsLock(int, bool lock) override { controlsLocked = lock; }
    void resetMandatoryPit(int) override {}
    int tyresWithLoad(int) const override {
        int n = 0;
        for (int k = 0; k < 4; ++k)
            if (0.0f < s_.car().tyre(k).status().load) ++n;
        return n;
    }
    std::string guiName(int) const override { return guiName_; }
    std::uint32_t physicsLapTime(int) const override { return s_.car().transponder().t; }
    void retire(int) override { retired_ = true; }

    bool controlsLocked = true;

private:
    PhysicsSession& s_;
    std::string guiName_;
    bool retired_ = false; // Car::isRetired (+0xf0)
};

} // namespace oac::app
