#pragma once

// PhysicsEngine::step (acs.exe 0x140264760; docs/functions/ksPhysicsAC.md):
// the order of one physics step. Track, wind and the car's internals are
// later blocks; their places in the order are fixed here.

#include "config/curve.h"
#include "core/math.h"
#include "physics/core.h"
#include "physics/physics_event.h"
#include "physics/time_line.h"
#include "physics/track_ai.h"

#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace oac::physics {

struct CarPhysicsState;
struct WingState;
class ICarControlsProvider;

// What PhysicsEngine calls on a car: step calls Car::stepPreCacheValues and
// Car::step; getPhysicsStates calls Car::getPhysicsState and getWingState.
class ICarStep {
public:
    virtual ~ICarStep() = default;
    virtual void stepPreCacheValues(float dt) = 0;
    virtual void step(float dt) = 0;
    virtual void getPhysicsState(CarPhysicsState&) {}
    virtual void getWingState(std::vector<WingState>&) {}
    virtual ICarControlsProvider* getControlsProvider() { return nullptr; } // Car::getControlsProvider
    // Car::body (+0x118), which PhysicsEngine::onCollisionCallBack compares
    // the contact's bodies with; null: none.
    virtual const RigidBody* collisionBody() const { return nullptr; }
    // Car::onCollisionCallBack (0x140274650).
    virtual void onCollisionCallBack(RigidBody*, ICollisionObject*, RigidBody*, ICollisionObject*,
                                     const core::vec3f& /*normal*/, const core::vec3f& /*pos*/, float /*depth*/) {}
};

// SessionInfo (acs.pdb): what PhysicsEngine knows of the session.
struct SessionInfo {
    int type = 0;              // SessionType; Undefined (0) from the ctor
    double startTimeMS = 0.0;
    double timeSecs = 0.0;     // DURATION_MINUTES · 60 (0x42700000)
    int laps = 0;
    int index = 0;
};

class PhysicsEngine : public ICollisionCallback {
public:
    // The ctor's core->setCollisionCallback(this) (IPhysicsCore +0x48,
    // 0x140262430; ksPhysicsAC.md "PhysicsEngine's constructor").
    explicit PhysicsEngine(PhysicsCore& core) : core_(core) { core_.setCollisionCallback(this); }
    ~PhysicsEngine() override = default;
    PhysicsEngine(const PhysicsEngine&) = delete;
    PhysicsEngine& operator=(const PhysicsEngine&) = delete;

    // onCollisionCallBack (0x140264020): when only b2 is some car's body,
    // the pairs are swapped (the car first); then every car's
    // Car::onCollisionCallBack.
    void onCollisionCallBack(RigidBody* b1, ICollisionObject* gd1, RigidBody* b2, ICollisionObject* gd2,
                             core::vec3f normal, core::vec3f pos, float depth) override;
    // eventQueue (+0x30): Car::onCollisionCallBack's events, popped by
    // Sim::stepPhysicsEvent on the main thread.
    PhysicsEventQueue eventQueue;
    PhysicsCore& getCore() { return core_; } // PhysicsEngine::getCore (0x140263a80)

    // In the original's order: times and counter, evOnPreStep, Track::step,
    // stepWind, every car's stepPreCacheValues, every car's step, the core
    // (collision + dWorldStep), evOnStepCompleted. Cars are stepped in order
    // on this thread — the original's thread pool only spreads cars over
    // threads (whether that can change results is not established).
    void step(float dt, double physicsTime, double gameTime);

    void addCar(ICarStep* car) { cars_.push_back(car); }
    // The engine's car count — Car::Car takes it as its physicsGUID
    // (0x14026c87b) before the car is added.
    std::size_t carCount() const { return cars_.size(); }
    // PhysicsEngine::getPhysicsStates (0x140263ac0): both vectors resized
    // to the cars plus the additional physics providers (none here) when
    // their size differs, then per car Car::getPhysicsState into its
    // element and Car::getWingState. The elements persist between calls.
    void getPhysicsStates(std::vector<CarPhysicsState>& states, std::vector<std::vector<WingState>>& wings);
    // PhysicsEngine::stepPaused (0x140265320), the paused drive thread's
    // call: car 0's controls provider, when it has one, gets
    // setVibrations({0}) (vtable +0x48) and sendFF(0, 0, 0) (+0x18).
    void stepPaused();

    // The new session on the physics thread: PhysicsAvatar's evOnNewSession
    // handler (lambda 5253f544, 0x140121220) queues lambda 910a5785
    // (0x1401213f0), which prints `PhysicsAvatar:: SESSION INFO RECEIVED`,
    // calls setSessionInfo (0x140264560: the info copied, then
    // core->resetCollisions()), runs the evOnNewSessionPhysics handlers
    // (Car::onNewSession 0x140274c30: isRetired, the black flag, the
    // performance meter — nothing of the step's state; not ported), and
    // ends with core->setNoCollisionSteps(250) (0xfa).
    void onNewSession(const SessionInfo& info);
    const SessionInfo& sessionInfo() const { return sessionInfo_; }
    // setCurrentSessionStartTime (0x140264590): sessionInfo.startTimeMS = t
    // (RaceManager::startRace's lambda on the physics thread).
    void setCurrentSessionStartTime(double t) { sessionInfo_.startTimeMS = t; }
    // hasSessionStarted (0x140263c70): t + startTimeMS < physicsTime.
    bool hasSessionStarted(double t) const { return t + sessionInfo_.startTimeMS < physicsTime_; }

    std::vector<std::function<void(double)>> onPreStep;      // evOnPreStep
    std::vector<std::function<void(double)>> onStepCompleted; // evOnStepCompleted (with physicsTime)
    std::function<void(float)> trackStep;  // Track::step — not reversed yet
    // PhysicsEngine::track's timing lines (Track +0x28, +0x88, +0x130),
    // filled by TrackAvatar::initTimeLines before any car is built (Car::Car
    // hands them to TimeTransponder::init).
    TrackTiming trackTiming;
    // PhysicsEngine::track's best-lap spline and starting bounds
    // (physics/track_ai.h), loaded before the time lines (Track::initAISpline
    // in TrackAvatar::initPhysics, before initTimeLines).
    TrackAI trackAI;
    std::function<void(float)> windStep;   // an instrument: called right after stepWind

    // The fields PhysicsEngine::PhysicsEngine (0x140262430) sets, in its
    // order; docs/functions/ksPhysicsAC.md, "PhysicsEngine's constructor".
    // PhysicsEngine::ambientTemperature (+0x100), roadTemperature (+0x104):
    // the ctor writes 26 / 32, then, after reading assetto_corsa.ini, 26 /
    // 30. The session's values (race.ini [TEMPERATURE], read by
    // RaceManager::initOffline) reach it by a path not read yet — the caller
    // sets them. roadTemperature is read by TyreThermalModel::addThermalInput
    // (0x1402ad090).
    float ambientTemperature = 26.0f;
    float roadTemperature = 30.0f;
    float fuelConsumptionRate = 1.0f; // ctor 1.0; assists.ini FUEL_RATE (DrivingAssistManager)
    float tyreConsumptionRate = 1.0f; // ctor 1.0; assists.ini TYRE_WEAR (DrivingAssistManager)
    // Force feedback (FF_EXPERIMENTAL in system/cfg/assetto_corsa.ini):
    // ENABLE_GYRO → gyroWheelGain 0.004 (else 0), spinTorqueGain 0,
    // DAMPER_MIN_LEVEL, DAMPER_GAIN; flatSpotFFGain 0.05, mzLowSpeedReduction
    // {3 km/h, 0.5}. Not used yet (the force feedback is not ported).
    float flatSpotFFGain = 0.05f, gyroWheelGain = 0.0f, spinTorqueGain = 0.0f;
    float damperMinValue = 0.0f, damperGain = 1.0f;
    float mzLowSpeedReductionKMH = 3.0f, mzLowSpeedReductionMin = 0.5f;
    bool isEngineStallEnabled = true;     // ctor: false, then true
    double lockGearboxAtStartTimeMS = 0.0; // initOffline's ksRand()·1000 + 5000 (applyRaceIni); isGearboxLocked not ported
    int allowedTyresOut = -1;             // RaceManager::initOffline → setAllowedTyresOut; LapInvalidator
    // PhysicsEngine::penaltyMode (+0xd4, PenaltyMode: 0 CutGas, 1
    // InvalidateLap, 2 RecoverTime, 3 Nothing, 4 CutDetection): Nothing from
    // the ctor; who changes it is not read. LapInvalidator.
    int penaltyMode = 3;
    // PhysicsEngine::getAirDensity (0x140263a60): 1.2922f (0x1404f5edc) −
    // 0.0041f (0x1404f5ec8) · ambientTemperature.
    float getAirDensity() const { return 1.2922f - ambientTemperature * 0.0041f; }
    // PhysicsEngine::mechanicalDamageRate (+0x108): 1.0 from the ctor
    // (0x140262430); who changes it later is not read.
    float mechanicalDamageRate = 1.0f;
    // PhysicsEngine::allowTyreBlankets (+0xb8): true from the ctor; read by
    // Tyre::stepThermalModel (0x140284ca0). DrivingAssistManager's ctor
    // (the read at 0x1400fc8b8) sets it to cfg/assists.ini [ASSISTS]
    // TYRE_BLANKETS != 0 — the caller does that.
    bool allowTyreBlankets = true;
    // Wind (PhysicsEngine::wind +0x158): zero from the ctor.
    struct Wind {
        core::vec3f vector{};      // +0x158, m/s, what the aero reads
        float speed = 0.0f;        // +0x164, Speed (m/s)
        float directionDeg = 0.0f; // +0x168
    } wind;
    // setWind (0x1402645a0): createFromAxisAngle((0,1,0), −deg · 0.017453f
    // (0x1414196dc)); vector = (row 1 · 0 + row 2 · 0 + row 3 · speed)
    // component-wise as the instructions group it; prints "Setting wind %f kmh
    // direction: %f deg" and the vector.
    void setWind(float speedMS, float directionDeg);
    // DynamicTempData (ctor 0x140132cd0: curve, temperatureStartTime 0, road
    // 26, air 26). No physics function reads PhysicsEngine::dynamicTemp
    // (docs/functions/acs.md); kept for the session's state.
    struct DynamicTempData {
        config::Curve temperatureCurve;
        double temperatureStartTime = 0.0;
        float baseRoad = 26.0f, baseAir = 26.0f;
    } dynamicTemp;
    // setDynamicTempData (0x140141210): baseAir 0 → baseAir = max(baseAir,
    // 1), baseRoad = max(baseRoad, 1); then the copy.
    void setDynamicTempData(DynamicTempData d) {
        if (d.baseAir == 0.0f) {
            d.baseAir = 1.0f < d.baseAir ? d.baseAir : 1.0f;
            d.baseRoad = 1.0f < d.baseRoad ? d.baseRoad : 1.0f;
        }
        dynamicTemp = std::move(d);
    }
    // stepWind (0x140265380), from PhysicsEngine::step: unless speed < 0.01f
    // (0x1404ae7d8), vector = normalize(vector) · (speed · ((float)sin((
    // physicsTime − sessionInfo.startTimeMS) · 0.0001) · 0.1f + 1.0f)) — kept
    // only when every component is finite (_fdtest). Reads the absolute
    // physicsTime through the session start.
    void stepWind();

    double physicsTime() const { return physicsTime_; }
    double gameTime() const { return gameTime_; }
    std::uint32_t stepCounter() const { return stepCounter_; }

private:
    PhysicsCore& core_;
    std::vector<ICarStep*> cars_;
    SessionInfo sessionInfo_;
    double physicsTime_ = 0.0;
    double gameTime_ = 0.0;
    std::uint32_t stepCounter_ = 0;
};

} // namespace oac::physics
