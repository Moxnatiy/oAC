#pragma once

// LapInvalidator (acs.pdb: struct, 0x20) — counts the tyres off the valid
// track (the physics page's numberOfTyresOut) and, with penalties on, decides
// when the car enters a penalty zone. Car::step steps it for car 0 only
// (physicsGUID == 0), after SetupManager::step (0x140276xxx, the call in
// Car::stepComponents' tail).
//
// Not ported: what a penalty zone does — Car::addPenalty, clearPenalty,
// getPenaltyTime (PenaltyMode CutGas), PerformanceMeter (RecoverTime).
// `step` reports the request instead (`penaltyRequested`), and the car prints
// that it is not ported. TimeTransponder::addCut (InvalidateLap,
// CutDetection) is counted (`cutsRequested`) and applied by the car.

#include "physics/track_surfaces.h"

#include <array>

namespace oac::physics {

// PenaltyMode (acs.pdb enum, 4 bytes).
enum class PenaltyMode : int { CutGas = 0, InvalidateLap = 1, RecoverTime = 2, Nothing = 3, CutDetection = 4 };

struct LapInvalidatorInputs {
    double physicsTime = 0.0;              // PhysicsEngine::physicsTime (ms)
    double lastCollisionWithCarTime = 0.0; // Car::lastCollisionWithCarTime (0 from the ctor; car–car collisions not ported)
    std::array<const SurfaceDef*, 4> surfaces{}; // each Tyre::surfaceDef
    PenaltyMode penaltyMode = PenaltyMode::Nothing; // PhysicsEngine::penaltyMode
    int allowedTyresOut = -1;              // PhysicsEngine::allowedTyresOut
    bool hasControlsProvider = false;      // Car::getControlsProvider() != null
    bool suppressPenalties = false;        // ICarControlsProvider::suppressPenalties
    float speedMS = 0.0f;                  // Car::getSpeed (m/s)
    double penaltyTime = 0.0;              // Car::getPenaltyTime (CutGas)
};

class LapInvalidator {
public:
    // LapInvalidator::step (0x1402c0580).
    void step(const LapInvalidatorInputs& in);

    int currentTyresOut() const { return currentTyresOut_; }
    bool isInPenaltyZone() const { return isInPenaltyZone_; }
    float lastBlackFlagTime() const { return lastBlackFlagTime_; }
    // Set by the last step when onEnterPenaltyZone (0x1402c03d0) or the
    // CutGas clear asked for an effect that is not ported.
    bool penaltyRequested() const { return penaltyRequested_; }
    // TimeTransponder::addCut calls the last step made (InvalidateLap,
    // CutDetection); the car applies them to its transponder right away.
    int cutsRequested() const { return cutsRequested_; }

private:
    void onEnterPenaltyZone(const LapInvalidatorInputs& in, int tyresOut, float blackFlagTime);

    // Car::Car writes them (0x14026c4ac..0x14026c4d6): collisionSafeTime
    // 5000.0 (the immediate 0x40b3880000000000), car null (set by init),
    // currentTyresOut −1, the rest 0.
    double collisionSafeTime_ = 5000.0; // +0x0
    int currentTyresOut_ = -1;          // +0x10
    bool isInPenaltyZone_ = false;      // +0x14
    float lastBlackFlagTime_ = 0.0f;    // +0x18
    bool penaltyRequested_ = false;
    int cutsRequested_ = 0; // ours: not in the original     // ours: not in the original
};

} // namespace oac::physics
