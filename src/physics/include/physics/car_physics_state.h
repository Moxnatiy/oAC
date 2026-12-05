#pragma once

// CarPhysicsState (acs.pdb, 0xb70): the snapshot of one car the physics
// thread hands the main thread (PhysicsEngine::getPhysicsStates →
// PhysicsAvatar → CarAvatar::setNewPhysicsState). Every field, in acs.pdb's
// order; Car::getPhysicsState (0x140270d70) fills it (car.h).

#include "core/math.h"
#include "physics/aero.h" // Plane4f (acs.pdb plane4f, 0x10)
#include "physics/track_surfaces.h"

#include <array>
#include <cstdint>

namespace oac::physics {

// acs.pdb TyreThermalState (0xc0): Car::getTyreThermalState (0x1402727b0).
struct TyreThermalState {
    float temps[3][12] = {};   // 0x0: the patches, stripes in the car's I/M/O order
    float coreTemp = 0.0f;     // 0x90
    float thermalInput = 0.0f; // 0x94
    float dynamicPressure = 0.0f; // 0x98
    float staticPressure = 0.0f;  // 0x9c
    float lastSetIMO[3] = {};  // 0xa0: TyreStatus::lastTempIMO (not ported: 0)
    float cpTemperature = 0.0f; // 0xac
    float lastGrain = 0.0f;    // 0xb0
    float lastBlister = 0.0f;  // 0xb4
    float mult = 1.0f;         // 0xb8: thermalModel.thermalMultD (the ctor's 1)
    bool isHot = false;        // 0xbc
};

// acs.pdb SCarStateAero (0xc).
struct CarStateAero {
    float CD = 0.0f, CL_Front = 0.0f, CL_Rear = 0.0f;
};

// CarPhysicsState::CarPhysicsState (0x1400bee60) zeroes everything except:
// each tyreSurfaceDef's ctor values, engineLifeLeft 1000, setupState Legal
// (1), gearRpmWindow 1, tyreThermalStates[i].mult 1, tyreInflation[i] 1,
// wearMult[i] 1, fuelLaps −1 — the initialisers below.
struct CarPhysicsState {
    unsigned char physicsGUID = 0;          // 0x0
    core::mat44f worldMatrix;               // 0x4
    core::mat44f suspensionMatrix[4];       // 0x44
    core::mat44f tyreMatrix[4];             // 0x144
    float engineRPM = 0.0f;                 // 0x244
    bool isEngineLimiterOn = false;         // 0x248
    float wheelAngularSpeed[4] = {};        // 0x24c
    float steer = 0.0f;                     // 0x25c: degrees of wheel
    float gas = 0.0f;                       // 0x260
    float brake = 0.0f;                     // 0x264
    float clutch = 0.0f;                    // 0x268
    int gear = 0;                           // 0x26c: drivetrain.currentGear (0 R, 1 N)
    float speed = 0.0f;                     // 0x270 (Speed, m/s)
    core::vec3f velocity;                   // 0x274
    core::vec3f localVelocity;              // 0x280
    core::vec3f localAngularVelocity;       // 0x28c
    core::vec3f angularVelocity;            // 0x298
    float slipAngle[4] = {};                // 0x2a4: degrees
    float slipRatio[4] = {};                // 0x2b4
    float tyreSlip[4] = {};                 // 0x2c4: slipFactor
    float ndSlip[4] = {};                   // 0x2d4
    float load[4] = {};                     // 0x2e4
    float Dy[4] = {};                       // 0x2f4
    float Mz[4] = {};                       // 0x304
    float tyreDirtyLevel[4] = {};           // 0x314
    SurfaceDef tyreSurfaceDef[4];           // 0x328 (a copy of the tyre's surface)
    bool hasTyreSurfaceDef[4] = {};         // ours: whether the copy above was made (the original copies onto the previous)
    float cgHeight = 0.0f;                  // 0x648
    core::vec3f accG;                       // 0x64c
    std::uint32_t lapTime = 0;              // 0x658
    std::uint32_t lastLap = 0;              // 0x65c
    std::uint32_t bestLap = 0;              // 0x660
    std::uint32_t lapCount = 0;             // 0x664
    float lastFF_Pure = 0.0f;               // 0x668: not ported (the FF): 0
    float lastFF_Final = 0.0f;              // 0x66c: not ported: 0
    CarStateAero aero;                      // 0x670
    core::vec3f tyreContactPoint[4];        // 0x67c
    core::vec3f tyreContactNormal[4];       // 0x6ac
    float camberRAD[4] = {};                // 0x6dc: the right side's negated
    float tyreRadius[4] = {};               // 0x6ec
    float tyreLoadedRadius[4] = {};         // 0x6fc: radius − depth
    float suspensionTravel[4] = {};         // 0x70c
    float normalizedSplinePosition = 0.0f;  // 0x71c
    float driftPoints = 0.0f;               // 0x720: not ported (DriftMode): 0
    float instantDrift = 0.0f;              // 0x724: not ported: 0
    bool isDriftValid = false;              // 0x728: not ported: false
    int driftComboCounter = 0;              // 0x72c: not ported: 0
    bool driftBonusOn = false;              // 0x730: not ported: false
    float drivetrainSpeed = 0.0f;           // 0x734
    float turboBoost = 0.0f;                // 0x738
    float performanceMeter = 0.0f;          // 0x73c: not ported (PerformanceMeter): 0
    float performanceMeterSpeedDiffMS = 0.0f; // 0x740: not ported: 0
    bool isGearGrinding = false;            // 0x744: not ported (Drivetrain::isGearGrinding): false
    float bodyWorkVolume = 0.0f;            // 0x748
    float tyreVirtualKM[4] = {};            // 0x74c
    float damageZoneLevel[5] = {};          // 0x75c
    int limiterRPM = 0;                     // 0x770
    Plane4f groundPlane;                    // 0x774
    double timeStamp = 0.0;                 // 0x788: physicsTime
    float airDensity = 0.0f;                // 0x790
    float fuel = 0.0f;                      // 0x794
    float fuelLaps = -1.0f;                 // 0x798: not ported (FuelLapEvaluator): the ctor's −1
    float rideHeight[2] = {};               // 0x79c
    bool isRetired = false;                 // 0x7a4
    float engineLifeLeft = 1000.0f;         // 0x7a8
    float turboBov = 0.0f;                  // 0x7ac: not ported (turbos): 0
    float turboBoostLevel = 0.0f;           // 0x7b0: not ported: 0
    float tyreGrain[4] = {};                // 0x7b4
    float tyreBlister[4] = {};              // 0x7c4
    int actionsState = 0;                   // 0x7d4: DriverActionsState::state (bits: see Car::getPhysicsState)
    int setupState = 1;                     // 0x7d8: CarSetupState (0 unknown, 1 legal, 2 illegal); the ctor's Legal
    float tyreInflation[4] = {1.0f, 1.0f, 1.0f, 1.0f}; // 0x7dc
    float kersCharge = 0.0f;                // 0x7ec: not ported (KERS/ERS): 0
    float kersInput = 0.0f;                 // 0x7f0: not ported: 0
    float gearRpmWindow = 1.0f;             // 0x7f4: not ported (Drivetrain::getRpmWindowStatus): the ctor's 1
    float susDamage[4] = {};                // 0x7f8: each suspension's getDamage (ISuspension +0x88)
    float tyreFlatSpot[4] = {};             // 0x808
    float water = 0.0f;                     // 0x818: not ported (the water temperature): 0
    TyreThermalState tyreThermalStates[4];  // 0x81c
    float discTemps[4] = {};                // 0xb1c
    float wear[4] = {};                     // 0xb2c: min(virtualKM / maxWearKM, 1); −1 when maxWearKM is 0
    float wearMult[4] = {1.0f, 1.0f, 1.0f, 1.0f}; // 0xb3c
    float lockControlsTime = 0.0f;          // 0xb4c: lockControlsTime − physicsTime
    float kersCurrentKJ = 0.0f;             // 0xb50: not ported: 0
    bool kersIsCharging = false;            // 0xb54: not ported: false
    std::uint32_t statusBytes = 0;          // 0xb58: bit 0 lightsOn, 1 DRS available, 2 DRS active
    unsigned char p2pStatus = 0;            // 0xb5c: not ported (push-to-pass): 0
    unsigned char p2pActivations = 0;       // 0xb5d: not ported: 0
    float antiSquat = 0.0f;                 // 0xb60: car 0 only; not ported (RaceEngineer::getAntiSquat): 0
    float caster[2] = {};                   // 0xb64: car 0 only; not ported (RaceEngineer::getCasterRAD): 0
};

} // namespace oac::physics
