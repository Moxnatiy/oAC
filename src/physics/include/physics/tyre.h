#pragma once

// The tyre (Tyre + SCTM, ksPhysicsAC / ksTyreModel, acs.exe 1.16.4), for
// tyres.ini VERSION 10 (addTyreForcesV10). docs/functions/ksPhysicsAC.md.
//
// Not reversed yet, and stated where they are used: the tyre blankets, the
// dirt/puncture/grain/blister/flat-spot steps, wear (no WEAR_CURVE yet),
// reaction torques (torqueModeEx is taken as `original`).

#include "config/curve.h"
#include "kscommon/ini_reader.h"
#include "core/math.h"
#include "physics/curve_reader.h"
#include "physics/engine.h"
#include "physics/rigid_body.h"
#include "physics/suspension.h"
#include "physics/track_surfaces.h"
#include "physics/tyre_thermal.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace oac::physics {

// SCTM (acs.pdb, 0x1e8): the V10 tyre model.
struct SCTM {
    float lsMultY = 0, lsExpY = 0, lsMultX = 0, lsExpX = 0, Fz0 = 0, maxSlip0 = 0, maxSlip1 = 0;
    float asy = 0, falloffSpeed = 0, speedSensitivity = 0, camberGain = 0, dcamber0 = 0, dcamber1 = 0;
    float cfXmult = 1.0f;
    config::Curve dyLoadCurve, dxLoadCurve;
    float pressureCfGain = 0.1f, brakeDXMod = 1.0f;
    config::Curve dCamberCurve;
    bool useSmoothDCamberCurve = false;
    float dCamberBlend = 1.0f, combinedFactor = 2.0f;

    struct Input {
        float load, slipAngleRAD, slipRatio, camberRAD, speed, u;
        int tyreIndex;
        float cpLength, grain, blister, pressureRatio;
        bool useSimpleModel;
    };
    struct Output {
        float Fy = 0, Fx = 0, Mz = 0, trail = 0, ndSlip = 0, Dy = 0, Dx = 0;
    };
    Output solve(const Input& in);               // 0x14044bc20
    float getPureFY(float d, float cf, float load, float s) const; // 0x14044ba70
    float getStaticDY(float load) const;         // 0x14044bbb0
    float getStaticDX(float load) const;         // 0x14044bb30

    // An instrument, not behaviour (tools/ode_oracle op 7): called by
    // Tyre::addTyreForcesV10 right before solve (out == nullptr) and right
    // after it.
    static inline std::function<void(const SCTM&, const Input&, const Output*)> solveHook;
};

struct TyreStatus {
    float depth = 0, load = 0, camberRAD = 0, slipAngleRAD = 0, slipRatio = 0, angularVelocity = 0;
    float Fy = 0, Fx = 0, Mz = 0;
    bool isLocked = false;
    float slipFactor = 0, ndSlip = 0, distToGround = 0, Dy = 0, Dx = 0, D = 0, dirtyLevel = 0;
    float rollingResistence = 0, feedbackTorque = 0, loadedRadius = 0, effectiveRadius = 0, liveRadius = 0;
    float pressureStatic = 0, pressureDynamic = 0;
    double virtualKM = 0;
    // +0x80, +0x88: Tyre::stepGrainBlister (0x140284600), 0..100; into SCTM
    // as floats (addTyreForcesV10).
    double grain = 0, blister = 0;
    float inflation = 1.0f;
    double flatSpot = 0;               // +0x98: Tyre::stepFlatSpot (0x140284500), 0..1
    float lastGrain = 0, lastBlister = 0; // +0xa0, +0xa4: Tyre::reset keeps the values it clears
    // +0xb4: 1.0 from the ctor (0x14027b... tyre.c line 39); Tyre::
    // getCorrectedD's out parameter — the wear curve's value — when
    // addTyreForcesV10 (0x14027ed60) calls it.
    float wearMult = 1.0f;
};

// One compound of a wheel as Tyre::initCompounds (0x140280800) reads it from
// [FRONT] / [FRONT_n] (or REAR): the parts of TyreCompoundDef setCompound
// copies into the tyre that are used so far.
struct TyreCompound {
    std::string name; // NAME — CarAvatar::setTyreCompound finds compounds by it
    std::string shortName; // SHORT_NAME (TyreCompoundDef +0x28)
    // TyreModelData::maxWearKM / maxWearMult (+0x1f0 / +0x1f4): the wear
    // curve's lowest point, "MAX WEAR AT" (0 / 100 when no point is below 100).
    float maxWearKM = 0.0f, maxWearMult = 100.0f;
    // TyreData
    float width = 0, radius = 0, k = 0, d = 0, angularInertia = 0, rimRadius = 0, radiusRaiseK = 0;
    // TyreData's thermal keys, from [THERMAL_FRONT] / [THERMAL_REAR] (+_n);
    // defaults from TyreCompoundDef's ctor (0x14027d060, data +0x14..+0x1c).
    float thermalFrictionK = 0.03f;      // FRICTION_K (0x3cf5c28f)
    float thermalRollingK = 0.5f;        // ROLLING_K (0x3f000000)
    float thermalRollingSurfaceK = 0.0f; // SURFACE_ROLLING_K, VERSION > 5
    float optimumTemp = 80.0f;           // TyreData +0x3c: ctor 80 (0x42a00000); from PERFORMANCE_CURVE
    // TyreData +0x20..+0x34, +0x40 (TyreCompoundDef ctor 0x14027d0a9: 0,
    // 9000 (0x460ca000), 1, 1, 0, 0, 0): the thresholds from
    // PERFORMANCE_CURVE, GRAIN_/BLISTER_ GAMMA and GAIN (VERSION > 2), the
    // softness index (initCompounds).
    float grainThreshold = 0.0f, blisterThreshold = 9000.0f;
    float grainGamma = 1.0f, blisterGamma = 1.0f, grainGain = 0.0f, blisterGain = 0.0f;
    float softnessIndex = 0.0f;
    TyrePatchData thermalPatchData;      // TyreCompoundDef +0x35c
    // TyreModelData
    // Fz0 is the tyre model's (FZ0, VERSION ≥ 5: SCTM and the brush model);
    // TyreModelData::Fz0 (+0x14), which addTyreForcesV10's relaxation length
    // and the wear's load ratio read (+0x6c in Tyre), stays at the
    // TyreModelData ctor's 2000 (0x44fa0000, 0x14026df19): initCompounds
    // never writes it (measured: tools/ac_car_dump, 2000 against FZ0 2465).
    float Fz0 = 0, modelFz0 = 2000.0f, relaxationLength = 0, rr0 = 0, rr1 = 0, rrSA = 0, rrSR = 0, rrSlip = 0;
    float pressureSpringGain = 0, pressureRRGain = 0, pressureGainD = 0, idealPressure = 0;
    float pressureStatic = 0; // PRESSURE_STATIC; also the pressure reference
    // TyreModelData::Dx0, Dx1 (+0xc, +0x10): DX0, DX1 for VERSION < 5
    // (initCompounds), else the ctor's 0. Tyre::getDX's linear branch.
    float dx0 = 0, dx1 = 0;
    SCTM scTM;
    // [THERMAL_FRONT] / [THERMAL_FRONT_n] (or REAR) PERFORMANCE_CURVE: core
    // temperature → grip (TyreThermalModel::performanceCurve).
    config::Curve performanceCurve;
    // TyreModelData::wearCurve (Tyre +0xb0): the compound section's
    // WEAR_CURVE, values · 0.01f (0x3c23d70a, Curve::scale) at load
    // (initCompounds); virtualKM → grip multiplier.
    config::Curve wearCurve;
};

class Tyre {
public:
    // Tyre::init (0x140280650): TyreThermalModel::init(12, 3, car), then
    // initCompounds — every compound of the wheel's section — then
    // setCompound(0) and reset. `carSpeed` is the car's Car::getSpeed
    // (valueCache.speed); null builds the tyre without a car (the thermal
    // model's no-car branch). `carBody` is Tyre::car->body (+0x640, +0x118):
    // the surface damping's force goes on it; null without a car.
    Tyre(Suspension& hub, const TrackSurfaces& track, const ks::INIReader& tyresIni, int index, bool driven,
         const PhysicsEngine& physics, const CurveReader& curves, const float* carSpeed = nullptr,
         RigidBody* carBody = nullptr);

    void step(float dt);   // 0x140283800
    void reset();          // 0x140283380

    // Tyre::setCompound (0x1402834e0): the compound's data into the tyre;
    // pressureStatic = pressureDynamic = its PRESSURE_STATIC; then the
    // resets and Car::evOnTyreCompoundChanged(tyre index, compound).
    void setCompound(int index);
    // Car::evOnTyreCompoundChanged as this tyre fires it (the Car sets it).
    std::function<void(int tyre, int compound)> onCompoundChanged;
    int compound() const { return compound_; }
    const std::vector<TyreCompound>& compounds() const { return compounds_; }
    // The field the PRESSURE_x setup item is connected to.
    float& pressureStaticRef() { return status_.pressureStatic; }
    // TyreInputs (acs.pdb): what BrakeSystem::step writes.
    // For traces: the road-frame velocities of the last step.
    float roadVelocityX() const { return roadVelocityX_; }
    float slidingVelocityX() const { return slidingVelocityX_; }
    float slidingVelocityY() const { return slidingVelocityY_; }
    float& brakeTorque() { return brakeTorque_; }
    float& handBrakeTorque() { return handBrakeTorque_; }
    // What Drivetrain::step reads and writes on a driven tyre.
    TyreStatus& statusForDrivetrain() { return status_; }
    float angularInertia() const { return angularInertia_; } // data.angularInertia
    float radius() const { return radius_; }                 // data.radius
    float blisterThreshold() const { return blisterThreshold_; } // data.blisterThreshold
    float maxWearKM() const { return maxWearKM_; }               // modelData.maxWearKM
    float absOverride() const { return absOverride_; }
    // Tyre::absOverride, written by ABS::step (0x14028f610) and
    // AIDriver::stepSuperhuman (0x1402a2a60).
    float& absOverrideRef() { return absOverride_; }

    const TyreStatus& status() const { return status_; }
    bool driven() const { return driven_; } // Tyre::driven (read by TractionControl::step)
    // Tyre::aiMult (+0x538): 1.0 from the ctor; AIDriver::stepGasBrake
    // (0x1402a1209..0x1402a1287) writes it on an AI car — 1.001f
    // (0x3f8020c5) on gas without brake, else AIDriver::ultraGrip. Above 1
    // it switches SCTM::solve to useSimpleModel (asy = 1: no falloff past
    // the peak) and scales Fy.
    float& aiMult() { return aiMult_; }
    // Not a function of the original: a measurement harness's injected start
    // (tools/replay_drive). Sets the wheel speed as if it had been rolling —
    // also oldAngularVelocity (updateAngularSpeed locks a wheel whose sign
    // changed from it, and reset leaves it 0) and isLocked = false.
    void injectAngularVelocity(float w) {
        status_.angularVelocity = w;
        oldAngularVelocity_ = w;
        status_.isLocked = false;
    }
    const TyreThermalModel& thermalModel() const { return thermal_; }
    // The tyre in acs.pdb's Tyre layout (0x858 bytes) for tools/ode_oracle's
    // op 9: every field ours holds at its offset, pointers (hub, car,
    // surfaceDef, tyreModel, the curves' vectors and vtables) left 0 for the
    // case builder to patch; fields ours does not hold are 0.
    std::vector<std::uint8_t> acsImage() const;
    const SCTM& sctm() const { return scTM_; }
    int index() const { return index_; }
    Suspension& hubSuspension() const { return hub_; }
    // Whether the tyre belongs to a car (Tyre::car ≠ null) and that car's
    // Car::getSpeed (valueCache.speed) — for the oracle's car image.
    bool hasCar() const { return carSpeed_ != nullptr; }
    float carSpeed() const { return carSpeed_ ? *carSpeed_ : 0.0f; }
    // A diagnostic hook around Tyre::step's calls (tools/rest_probe's
    // --tyre-case): called before (after == false) and after each, with the
    // function's acs.pdb name ("addGroundContact", "addTyreForcesV10") and
    // its arguments.
    static inline std::function<void(const Tyre&, const char* fn, bool after, const core::vec3f& contact, const core::vec3f& n,
                                      const SurfaceDef* s, float dt)>
        callHook;
    const config::Curve& wearCurve() const { return wearCurve_; } // modelData.wearCurve (Tyre +0xb0)
    float thermalInput() const { return thermalInput_; } // TyreStatus::thermalInput
    const core::vec3f& contactPoint() const { return contactPoint_; }
    const core::vec3f& contactNormal() const { return contactNormal_; }
    // Tyre::getWorldPosition (0x140280630): Tyre::worldPosition, a copy.
    const core::vec3f& worldPosition() const { return worldPosition_; }
    const core::vec3f& roadHeading() const { return roadHeading_; }
    // Tyre::unmodifiedContactPoint: the ray's hit point, written in
    // Tyre::step (0x140283800) only on contact with M22 > 0.35, before the
    // normal's correction and the surface's sine; (0,0,0) from the ctor.
    // Read by Car::getGroundWindVector (0x140270c00).
    const core::vec3f& unmodifiedContactPoint() const { return unmodifiedContactPoint_; }

    // TyreExternalInputs (acs.pdb, Tyre +0x578): when active, its load and
    // slips replace the tyre's own (addGroundContact, addTyreForcesV10).
    struct ExternalInputs {
        bool isActive = false;
        float load = 0.0f, slipAngle = 0.0f, slipRatio = 0.0f;
    } externalInputs;

private:
    void addGroundContact(const core::vec3f& contact, const core::vec3f& n);                  // 0x14027d980
    void addTyreForcesV10(const core::vec3f& contact, const core::vec3f& n, const SurfaceDef* s, float dt); // 0x14027ed60
    void updateAngularSpeed(float dt);  // 0x140284fa0

public:
    // stepRotationMatrix(dt) (0x140284b80) — the visual wheel only: with a
    // car, |ω| > 0.1 (0x1414196e0) and the car not sleeping (Car::isSleeping
    // 0x1402745e0: framesToSleep < sleepingFrames), localWheelRotation =
    // XMMatrixMultiply(createFromAxisAngle((1, 0, 0), dt · ω),
    // localWheelRotation), its translation (M41..M43) then zeroed.
    void stepRotationMatrix(float dt);
    // getFinalTyreRotation() (0x140280590): XMMatrixMultiply(
    // localWheelRotation, worldRotation) — Car::getPhysicsState's
    // tyreMatrix rotation.
    core::mat44f getFinalTyreRotation() const;
    // Tyre::car (+0x640) as far as stepRotationMatrix reads it: the car's
    // sleepingFrames and framesToSleep (Car::isSleeping). Set by the Car.
    void setCarSleepState(const int* sleepingFrames, const int* framesToSleep) {
        carSleepingFrames_ = sleepingFrames;
        carFramesToSleep_ = framesToSleep;
    }

private:
    void updateLockedState(float dt);   // 0x140285070
    float getDynamicK() const;          // 0x140280560
    float getCorrectedD(float d) const; // 0x140280190
    // The same with its out parameter: the wear curve's value, written only
    // when the curve has points.
    float getCorrectedD(float d, float* wearMult) const;
    void stepThermalModel(float dt);    // 0x140284ca0
    void stepGrainBlister(float dt, float hubVelocity); // 0x140284600
    void stepFlatSpot(float dt, float hubVelocity);     // 0x140284500
    void stepThermalFlows(float dt);    // stepThermalModel's part under the finite-input check
    void stepDirtyLevel(float dt, float speed, const SurfaceDef* surface); // 0x1402843d0

public:
    // Tyre::surfaceDef (+0x410): the last step's hit surface, null without a
    // hit (LapInvalidator, SpeedLimiter).
    const SurfaceDef* surfaceDef() const { return surfaceDef_; }
    // Tyre::getDX (0x140280240): the longitudinal D at a load, through the
    // blister. RaceEngineer::getOptimalBrake.
    float getDX(float load) const;
    float correctedD(float d) const { return getCorrectedD(d); } // Tyre::getCorrectedD (0x140280190)

private:

    TyreThermalModel thermal_;
    const PhysicsEngine* physics_ = nullptr; // Tyre::car->ksPhysics
    const float* carSpeed_ = nullptr;        // Car::getSpeed; null without a car
    RigidBody* carBody_ = nullptr;           // Tyre::car->body; null without a car
    // TyreData's thermal keys of the current compound.
    float thermalFrictionK_ = 0, thermalRollingK_ = 0, thermalRollingSurfaceK_ = 0;
    float thermalInput_ = 0.0f;              // TyreStatus::thermalInput (+0x48)
    const SurfaceDef* surfaceDef_ = nullptr; // Tyre::surfaceDef: cleared by step, the hit's surface
    float pressureTemperatureGain_ = 0.16f; // Tyre ctor; [ADDITIONAL1] PRESSURE_TEMPERATURE_GAIN
    float blanketTemperature_ = 80.0f;      // Tyre ctor; [ADDITIONAL1] BLANKETS_TEMP
    float optimumTemp_ = 80.0f;             // TyreData::optimumTemp of the compound
    bool tyreBlanketsOn_ = true;            // Tyre::tyreBlanketsOn: true after reset
    Suspension& hub_;
    const TrackSurfaces& track_;
    int index_;
    bool driven_;
    // TyreData
    float width_ = 0, radius_ = 0, k_ = 0, d_ = 0, angularInertia_ = 0, rimRadius_ = 0, radiusRaiseK_ = 0;
    float grainThreshold_ = 0, blisterThreshold_ = 9000.0f, grainGamma_ = 1.0f, blisterGamma_ = 1.0f;
    float maxWearKM_ = 0.0f; // modelData.maxWearKM (+0x1f0 of TyreModelData)
    float grainGain_ = 0, blisterGain_ = 0, softnessIndex_ = 0;
    static constexpr float flatSpotK_ = 0.15f; // Tyre::flatSpotK (+0x650, const), Tyre ctor: 0.15 (0x3e19999a)
    // TyreModelData (the parts used)
    int version_ = 0;
    float Fz0_ = 0, relaxationLength_ = 0, rr0_ = 0, rr1_ = 0, rrSA_ = 0, rrSR_ = 0, rrSlip_ = 0;
    float dx0_ = 0, dx1_ = 0; // TyreModelData::Dx0, Dx1
    float pressureSpringGain_ = 0, pressureRRGain_ = 0, pressureGainD_ = 0, idealPressure_ = 0, pressureRef_ = 0;
    config::Curve wearCurve_;    // modelData.wearCurve of the current compound
    bool useLoadForVKM_ = false; // Tyre::useLoadForVKM (+0x5a0): tyres.ini [VIRTUALKM] USE_LOAD
    SCTM scTM_;
    std::vector<TyreCompound> compounds_;
    int compound_ = 0;
    TyreStatus status_;
    core::mat44f worldRotation_;
    // localWheelRotation (+0x5b8): the identity from Tyre::init; turned by
    // stepRotationMatrix. Read by nothing in the physics.
    core::mat44f localWheelRotation_;
    const int* carSleepingFrames_ = nullptr;
    const int* carFramesToSleep_ = nullptr;
    core::vec3f worldPosition_, contactPoint_, contactNormal_, roadRight_, roadHeading_;
    core::vec3f unmodifiedContactPoint_{};
    float absOverride_ = 1.0f, aiMult_ = 1.0f, localMX_ = 0, oldAngularVelocity_ = 0;
    float slidingVelocityX_ = 0, slidingVelocityY_ = 0, roadVelocityX_ = 0, totalHubVelocity_ = 0;
    float brakeTorque_ = 0, handBrakeTorque_ = 0, electricTorque_ = 0;
};

} // namespace oac::physics
