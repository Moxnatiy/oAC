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
#include "kscommon/ini_reader.h"
#include "physics/curve_reader.h"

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

class Engine {
public:
    // Engine::Engine (0x1402852b0) then init (0x140285e10): loadINI, reset.
    Engine(const PhysicsEngine& physics, const ks::INIReader& engineIni, const CurveReader& curves);

    void step(const EngineInput& input, float dt); // 0x1402880e0
    void reset() { lifeLeft = 1000.0; }            // 0x140287f90 (no turbos to reset)
    // blowUp (0x140285a30): lifeLeft (+0x320) = −100.0 (the immediate
    // 0xc059000000000000). Car::onCollisionCallBack's hard hits.
    void blowUp() { lifeLeft = -100.0; }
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
    // precalculatePowerAndTorque (0x140287d10), from Engine::init after
    // reset: every 50 rpm from 0 below the power curve's last reference,
    // the largest torque (strictly) and its rpm, and the largest power
    // (rpm · torque) · 0.1047f (the float at 0x1404f958c, bits 0x3dd66cf4 —
    // not 2π/60) and its rpm.
    float maxPowerW = 0.0f, maxTorqueNM = 0.0f, maxPowerRPM = 0.0f, maxTorqueRPM = 0.0f;
    void precalculatePowerAndTorque();
    // getMaxPowerW (0x140285a80): maxPowerW_Dynamic when > 0 (COMISS + JBE),
    // else (Σ turbos' data.maxBoost + 1.0f) · maxPowerW — the sum from 0.0f in
    // vector order; turbos are not ported, so the sum is 0.
    float getMaxPowerW() const {
        if (maxPowerW_Dynamic > 0.0f) return maxPowerW_Dynamic;
        return (0.0f + 1.0f) * maxPowerW;
    }
    // getLimiterRPM (0x140285a50): (int)((float)limiter · limiterMultiplier).
    int getLimiterRPM() const { return static_cast<int>(static_cast<float>(data.limiter) * limiterMultiplier); }

private:
    void loadINI(const ks::INIReader& ini, const CurveReader& curves); // 0x140286100
    const PhysicsEngine& physics_;
};

} // namespace oac::physics
