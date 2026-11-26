#pragma once

// TractionControl (ksPhysicsAC, acs.exe 1.16.4; docs/functions/ksPhysicsAC.md,
// "TractionControl"): electronics.ini [TRACTION_CONTROL]; every 1/RATE_HZ s it
// cuts the engine (ACEngine::electronicOverride = 0) while the largest slip
// ratio of the driven tyres exceeds the limit.

#include "config/curve.h"
#include "kscommon/ini_reader.h"
#include "core/math.h"
#include "physics/curve_reader.h"

#include <functional>

namespace oac::physics {

// What step reads from the car (Car::getVelocity 0x140272940 — the body's;
// Car::getSpeed; each tyre's driven flag and status.slipRatio).
struct TractionControlInputs {
    core::vec3f velocity;
    float speed = 0.0f;
    bool driven[4] = {};
    float slipRatio[4] = {};
};

// TractionControl (acs.pdb, 0xa8).
class TractionControl {
public:
    // TractionControl::init (0x14028fa40). electronics may be null (no file).
    void init(const ks::INIReader* electronics, const CurveReader& curves);
    // TractionControl::step (0x140290200). electronicOverride is
    // ACEngine::electronicOverride (the car's drivetrain +0x5e8 from the car).
    void step(float dt, const TractionControlInputs& in, float& electronicOverride);
    // TractionControl::cycleMode(dir) (0x14028f8e0): ABS::cycleMode's rule
    // (abs.h) on this curve and these fields.
    void cycleMode(int dir);

    bool isPresent = true;         // +0x0, ctor: true
    bool isActive = true;          // +0x1, ctor: true
    float slipRatioLimit = 0.2f;   // +0x4, ctor: 0.2 (0x3e4ccccd)
    bool isInAction = false;       // +0x8
    float frequency = 0.05f;       // +0xc, ctor: 0.05 s (0x3d4ccccd); 1 / RATE_HZ
    float minSpeedMS = 0.0f;       // +0x18, MIN_SPEED_KMH · 0.2777778 (Speed::fromKMH 0x140239970)
    float timeAccumulator = 0.0f;  // +0x1c
    unsigned currentMode = 0;      // +0x20: the CURVE point whose value equals SLIP_RATIO_LIMIT
    bool lastValue = false;        // +0x24, purpose not established
    config::Curve valueCurve;      // +0x28: CURVE, mode → slip ratio limit
};

} // namespace oac::physics
