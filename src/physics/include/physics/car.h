#pragma once

// The car as far as it is reversed (Car, ksPhysicsAC, acs.exe 1.16.4;
// docs/functions/ksPhysicsAC.md): the body and its mass, the fuel tank on a
// fixed joint, four DWB suspensions, four V10 tyres, the brakes, the setup,
// and Car::step's speed-dependent joint stiffness, updateBodyMass, and the
// brake, suspension, tyre and setup steps of stepComponents in their order.
//
// The drivetrain and the engine: 2WD (physics/drivetrain.h). The anti-roll
// bars (physics/antiroll_bar.h). Placing the car: forceRotation and
// forcePosition.
//
// The aerodynamics: AeroMap and its wings (physics/aero.h).
//
// Not reversed yet, so absent: AWD, gear changes, heave springs, DRS, the
// dynamic wing controllers, the force feedback and vibrations of the controls
// provider (physics/car_controls.h), electronics, the thermal model's heat flows, the fuel consumption.

#include "kscommon/ini_reader.h"
#include "model/kn5.h"
#include "physics/abs.h"
#include "physics/autoblip.h"
#include "physics/autoclutch.h"
#include "physics/autoshifter.h"
#include "physics/aero.h"
#include "physics/antiroll_bar.h"
#include "physics/brakes.h"
#include "physics/car_body.h"
#include "physics/car_controls.h"
#include "physics/car_physics_state.h"
#include "physics/drivetrain.h"
#include "physics/engine.h"
#include "physics/lap_invalidator.h"
#include "physics/time_transponder.h"
#include "physics/spline_locator.h"
#include "physics/setup.h"
#include "physics/setup_screen.h"
#include "physics/speed_limiter.h"
#include "physics/stability_control.h"
#include "physics/steering.h"
#include "physics/suspension.h"
#include "physics/traction_control.h"
#include "physics/tyre.h"

#include <atomic>
#include <cstdio>
#include <functional>
#include <memory>

namespace oac::physics {

struct CarFiles {
    const ks::INIReader* car;          // car.ini
    const ks::INIReader* suspensions;  // suspensions.ini
    const ks::INIReader* tyres;        // tyres.ini
    const ks::INIReader* drivetrain;   // drivetrain.ini
    const ks::INIReader* brakes;       // brakes.ini
    const ks::INIReader* setup;        // setup.ini, or null when the car has none
    const ks::INIReader* engine;       // engine.ini
    CurveReader curves;              // the car's .lut files (data.acd or data/)
    const ks::INIReader* aero = nullptr; // aero.ini
    const ks::INIReader* electronics = nullptr; // electronics.ini (TractionControl, ABS)
    const ks::INIReader* colliders = nullptr;   // colliders.ini (CarColliderManager)
    // The main thread's CRT rand state (the suspensions draw from it while
    // the car is built); null draws nothing.
    core::CrtRandom* mainRandom = nullptr;
    const ks::INIReader* ai = nullptr;          // ai.ini (AutoShifter's fallback [GEARS])
    std::string unixName;                     // Car::unixName: the car's folder (log prints)
};

// Car::bounds (acs.pdb CarBounds), set by Car::initColliderMesh.
struct CarBounds {
    core::vec3f min, max;
    float length = 0.0f, width = 0.0f, lengthFront = 0.0f, lengthRear = 0.0f;
};

// GearChanger (acs.pdb, 0x18). step (0x1402bab50), in stepComponents before
// Drivetrain::step: with requestedGearIndex −1, a rising gearUp → gearUp, a
// rising gearDn → gearDown (each result kept in was…Triggered), the last
// states kept; else setCurrentGear(requestedGearIndex, false).
struct GearChanger {
    bool wasGearUpTriggered = false, wasGearDnTriggered = false;
    bool lastGearUp = false, lastGearDn = false;
};

class Car : public ICarStep {
public:
    Car(PhysicsCore& core, PhysicsEngine& engine, const TrackSurfaces& track, const CarFiles& files);
    ~Car() override;

    // Placing the car (docs/functions/ksPhysicsAC.md, "Placing the car"):
    // Car::forceRotation (0x140270040) to face `dir`, Car::forcePosition
    // (0x14026fe10) with `pos` on the ground (lifted by getBaseCarHeight +
    // 0.01), both as CarAvatar::forcePosition's physics-thread lambda calls
    // them (forcePosition's TimeTransponder::invalidate included). The
    // spline locator: not ported. The lambda's setDamageLevel(0) and
    // resetSuspensionDamageLevel are the caller's.
    void forceRotation(const core::vec3f& dir);
    void forcePosition(const core::vec3f& pos, bool invalidateLap);
    // Car::initColliderMesh (0x140273b20), called by CarAvatar::initPhysics
    // right after Car::Car with collider.kn5's root->children[0]->children[0]
    // (the mesh, its vertices as stored) and makeBodyMatrix(identity) — the
    // car.ini GRAPHICS_OFFSET / GRAPHICS_PITCH_ROTATION matrix.
    void initColliderMesh(const model::Kn5Node& mesh, const core::mat44f& matrix);
    const CarBounds& bounds() const { return bounds_; }
    unsigned physicsGUID() const { return physicsGUID_; }
    // Car::accG (g, body frame), set each Car::step; the page's accG.
    const core::vec3f& accG() const { return accG_; }
    // Car::getTotalMass (0x140272570): (((body + hub 0) + hub 1) + hub 2) +
    // hub 3 (ISuspension +0x90), with `withFuel` + (float)fuel · fuelKG.
    float getTotalMass(bool withFuel) const;
    float powerClassIndex() const { return powerClassIndex_; }
    void reset();                     // Car::reset (0x1402758e0), the ported parts
    float getBaseCarHeight() const;   // RaceEngineer::getBaseCarHeight (0x14027ba00)

    void stepPreCacheValues(float dt) override;
    void step(float dt) override;

    // Collisions (docs/functions/ksPhysicsAC.md, "Collisions").
    const RigidBody* collisionBody() const override { return body_.get(); }
    // Car::onCollisionCallBack (0x140274650): the times, the engine's
    // blow-up, the damage zones, the suspensions' damage, the event pushed
    // onto PhysicsEngine::eventQueue, evOnCollisionEvent.
    void onCollisionCallBack(RigidBody* b1, ICollisionObject* gd1, RigidBody* b2, ICollisionObject* gd2,
                             const core::vec3f& normal, const core::vec3f& pos, float depth) override;
    // setDamageLevel(v) (0x140275b20): all five zones; (v, zone)
    // (0x140275b50): one.
    void setDamageLevel(float v) {
        for (float& z : damageZoneLevel_) z = v;
    }
    void setDamageLevel(float v, int zone) { damageZoneLevel_[zone] = v; }
    // resetSuspensionDamageLevel (0x140275970): every suspension's
    // resetDamage (ISuspension +0x80).
    void resetSuspensionDamageLevel() {
        for (auto& s : suspensions_) s->resetDamage();
    }
    const float* damageZoneLevel() const { return damageZoneLevel_; }
    double lastCollisionTime() const { return lastCollisionTime_; }
    double lastCollisionWithCarTime() const { return lastCollisionWithCarTime_; }
    // acs.pdb OnCollisionEvent (0x28).
    struct OnCollisionEvent {
        const RigidBody* body = nullptr; // 0x0: the other body (null: static)
        float relativeSpeed = 0.0f;      // 0x8: km/h
        core::vec3f worldPos;            // 0xc
        core::vec3f relPos;              // 0x18: body-local
        std::uint32_t colliderGroup = 0; // 0x24
    };
    // Car::evOnCollisionEvent (+0xa0, Event<OnCollisionEvent>): who
    // subscribes is not read (docs/not-ported.md); empty here.
    std::vector<std::function<void(const OnCollisionEvent&)>> evOnCollisionEvent;

    // What the setup screen does to the player's car when the session loads
    // (physics/setup_screen.h): the default compound and every setup.ini item
    // through its spinner. Applied by the next step's SetupManager::step.
    void applySetupScreen(const ks::INIReader& setupIni, const ks::INIReader& tyresIni);
    SetupManager& setupManager() { return *setupManager_; }
    BrakeSystem& brakeSystem() { return *brakeSystem_; }
    Drivetrain& drivetrain() { return *drivetrain_; }
    TractionControl& tractionControl() { return tractionControl_; }
    ABS& abs() { return abs_; }
    Autoclutch& autoClutch() { return autoClutch_; }
    AutoBlip& autoBlip() { return autoBlip_; }
    AutoShifter& autoShift() { return autoShift_; }
    StabilityControl& stabilityControl() { return stabilityControl_; }
    const LapInvalidator& lapInvalidator() const { return lapInvalidator_; } // Car::lapInvalidator (+0x3a18)
    TimeTransponder& transponder() { return transponder_; }                  // Car::transponder (+0x1f8)
    const SplineLocator& splineLocator() const { return splineLocator_; }    // Car::splineLocator (+0x3e38)
    const SplineLocatorData& splineLocatorData() const { return splineLocatorData_; } // +0x3ad0
    float carHalfWidth() const { return carHalfWidth_; }
    // Car::postStep(dt) (0x140275430): run by Car::Car's handler on the
    // engine's evOnStepCompleted (lambda e472007d, 0x14026ef00: `XORPS
    // XMM1,XMM1; JMP postStep` — dt is 0.0f): the car's evOnStepComplete
    // handlers and SlipStream::setPosition (not ported), then
    // splineLocatorData from the locator — sideVelocity divides by that 0.
    void postStep(float dt);
    const TimeTransponder& transponder() const { return transponder_; }
    AeroMap& aeroMap() { return aero_; } // Car::aeroMap (+0xab8)
    float ballastKG() const { return ballastKG_; }
    float airDensity() const { return aero_.airDensity; } // aeroMap.airDensity
    // Car::getCGHeight (0x1402703b0): body->getPosition().y (vtable +0xa0)
    // − (Σ tyres' contactPoint.y, from 0) · 0.25f (0x3e800000).
    float getCGHeight() const;
    // RaceEngineer::getOptimalBrake (0x14027c320): the brake input at which
    // the axle that locks first just reaches its tyres' grip (SpeedLimiter).
    float getOptimalBrake() const;
    CarControls controls; // Car::controls (+0x140)
    // Car::getSpeed (0x140272160): valueCache.speed, set by stepPreCacheValues.
    float getSpeed() const { return speed_; }
    // Car::lightsOn (+0x3c7c): false from Car::Car; Car::step (0x140275da0)
    // flips it on a rising getAction(eHeadlightsSwitch) of the provider
    // (lastLigthSwitchState +0x3c7d). getPhysicsState: statusBytes bit 0.
    bool lightsOn = false;

    // The controls (docs/functions/ksPhysicsAC.md, "The controls").
    // Car::lockControls (0x1402745f0): isControlsLocked (+0x3d14) = lock.
    void lockControls(bool lock) { isControlsLocked_ = lock; }
    bool isControlsLocked() const { return isControlsLocked_; }
    // Car::lockControlsUntil(time, start) (0x140274600): time 0 → 0; a
    // lock still ahead (lockControlsTime > physicsTime) is extended by
    // time; otherwise lockControlsTime = time + start.
    void lockControlsUntil(double time, double start);
    double lockControlsTime() const { return lockControlsTime_; }
    // Car::setControllerProvider (0x140275a70): the old provider deleted
    // (its virtual destructor with 1) — here the caller owns providers;
    // the new one set; the RTTI cast to AIDriver (its result unused) and
    // evOnControlsProviderChanged (no handler ported).
    void setControllerProvider(ICarControlsProvider* provider) { controlsProvider_ = provider; }
    ICarControlsProvider* controlsProvider() const { return controlsProvider_; }
    ICarControlsProvider* getControlsProvider() override { return controlsProvider_; }
    // Car::blackFlagged (+0x3d20): false from Car::Car; the penalty
    // manager sets it — not ported.
    bool blackFlagged() const { return blackFlagged_; }
    // Car::getPhysicsState (0x140270d70): the snapshot the main thread
    // reads (car_physics_state.h; docs/functions/ksPhysicsAC.md "The
    // physics state").
    void getPhysicsState(CarPhysicsState& s) override;
    // Car::getWingState (0x140272a20): AeroMap::getWingStatus (0x1402b5bc0)
    // — each wing's status with angle = Wing::getCurrentModifiedAngle
    // (0x1402b2b80: overrideStatus.overrideAngle when active, else
    // status.angleMult · status.angle) and isVertical = data.isVertical.
    void getWingState(std::vector<WingState>& out) override;
    // Car::getTyreThermalState (0x1402727b0).
    void getTyreThermalState(int i, TyreThermalState& s) const;
    // Car::isRetired (+0xf0): false from Car::Car; RaceManager::
    // finalizeCurrentSession sets it from the main thread (raceEngineer->
    // car->isRetired) — atomic here, as both threads touch it.
    std::atomic<bool> isRetired{false};
    // Car::isGentleStopping (+0x3a81): false from Car::Car; CarAvatar::
    // setGentleStop's lambda writes it; Car::step then holds gas 0, brake 0.2.
    bool isGentleStopping = false;
    // Car::pitPosition (+0x3a90): CarAvatar::setSpawnPositionIndex("PIT", i)
    // writes the PIT spawn matrix here from the main thread; its reader
    // (Car::getPitstopTime and the pit lane) is not ported.
    core::mat44f pitPosition;
    // Car::userFFGain (+0xec): 1.0 from Car::Car; CarAvatar::setUserFFGain's
    // lambda. Car::ffMult (+0x1e4): 0.003 from Car::Car, then car.ini
    // [CONTROLS] FFMULT · 0.001f (0x3a83126f) in initCarData. The force
    // feedback that reads both is not ported.
    float userFFGain = 1.0f;
    float ffMult = 0.003f;
    // Car::screenName (+0x3620): car.ini [INFO] SCREEN_NAME (Car::initCarData).
    std::string screenName;
    // Fields Car::Car sets whose writers (the pit stop request, the AI, the
    // penalty manager) are not ported; CarAvatar's getters read them:
    bool isRequestingPitStop = false;          // +0x3c74
    int aiLapsToComplete = -1;                 // +0x3c78
    double penaltyTimeAccumulator = 0.0;       // +0x3d28
    double penaltyTime = 0.0;                  // +0x3d30
    bool disableMinSpeedPenaltyClear = false;  // +0x3e2c
    // Car::tyreCompounds: tyres[0]'s compound names (Car::Car).
    std::vector<std::string> tyreCompounds;
    // Car::evOnTyreCompoundChanged {tyre, compound}: fired by Tyre::setCompound
    // on the physics thread.
    std::vector<std::function<void(int, int)>> evOnTyreCompoundChanged;
    // Car::slipStreamEffectGain (+0x3e24): 1.0 from Car::Car; SlipStream::
    // speedFactor (Car +0x3d0c): 0.5 from SlipStream's ctor, 0.25 from
    // Car::Car. Readers: Car::updateAirPressure (other cars' streams; with
    // one car the result is ρ) and the stream itself — not ported.
    float slipStreamEffectGain = 1.0f;
    float slipStreamSpeedFactor = 0.25f;
    // Car::setSlipStreamEffects(receive, speedFactor) (0x140275d40;
    // CarAvatar::setSlipStreamEffects 0x1400da740 forwards when it has a
    // physics car): "Car::setSlipStreamEffects: receive:%f speed_factor:%f",
    // then slipStreamEffectGain = 1.0 (0x3f800000 — `receive` only printed)
    // and slipStream.speedFactor = speedFactor · 0.5f (0x1414196ec).
    void setSlipStreamEffects(float receive, float speedFactor);
    // Car::setBallastKG (0x1402759e0): ballastKG = kg.
    void setBallastKG(float kg) { ballastKG_ = kg; }
    // Car::setRestrictor (0x140275d10): v = value · 0.0025f (0x3b23d70a);
    // acEngine.restrictor = v when 0 ≤ v ≤ 1, 1 above (or NaN), 0 below.
    void setRestrictor(float value);
    // Car::steerLock: car.ini [CONTROLS] STEER_LOCK (Car::initData).
    // CarAvatar::initPhysics (0x1400d7660) copies it into physicsInfo.steerLock.
    float steerLock() const { return steerLock_; }
    // Car::getPhysicsState (0x140270d70): physicsState.steer =
    // controls.steer · steerLock — degrees of steering wheel.
    float physicsStateSteer() const { return controls.steer * steerLock_; }
    // Car::getPhysicsState's wheel matrices (0x140270d70, the loop over the
    // four tyres): suspensionMatrix[i] = suspension i's getHubWorldMatrix
    // (ISuspension vtable +8); tyreMatrix[i] = Tyre::getFinalTyreRotation
    // with the hub matrix's translation (M41..M43) and the rotation's M44.
    core::mat44f physicsStateSuspensionMatrix(int i) const;
    core::mat44f physicsStateTyreMatrix(int i) const;
    // physicsState.groundPlane: plane4f(tyres[0..2].unmodifiedContactPoint)
    // (plane4f::plane4f(a, b, c) 0x140117ed0, from the disassembly): n =
    // (c − a) × (b − a) as (cz·by − cy·bz, cx·bz − cz·bx, cy·bx − cx·by);
    // l² = (ny² + nx²) + nz²; l² ≤ 0 (or a NaN: COMISS/JBE) → normal 0,
    // d 0; else n · (1/√l²) and d = −((n.y·a.y + n.x·a.x) + n.z·a.z).
    struct Plane {
        core::vec3f normal;
        float d = 0.0f;
    };
    Plane physicsStateGroundPlane() const;

    RigidBody& body() { return *body_; }
    Suspension& suspension(int i) { return *suspensions_[i]; }
    Tyre& tyre(int i) { return *tyres_[i]; }
    const Tyre& tyre(int i) const { return *tyres_[i]; }
    const AntirollBar& antirollBar(int i) const { return antirollBars_[i]; }
    RigidBody& fuelTankBody() { return *fuelTankBody_; }

    // An instrument, not behaviour: called before (after == false) and after
    // each component group of stepComponents — "suspensions", "tyres",
    // "steering", "drivetrain", "antirollBars" — for tools/ode_oracle.
    std::function<void(const char* group, bool after)> stageHook;
    double fuel() const { return fuel_; }
    // Car::setRequestedFuel (0x140275cb0): prints "Car::setRequestedFuel: %f",
    // fuel = litres; with `requested` also requestedFuel (what reset restores).
    void setRequestedFuel(float litres, bool requested) {
        std::printf("Car::setRequestedFuel: %f\n", static_cast<double>(litres));
        fuel_ = static_cast<double>(litres);
        if (requested) requestedFuel_ = litres;
    }
    const CarBodyMass& bodyMass() const { return mass_; }
    float fuelKG() const { return fuelKG_; }
    PhysicsCore& core() { return core_; }

private:
    void updateBodyMass();

    PhysicsCore& core_;
    PhysicsEngine& engine_;
    std::unique_ptr<RigidBody> body_;
    std::unique_ptr<RigidBody> fuelTankBody_;
    dJointID fuelTankJoint_ = nullptr;
    CarBodyMass mass_;
    float fuelKG_ = 0.74f; // Car::Car (0x14026bf00)
    double fuel_ = 0.0;
    float ballastKG_ = 0.0f;        // Car::ballastKG: who sets it (the session's ballast) is not ported, 0
    double fuelConsumptionK_ = 0.0; // Car::fuelConsumptionK (+0x3dc0), [FUEL] CONSUMPTION
    float requestedFuel_ = 0.0f;  // Car::requestedFuel (the starting fuel)
    core::vec3f fuelTankPos_;     // [FUELTANK] POSITION, body-local
    std::unique_ptr<Suspension> suspensions_[4];
    std::unique_ptr<Tyre> tyres_[4];
    std::unique_ptr<SetupManager> setupManager_;
    std::unique_ptr<BrakeSystem> brakeSystem_;
    std::unique_ptr<Drivetrain> drivetrain_;
    AntirollBar antirollBars_[2]; // Car::antirollBars: front (hubs 0, 1), rear (2, 3)
    SteeringSystem steering_;
    // Car::damageZoneLevel (+0x3de0, float[5]): front, rear, left, right,
    // and the overall (4); onCollisionCallBack raises them, setDamageLevel
    // sets them.
    float damageZoneLevel_[5] = {};
    double lastCollisionTime_ = 0.0;        // Car::lastCollisionTime (+0x3508; 0 from the ctor)
    double lastCollisionWithCarTime_ = 0.0; // Car::lastCollisionWithCarTime (+0x3c30; 0 from the ctor)
    AeroCar aeroCar_;
    AeroMap aero_; // Car::aeroMap
    ABS abs_;                         // Car::abs (+0x958)
    GearChanger gearChanger_;         // Car::gearChanger
    Autoclutch autoClutch_;           // Car::autoClutch (+0x3090)
    AutoBlip autoBlip_;               // Car::autoBlip (+0x3340)
    AutoShifter autoShift_;           // Car::autoShift (+0x33e8)
    bool isGearboxLocked_ = false;    // Car::isGearboxLocked (the session-start lock is not ported)
    TractionControl tractionControl_; // Car::tractionControl
    StabilityControl stabilityControl_; // Car::stabilityControl (+0x34f0)
    LapInvalidator lapInvalidator_;     // Car::lapInvalidator (+0x3a18)
    TimeTransponder transponder_;       // Car::transponder (+0x1f8)
    SplineLocator splineLocator_;       // Car::splineLocator (+0x3e38)
    SplineLocatorData splineLocatorData_; // Car::splineLocatorData (+0x3ad0)
    // Car::carHalfWidth: 1.0 from Car::Car's field writes, then at its end
    // max(RaceEngineer::getFrontTrack, getRearTrack) · 0.5f (0x3f000000) +
    // 0.3f (0x3e99999a); each track |suspension's getBasePosition().x ·
    // 2.0f| (0x14027c010 front: suspension 0; 0x14027c9e0 rear: 2).
    float carHalfWidth_ = 1.0f;
    SpeedLimiter speedLimiter_;        // Car::speedLimiter (+0xaa8)
    bool penaltyWarned_ = false;        // ours: the not-ported warning printed once
    // The controls (Car::Car: isControlsLocked false, lockControlsTime 0,
    // controlsProvider null — car_core.c lines of the ctor).
    bool isControlsLocked_ = false;              // +0x3d14
    double lockControlsTime_ = 0.0;              // +0x3d18
    bool blackFlagged_ = false;                  // +0x3d20
    ICarControlsProvider* controlsProvider_ = nullptr; // +0x3d80
    bool lastLigthSwitchState_ = false;          // +0x3c7d (acs.pdb's spelling)
    float vibrationPhase_ = 0.0f;                // +0x3e18
    float slipVibrationPhase_ = 0.0f;            // +0x3e1c
    // Car::pollControls (0x140274e70), called by Car::step.
    void pollControls(float dt);
    // [CONTROLS] STEER_LOCK, STEER_RATIO (Car::initCarData; Car 0x174,
    // 0x178) and Car::step's finalSteerAngleSignal (0x8).
    float steerLock_ = 0.0f, steerRatio_ = 0.0f, finalSteerAngleSignal_ = 0.0f;
    float speed_ = 0.0f;
    unsigned physicsGUID_ = 0; // Car::physicsGUID (+0x3238): the engine's car count at construction
    float powerClassIndex_ = 0.0f; // Car::powerClassIndex (+0xc), set at the end of Car::Car
    core::vec3f lastVelocity_{}; // Car::lastVelocity (+0x3d88)
    core::vec3f accG_{};         // Car::accG (0 from Car::Car)
    CarBounds bounds_;
    int framesToSleep_ = 50; // 0x32 (Car::Car, Car::forcePosition)
    int sleepingFrames_ = 0;
    // Car::ridePickupPoint (+0x3df4, vec3f[2]): 0 from Car::Car; after
    // initHeaveSprings, z = suspensions[0] / [2]'s getBasePosition().z
    // (ISuspension +0x50). Car::computeRideHeight reads it.
    core::vec3f ridePickupPoint_[2]{};
    // Car::computeRideHeight (0x14026fc90).
    float computeRideHeight(int i, const Plane& plane) const;
};

} // namespace oac::physics
