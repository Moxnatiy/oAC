#pragma once

// IRaceCars over the app's one car (PhysicsSession's car 0): what
// RaceManager reads of and does to a CarAvatar, from the ported pieces.
// Reads come from CarAvatar::physicsState (the frame's snapshot); what the
// original runs on the physics thread is queued there. Not ported, given
// as the CarAvatar constructor leaves them: the black flag (false), the
// compound short name (empty), CarAvatar::isConnected (true offline), the
// mandatory-pit reset's lockControlsUntilTime / resetPenalty (penalties
// not ported).

#include "camera_mode_start.h"
#include "car_avatar.h"
#include "physics_session.h"
#include "race_cars.h"

namespace oac::app {

class PhysicsRaceCars : public IRaceCars {
public:
    PhysicsRaceCars(PhysicsSession& s, CarAvatar& avatar, std::string guiName)
        : s_(s), avatar_(avatar), guiName_(std::move(guiName)) {}
    int count() const override { return 1; }
    RaceCarInfo info(int) const override {
        RaceCarInfo i;
        const physics::CarPhysicsState& ps = avatar_.physicsState;
        i.isInPit = isInPit(0);
        i.physicsLapCount = ps.lapCount; // Car::getPhysicsState: transponder.lapCount
        i.physicsBestLap = ps.bestLap;
        i.physicsLastLap = ps.lastLap;
        i.physicsIsRetired = ps.isRetired; // CarAvatar +0xa0c
        return i;
    }
    // CarAvatar::isInPit (0x1400d8bd0), as camera_mode_start has it.
    bool isInPit(int) const override { return app::isInPit(avatar_.physicsState.worldMatrix, s_.pitPosition()); }
    bool isConnected(int) const override { return true; }
    // raceEngineer->car->isRetired (Car +0xf0), read straight from the
    // physics car on the main thread as the original does.
    bool isRetired(int) const override { return s_.car().isRetired; }
    float normalizedSplinePosition(int) const override { return avatar_.physicsState.normalizedSplinePosition; }
    int spawnPositionIndex(int, const std::string& set) const override { return avatar_.getSpawnPositionIndex(set); }
    void goToSpawnPosition(int, const std::string& set) override { avatar_.goToSpawnPosition(set); }
    void setControlsLock(int, bool lock) override { avatar_.setControlsLock(lock); }
    void resetMandatoryPit(int) override {}
    int tyresWithLoad(int) const override {
        int n = 0;
        for (int k = 0; k < 4; ++k)
            if (0.0f < avatar_.physicsState.load[k]) ++n;
        return n;
    }
    std::string guiName(int) const override { return guiName_; }
    std::uint32_t physicsLapTime(int) const override { return avatar_.physicsState.lapTime; }
    // finalizeCurrentSession: raceEngineer->car->isRetired = true, written
    // from the main thread straight into the physics car (Car +0xf0, an
    // atomic here); the snapshot carries it as physicsState.isRetired.
    void retire(int) override { s_.car().isRetired = true; }
    // Who sets wasInPitlane (+0x1295) is not read (not-ported.md): false as
    // the ctor leaves it. The black flag: the penalties are not ported.
    bool wasInPitlane(int) const override { return false; }
    bool isBlackFlagged(int) const override { return false; }

private:
    PhysicsSession& s_;
    CarAvatar& avatar_;
    std::string guiName_;
};

} // namespace oac::app
