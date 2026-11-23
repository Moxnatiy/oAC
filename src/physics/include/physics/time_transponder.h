#pragma once

// TimeTransponder (acs.pdb struct, 0x98; Car +0x1f8) — the car's lap timer
// on the physics thread: crossing the track's timing lines, the lap time in
// ms, the splits, the lap and split events (docs/functions/ksPhysicsAC.md,
// "Lap timing"). Car::stepComponents steps it after StabilityControl.
//
// Not ported (each named where it is read): the penalties —
// Car::getPenaltyTime (taken from the inputs), PenaltyManager::
// checkBlackFlag (never true here), Car::setBlackFlag, PenaltyManager::
// decreasePitPenaltyLaps; Kers::reset and ERS::reset on an armed first lap.

#include "core/math.h"
#include "physics/time_line.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace oac::physics {

// TimeLineStatus (acs.pdb, 0xc).
struct TimeLineStatus {
    bool isValid = false;                                   // 0x0
    TimeLineCheck lastResponse = TimeLineCheck::OutOfRange; // 0x4
    std::uint32_t lastTime = 0;                             // 0x8
};

// OpenTrackTimeState (acs.pdb enum).
enum class OpenTrackTimeState : int { NotStarted = 0, Started = 1 };

// OnLapCompletedEvent (acs.pdb struct, 0x38).
struct OnLapCompletedEvent {
    std::uint32_t carIndex = 0;        // 0x0: Car::physicsGUID
    std::uint32_t lapTime = 0;         // 0x4
    std::uint32_t lapCount = 0;        // 0x8
    std::vector<std::uint32_t> splits; // 0x10
    double eventTime = 0.0;            // 0x28: PhysicsEngine::physicsTime
    bool isValid = false;              // 0x30
    int cuts = 0;                      // 0x34
};

// OnSectorSplitEvent (acs.pdb struct, 0x10).
struct OnSectorSplitEvent {
    std::uint32_t carIndex = 0;    // 0x0
    std::uint32_t sectorIndex = 0; // 0x4
    std::uint32_t sectorTime = 0;  // 0x8
    std::uint32_t cuts = 0;        // 0xc
};

// What the transponder reads through its Car each step.
struct TimeTransponderInputs {
    core::vec3f tyre0WorldPosition{}; // Tyre::getWorldPosition (0x140280630) of tyres[0]
    int sessionType = 0;              // PhysicsEngine::sessionInfo.type (SessionType; Race = 3)
    double sessionStartTimeMS = 0.0;  // PhysicsEngine::sessionInfo.startTimeMS
    double physicsTime = 0.0;         // PhysicsEngine::physicsTime (ms)
    std::uint32_t stepCounter = 0;    // PhysicsEngine::stepCounter (already counted this step)
    std::uint32_t physicsGUID = 0;    // Car::physicsGUID
    double penaltyTime = 0.0;         // Car::getPenaltyTime: penalties not ported, 0
};

class TimeTransponder {
public:
    // TimeTransponder::init(car) (0x1402907c0, from Car::Car after
    // PenaltyManager::init).
    void init(const TrackTiming& track);
    // TimeTransponder::step(dt) (0x1402911f0).
    void step(const TrackTiming& track, const TimeTransponderInputs& in);
    // TimeTransponder::reset (0x140290e60).
    void reset();
    // TimeTransponder::invalidate (0x1402908f0).
    void invalidate();
    // TimeTransponder::isValid (0x140290980).
    bool isValid() const;
    // addCut (0x140290680), armFirstLap (0x140290690), getCuts
    // (0x1402906a0), isInOpenTrackTransition (0x140290960).
    void addCut() { cuts = cuts + 1; }
    void armFirstLap() { isFirstLapArmed = true; }
    int getCuts() const { return cuts; }
    bool isInOpenTrackTransition() const { return isOpenTrack && openTrackState == OpenTrackTimeState::NotStarted; }

    // Car::evOnLapCompleted, Car::evOnSectorSplit.
    std::vector<std::function<void(const OnLapCompletedEvent&)>> evOnLapCompleted;
    std::vector<std::function<void(const OnSectorSplitEvent&)>> evOnSectorSplit;

    // The layout's fields, every one (Car::Car, 0x14026bf00, writes them
    // all: 0 / false / empty / NotStarted).
    std::uint32_t t = 0;                      // 0x0: ms of the current lap
    std::uint32_t lastLap = 0;                // 0x4
    std::uint32_t bestLap = 0;                // 0x8
    std::uint32_t lapCount = 0;               // 0xc
    bool finishLinePassed = false;            // 0x10
    bool wasLastLapValid = false;             // 0x11
    std::vector<TimeLineStatus> status;       // 0x18
    std::vector<std::uint32_t> lastLapSplits; // 0x30
    std::vector<std::uint32_t> bestLapSplits; // 0x48: sized by init, cleared by reset; none of TimeTransponder's own functions fills it — who does is not established
    std::vector<std::uint32_t> currentSplits; // 0x60
    bool isFirstLapArmed = false;             // 0x80
    int cuts = 0;                             // 0x84
    bool extInvalid = false;                  // 0x88
    OpenTrackTimeState openTrackState = OpenTrackTimeState::NotStarted; // 0x8c
    bool isOpenTrack = false;                 // 0x90

private:
    void onTimeLinePassed(int index, bool isFinish, const TimeTransponderInputs& in);
    void lap(bool valid, const TimeTransponderInputs& in);
    void split(int index, const TimeTransponderInputs& in);
};

} // namespace oac::physics
