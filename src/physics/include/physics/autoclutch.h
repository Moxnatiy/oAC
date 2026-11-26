#pragma once

// Autoclutch (ksPhysicsAC, acs.exe 1.16.4; docs/functions/ksPhysicsAC.md,
// "Autoclutch"): drivetrain.ini [AUTOCLUTCH]; it writes controls.clutch —
// from the engine's rpm when starting off, and through a 4-point profile
// during a gear change.

#include "config/curve.h"
#include "kscommon/ini_reader.h"

namespace oac::physics {

// What step reads from the car and what it writes.
struct AutoclutchInputs {
    int currentGear = 0;       // Drivetrain::currentGear (0 R, 1 N, 2 1st…)
    double engineVelocity = 0; // Drivetrain::engine.velocity (rad/s)
    float speedKMH = 0;        // Car::getSpeed · 3.6f
    float gas = 0;             // controls.gas
};

// Autoclutch (acs.pdb, 0x1a8).
class Autoclutch {
public:
    // Autoclutch::init (0x1402b87d0): clutchSpeed 1, rpmMin 1500, rpmMax
    // 2500, clutchValueSignal 0, useAutoOnStart and useAutoOnChange true,
    // then loadINI (0x1402b8890) and the evOnGearRequest handler.
    void init(const ks::INIReader* drivetrainIni);
    // Autoclutch::onGearRequest (0x1402b9350): with useAutoOnChange and
    // clutchValueSignal > 0.01 (double 0x3f847ae147ae147b), a change down
    // (up) starts the down- (up-)shift profile's sequence when it has 4
    // points.
    void onGearRequest(bool up);
    // Autoclutch::step (0x1402b9590): writes `clutch` (controls.clutch) when
    // a sequence runs or useAutoOnStart / isForced.
    void step(float dt, const AutoclutchInputs& in, float& clutch);

    float rpmMin = 1500.0f, rpmMax = 2500.0f; // +0x0, +0x4: [AUTOCLUTCH] MIN_RPM, MAX_RPM
    float clutchSpeed = 1.0f;                 // +0x8
    bool useAutoOnStart = true;               // +0xc: the auto-clutch assist (DrivingAssistManager), the AI
    bool useAutoOnChange = true;              // +0xd: [AUTOCLUTCH] USE_ON_CHANGES
    bool isForced = false;                    // +0xe: [AUTOCLUTCH] FORCED_ON (drivetrain VERSION > 2)
    struct ClutchSequence {                   // +0x18 (acs.pdb ClutchSequence, 0x88)
        config::Curve clutchCurve;
        float currentTime = 0.0f;
        bool isDone = true;
    } clutchSequence;
    config::Curve upshiftProfile, downshiftProfile; // +0xa0, +0x120
    float clutchValueSignal = 0.0f;           // +0x1a0

private:
    void stepSequence(float dt, float& clutch); // 0x1402b97a0
};

} // namespace oac::physics
