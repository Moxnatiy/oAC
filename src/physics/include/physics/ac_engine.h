#pragma once

// The car's engine: Engine (ksPhysicsAC, acs.exe 1.16.4;
// docs/functions/ksPhysicsAC.md, "Engine"). Drivetrain::acEngine. Its step
// turns the throttle and the rpm into a torque on the drivetrain's engine
// element; at idle it is what keeps the rpm at [ENGINE_DATA] MINIMUM.
//
// Not ported yet (each says so when the data asks for it): turbos
// (stepTurbos), push-to-pass, coast settings and the coast curve paths other
// than FROM_COAST_REF, [THROTTLE_RESPONSE] (the rpm-blended max curve; the
// throttle.lut curve is ported), the turbo and rpm damage, the overlap
// noise, the torque and coast generators (KERS, ERS), engine stall,
// precalculatePowerAndTorque.

#include "config/curve.h"
#include "config/ini.h"

#include <functional>
#include <optional>
#include <string>

namespace oac::physics {

class PhysicsEngine;

// acEngineData (acs.pdb, 0x128).
struct AcEngineData {
    config::Curve powerCurve, coastCurve;
    float coast2 = 0, coast1 = 0, coast0 = 0;
    bool useCoastCurve = false;
    int minimum = 0, limiter = 0, limiterCycles = 0;
    float overlapFreq = 0, overlapGain = 0, overlapIdealRPM = 0;
};

// EngineStatus (acs.pdb, 0x18).
struct EngineStatus {
    double outTorque = 0, externalCoastTorque = 0;
    float turboBoost = 0;
    bool isLimiterOn = false;
};

// SACEngineInput (acs.pdb, 0x10).
struct EngineInput {
    float gasInput = 0, carSpeed = 0, altitude = 0, rpm = 0;
};

// Reads a car data file as a curve (a .lut), from data.acd or the folder.
using CurveReader = std::function<std::optional<config::Curve>(const std::string& name)>;

class Engine {
public:
    // Engine::Engine (0x1402852b0) then init (0x140285e10): loadINI, reset.
    Engine(const PhysicsEngine& physics, const config::Ini& engineIni, const CurveReader& curves);

    void step(const EngineInput& input, float dt); // 0x1402880e0
    void reset() { lifeLeft = 1000.0; }            // 0x140287f90 (no turbos to reset)
    float getThrottleResponseGas(float gas, float rpm) const; // 0x140285b90

    // The fields as acs.pdb names them.
    AcEngineData data;
    EngineStatus status;
    float coastTorqueMultiplier = 1.0f, limiterMultiplier = 1.0f, fuelPressure = 1.0f, bov = 0.0f;
    bool isEngineStallEnabled = false;
    float starterTorque = 20.0f, rpmDamageThreshold = 0.0f, restrictor = 0.0f;
    EngineInput lastInput;
    int defaultEngineLimiter = 0;
    float inertia = 1.0f;
    int limiterOn = 0;
    float electronicOverride = 1.0f, maxPowerW_Dynamic = -1.0f;
    config::Curve throttleResponseCurve, throttleResponseCurveMax;
    float throttleResponseCurveMaxRef = 6000.0f, gasUsage = 0.0f;
    double lifeLeft = 0.0;
    float turboBoostDamageThreshold = 0.0f, turboBoostDamageK = 0.0f, rpmDamageK = 0.0f, bovThreshold = 0.2f;
    float gasCoastOffset = 0.0f;
    int coastEntryRpm = 0;

private:
    void loadINI(const config::Ini& ini, const CurveReader& curves); // 0x140286100
    const PhysicsEngine& physics_;
};

} // namespace oac::physics
