#pragma once

// The car's aerodynamics: AeroMap and Wing (ksPhysicsAC, acs.exe 1.16.4;
// docs/functions/ksPhysicsAC.md, "AeroMap and Wing"). aero.ini's WING_n and
// FIN_n sections become wings, each a lift and a drag force at its position
// from its AOA tables; a car without wings has one body-wide DATA section.
//
// Not ported: DynamicWingController (aero.ini DYNAMIC_CONTROLLER_n — the
// sections are counted and reported, their wings marked hasController as
// the original does), SlipStream (only its two aero.ini multipliers are
// read), DRS. The damage zones' levels come from Car::damageZoneLevel
// (Car::onCollisionCallBack raises them; at 0 the damage branch leaves cd
// and cl unchanged, bit for bit).

#include "config/curve.h"
#include "kscommon/ini_reader.h"
#include "core/math.h"
#include "physics/curve_reader.h"

#include <string>
#include <vector>

namespace oac::physics {

class PhysicsEngine;
class RigidBody;
class Suspension;
class Tyre;

// plane4f (kml, 0x10): the plane through three points (ctor 0x140117ed0).
struct Plane4f {
    core::vec3f normal{};
    float d = 0.0f;
    Plane4f() = default; // CarPhysicsState::groundPlane
    Plane4f(const core::vec3f& p1, const core::vec3f& p2, const core::vec3f& p3);
};

// What the aero reads of its car (acs.pdb names on the Car side).
struct AeroCar {
    RigidBody* body = nullptr;
    const Tyre* tyres[4] = {};
    const Suspension* suspensions[4] = {};
    const PhysicsEngine* engine = nullptr;
    const float* damageZoneLevel = nullptr; // Car::damageZoneLevel (+0x3de0, float[5])
    // What DynamicWingController::getInput (0x1402a9ef0) reads from the car:
    // controls.brake / gas / steer and Car::getSpeed (m/s). Car::accG is not
    // ported: LATG / LONG read 0 (stated where read).
    const float* brake = nullptr;
    const float* gas = nullptr;
    const float* steer = nullptr;
    const float* speed = nullptr;
};

// DynamicWingController (acs.pdb, 0xb0): one [DYNAMIC_CONTROLLER_n] of
// aero.ini acting on a wing's angle.
struct DynamicWingController {
    enum class Input { Undefined, Brake, Gas, Steer, LatG, LonG, SpeedKMH, SusTravelLR, SusTravelRR };
    enum class Combinator { Undefined, Add, Mult };
    // DynamicWingController::DynamicWingController (0x1402a9df0) →
    // initCommon (0x1402aa0d0): INPUT (BRAKE, GAS, STEER, LATG, LONG,
    // SPEED_KMH, SUS_TRAVEL_LR, SUS_TRAVEL_RR), COMBINATOR (ADD, MULT), LUT
    // (content/cars/<car>/data/<LUT>), FILTER → filter = ((1 − FILTER) ·
    // 1.3333334f (0x3faaaaab)) · 333.33334f (0x43a6aaab), UP_LIMIT,
    // DOWN_LIMIT; outputAngle 0.
    DynamicWingController(const AeroCar& car, const ks::INIReader& ini, const std::string& section,
                          const CurveReader& curves);
    float getInput() const; // 0x1402a9ef0
    void step();            // 0x1402aaa70

    float outputAngle = 0.0f; // +0x0
    float upLimit = 0.0f;     // +0x4
    float downLimit = 0.0f;   // +0x8
    Combinator combinatorMode = Combinator::Undefined; // +0xc
    Input inputVar = Input::Undefined;                 // +0x10
    config::Curve lut;        // +0x18
    float filter = 0.0f;      // +0x98
    const AeroCar* car = nullptr; // +0xa8 (the CarPhysicsState branch, +0xa0, is a replay's: not used)
};

// Car::getGroundWindVector (0x140270c00): the wind without its component
// along the plane of tyres 0–2's unmodifiedContactPoint, times 0.44f
// (0x3ee147ae).
core::vec3f groundWindVector(const AeroCar& car);
// RaceEngineer::getPointGroundHeight (0x14027c550): the mean height of `p`
// over the planes of tyres (0,1,2) and (0,1,3)'s contactPoint.
float pointGroundHeight(const AeroCar& car, const core::vec3f& p);
// RaceEngineer::getPointFrontShare (0x14027c4d0): 1 − (p.z − front.z) /
// (rear.z − front.z) with suspensions 0 and 2's getBasePosition.
float pointFrontShare(const AeroCar& car, const core::vec3f& p);

// WingData (acs.pdb, 0x250; ctor 0x1402b22c0 zeroes everything).
struct WingData {
    std::string name;
    float chord = 0.0f;
    float span = 0.0f;
    core::vec3f position{};
    config::Curve lutAOA_CL, lutAOA_CD, lutGH_CL, lutGH_CD;
    float clGain = 0.0f;
    float cdGain = 0.0f;
    bool hasController = false;
    float yawGain = 0.0f;
    float area = 0.0f;
    bool isVertical = false;
};

// WingState (acs.pdb, 0x44; zeroed in Wing's ctor, angleMult 1).
struct WingState {
    float aoa = 0.0f, cd = 0.0f, cl = 0.0f, angle = 0.0f, inputAngle = 0.0f, groundHeight = 0.0f, frontShare = 0.0f;
    float dragKG = 0.0f, liftKG = 0.0f, angleMult = 1.0f, groundEffectLift = 0.0f, groundEffectDrag = 0.0f, yawAngle = 0.0f;
    bool isVertical = false; // never written by the ported code
    core::vec3f liftVector{};
};

// WingOverrideDef (acs.pdb, 0x8).
struct WingOverrideDef {
    float overrideAngle = 0.0f;
    bool isActive = false;
};

class AeroMap;

// Wing (acs.pdb, 0x310).
class Wing {
public:
    // Wing::Wing (0x1402b1340): section "WING_<index>", or "FIN_<index>"
    // when `vertical`.
    Wing(const AeroCar& car, const AeroMap& map, const ks::INIReader& aeroIni, int index, bool vertical,
         const CurveReader& curves);

    void step(float dt);                      // 0x1402b2bc0
    void addDrag(const core::vec3f& v);       // 0x1402b2420
    void addLift(const core::vec3f& v);       // 0x1402b2730

    WingData data;
    WingState status;
    float damageCL[5] = {}; // ZONE_<FRONT|REAR|LEFT|RIGHT|CENTER>_CL (CENTER never read)
    float damageCD[5] = {};
    bool hasDamage = false; // set when [HEADER] VERSION > 1
    WingOverrideDef overrideStatus;
    // 300.0f each, Wing's ctor.
    const float SPEED_DAMAGE_COEFF = 300.0f;
    const float SURFACE_DAMAGE_COEFF = 300.0f;
    std::vector<DynamicWingController> dynamicControllers; // Wing::dynamicControllers

private:
    // Wing::stepDynamicControllers (0x1402b2dd0): with controllers, from
    // status.inputAngle each controller steps and is combined (ADD: +
    // outputAngle, MULT: · outputAngle), then clamped to [downLimit,
    // upLimit]; the result is status.angle. No controllers: nothing.
    void stepDynamicControllers(float dt);
    float damageLevel(const float* zone) const;

    const AeroCar* car_;
    const AeroMap* map_;
};

// AeroMap (acs.pdb, 0x70).
class AeroMap {
public:
    // AeroMap::init (0x1402b5ca0) and loadINI (0x1402b5d50). Car::initAeroMap
    // (0x140272a80) passes the front and rear suspensions' base positions with
    // x = y = 0, but init stores neither: frontApplicationPoint and
    // rearApplicationPoint stay (0,0,0) from Car's ctor.
    void init(const AeroCar& car, const ks::INIReader& aeroIni, const CurveReader& curves);
    AeroMap() = default;
    AeroMap(const AeroMap&) = delete;
    AeroMap& operator=(const AeroMap&) = delete;

    void step(float dt);                   // 0x1402b7150
    void addDrag(const core::vec3f& v);    // 0x1402b5860 (no wings only)
    void addLift(const core::vec3f& v);    // 0x1402b5a90 (no wings only)

    // init's defaults: area 1, CD/CL 0, frontShare 0.5, CDX/CDY 0, CDA 0.1f
    // (0x3dcccccd), airDensity 1.221f (0x3f9c49ba) — replaced every step by
    // Car::updateAirPressure.
    float referenceArea = 1.0f, CD = 0.0f, CL = 0.0f, frontShare = 0.5f, CDX = 0.0f, CDY = 0.0f, CDA = 0.1f;
    float dynamicCD = 0.0f, dynamicCL = 0.0f;
    float airDensity = 1.221f;
    std::vector<Wing> wings;
    core::vec3f frontApplicationPoint{}, rearApplicationPoint{};

    // aero.ini [SLIPSTREAM] EFFECT_GAIN_MULT / SPEED_FACTOR_MULT, written by
    // loadINI into Car::slipStream (not ported); kept here only when present.
    bool hasSlipStreamSection = false;
    float slipStreamEffectGainMult = 0.0f, slipStreamSpeedFactorMult = 0.0f;
    int dynamicControllerCount = 0; // DYNAMIC_CONTROLLER_n sections (not ported)

private:
    const AeroCar* car_ = nullptr;
};

} // namespace oac::physics
