#pragma once

// BrakeSystem (ksPhysicsAC, acs.exe 1.16.4; docs/functions/ksPhysicsAC.md,
// "BrakeSystem"): brakes.ini, the front bias and its limits, the electronic
// brake balance, and the torques it hands to the four tyres every step.
//
// Not ported yet: the DynamicController paths (ctrl_ebb.ini, the steer
// brake), the disc temperatures (stepTemps, for [TEMPS_FRONT]/[TEMPS_REAR] —
// the class keeps their data), the temperature run file.

#include "config/curve.h"
#include "kscommon/ini_reader.h"

#include <optional>

namespace oac::physics {

class Tyre;

// BrakeDisc (acs.pdb, 0x90).
struct BrakeDisc {
    float t = 0, coolTransfer = 0, torqueK = 0, coolSpeedFactor = 0;
    config::Curve perfCurve;
};

enum class EBBMode { Disabled, Internal, DynamicController };

struct BrakeInputs {
    float brake = 0, handBrake = 0; // controls.brake, controls.handBrake
    float speed = 0;                // Car::getSpeed (valueCache.speed), m/s
};

// What step writes into TyreInputs: tyres 0, 1 get front; 2, 3 rear and handBrake.
struct BrakeTorques {
    float front = 0, rear = 0, handBrake = 0;
};

class BrakeSystem {
public:
    // BrakeSystem::init (0x14028d690) → loadINI (0x14028d870). setupIni may be
    // absent ([FRONT_BIAS] MIN/MAX are the bias limits when present).
    BrakeSystem(const ks::INIReader& brakesIni, const ks::INIReader* setupIni);

    // BrakeSystem::step (0x14028e640): the torques into tyres[0..3], then
    // electronicOverride = 0.
    void step(float dt, const BrakeInputs& in, Tyre* const tyres[4]);
    // The part of step that computes them (it updates ebbInstant).
    BrakeTorques torques(const float loads[4], const BrakeInputs& in);
    // BrakeSystem::reset (0x14028e490), with the session's ambient temperature.
    void reset(float ambientTemperature);

    float getFrontBias() const { return biasOverride == -1.0f ? frontBias : biasOverride; } // 0x14028d630
    // setManualFrontBias(dir) (0x14028e5d0; CarAvatar::setFrontBias's
    // lambda 6daa985b): with hasCockpitBias — biasOverride −1 (0x1404abb9c)
    // first takes frontBias; v = (float)dir · biasStep + biasOverride; above
    // limitUp → limitUp (COMISS/JA), v ≥ limitDown → v, else (a NaN too)
    // limitDown.
    void setManualFrontBias(int dir);
    float getBrakePower() const { return brakePower; }                                      // 0x14028d620

    // The fields as acs.pdb names them; frontBias and brakePowerMultiplier are
    // what the FRONT_BIAS and BRAKE_POWER_MULT setup items connect to.
    float frontBias = 0.7f, brakePowerMultiplier = 1.0f, electronicOverride = 1.0f, handBrakeTorque = 0.0f;
    float ebbInstant = 0.5f;
    BrakeDisc discs[4];
    float limitDown = 0.0f, limitUp = 1.0f, rearCorrectionTorque = 0.0f;
    float brakePower = 0.0f, biasOverride = -1.0f;
    bool hasCockpitBias = true;
    float biasStep = 0.005f;
    EBBMode ebbMode = EBBMode::Disabled;
    float ebbFrontMultiplier = 1.1f;
    bool steerBrakeActive = false; // not ported: its controller
    bool hasBrakeTempsData = false;
};

} // namespace oac::physics
