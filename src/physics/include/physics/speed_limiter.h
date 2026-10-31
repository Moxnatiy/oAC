#pragma once

// SpeedLimiter (acs.pdb: struct, 0x10) — the pit-lane limiter: with any
// tyre on a pit-lane surface (SURFACE IS_PITLANE), above 80 km/h it cuts the
// engine (ACEngine::electronicOverride = 0), above 81 km/h it also sets the
// brakes' electronicOverride to RaceEngineer::getOptimalBrake. Car::step runs
// it after TractionControl::step, before CarColliderManager::step
// (Car::stepComponents' tail).

#include "physics/track_surfaces.h"

#include <array>
#include <functional>

namespace oac::physics {

struct SpeedLimiterInputs {
    std::array<const SurfaceDef*, 4> surfaces{}; // each Tyre::surfaceDef
    float speedMS = 0.0f;                        // Car::getSpeed (m/s)
    std::function<float()> optimalBrake;         // RaceEngineer::getOptimalBrake, called above 81 km/h only
};

class SpeedLimiter {
public:
    // SpeedLimiter::step (0x1402bb910). `engineOverride` is
    // ACEngine::electronicOverride, `brakeOverride` BrakeSystem::electronicOverride.
    void step(const SpeedLimiterInputs& in, float& engineOverride, float& brakeOverride);

    bool shouldLimit() const { return shoudLimit_; } // +0x0 (acs.pdb spells it shoudLimit)
    bool isLimiting() const { return isLimiting_; }  // +0x1

private:
    bool shoudLimit_ = false;
    bool isLimiting_ = false;
};

} // namespace oac::physics
