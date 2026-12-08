#pragma once

// What RaceManager reads of and does to the cars (CarAvatar and its Car),
// by index — the app implements it over its car objects, tests with a fake
// (docs/functions/acs.md, "RaceManager whole").

#include "race_timing_services.h"

#include <cstdint>
#include <string>

namespace oac::app {

class IRaceCars {
public:
    virtual ~IRaceCars() = default;
    virtual int count() const = 0;                                    // Sim::cars.size()
    virtual RaceCarInfo info(int car) const = 0;                      // the fields RaceTimingServices reads
    virtual bool isInPit(int car) const = 0;                          // CarAvatar::isInPit (0x1400d8bd0)
    virtual bool isConnected(int car) const = 0;                      // CarAvatar::isConnected
    virtual bool isRetired(int car) const = 0;                        // raceEngineer->car->isRetired (Car +0xf0)
    virtual float normalizedSplinePosition(int car) const = 0;        // physicsState +0x71c (CarAvatar +0x984)
    virtual int spawnPositionIndex(int car, const std::string& set) const = 0; // getSpawnPositionIndex
    virtual void goToSpawnPosition(int car, const std::string& set) = 0;       // CarAvatar::goToSpawnPosition
    virtual void setControlsLock(int car, bool lock) = 0;                      // CarAvatar::setControlsLock
    // resetMandatoryPit's per-car work: lockControlsUntilTime(0, 0, false),
    // resetPenalty(true), pitLaneEntryTime 0, wasInPitlane false, the qword
    // at +0x12a0 0.
    virtual void resetMandatoryPit(int car) = 0;
    // resetInvalidStateCarsToPits' test: the car has a RaceEngineer (+0xf80)
    // with a Car, and how many of its four tyres have TyreStatus::load
    // (+0x4) > 0; −1 without one.
    virtual int tyresWithLoad(int car) const = 0;
    virtual std::string guiName(int car) const = 0;          // CarAvatar::guiName (+0x178)
    virtual std::uint32_t physicsLapTime(int car) const = 0; // physicsState.lapTime (getCurrentLap)
    // finalizeCurrentSession's "RETIRING PLAYER…": raceEngineer->car->
    // isRetired = true (Car +0xf0).
    virtual void retire(int car) = 0;
    // CarAvatar::wasInPitlane (+0x1295), read by getRaceText's pit-window
    // text; CarAvatar::isBlackFlagged (+0x1000), read by renderHUD.
    virtual bool wasInPitlane(int car) const = 0;
    virtual bool isBlackFlagged(int car) const = 0;
};

// RealTimeCarDesc (acs.pdb 0x10) and RaceStatusCarDesc (0x18).
struct RealTimeCarDesc {
    int car = -1;                        // 0x0
    bool crossedForTheFirstTime = false; // 0x8
    float approxPos = -1.0f;             // 0xc
};
struct RaceStatusCarDesc {
    int car = -1;                        // 0x0
    float resetTimer = 0.0f;             // 0x8
    bool retired = false;                // 0xc
    float invalidStateTimer = 0.0f;      // 0x10
    float maxInvalidStateTimer = 0.0f;   // 0x14
};

} // namespace oac::app
