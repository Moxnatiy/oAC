#pragma once

// PhysicsEngine::step (acs.exe 0x140264760; docs/functions/ksPhysicsAC.md):
// the order of one physics step. Track, wind and the car's internals are
// later blocks; their places in the order are fixed here.

#include "core/math.h"
#include "physics/core.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace oac::physics {

// What PhysicsEngine::step calls on a car (Car::stepPreCacheValues,
// Car::step).
class ICarStep {
public:
    virtual ~ICarStep() = default;
    virtual void stepPreCacheValues(float dt) = 0;
    virtual void step(float dt) = 0;
};

class PhysicsEngine {
public:
    explicit PhysicsEngine(PhysicsCore& core) : core_(core) {}

    // In the original's order: times and counter, evOnPreStep, Track::step,
    // stepWind, every car's stepPreCacheValues, every car's step, the core
    // (collision + dWorldStep), evOnStepCompleted. Cars are stepped in order
    // on this thread — the original's thread pool only spreads cars over
    // threads (whether that can change results is not established).
    void step(float dt, double physicsTime, double gameTime);

    void addCar(ICarStep* car) { cars_.push_back(car); }

    std::vector<std::function<void(double)>> onPreStep;      // evOnPreStep
    std::vector<std::function<void(double)>> onStepCompleted; // evOnStepCompleted (with physicsTime)
    std::function<void(float)> trackStep;  // Track::step — not reversed yet
    std::function<void(float)> windStep;   // PhysicsEngine::stepWind — not reversed yet

    // PhysicsEngine::ambientTemperature (+0x100): the session's air
    // temperature (race.ini [TEMPERATURE] AMBIENT in the measured runs; who
    // copies it in, and its value before that, is not read — the caller must
    // set it; 0 here is only "unset").
    float ambientTemperature = 0.0f;
    // PhysicsEngine::roadTemperature (+0x104): read by
    // TyreThermalModel::addThermalInput (0x1402ad090). Who writes it is not
    // read; the measured session's page publishes 32 (`roadTemp`, 0x124).
    // The caller must set it.
    float roadTemperature = 0.0f;
    // PhysicsEngine::getAirDensity (0x140263a60): 1.2922f (0x1404f5edc) −
    // 0.0041f (0x1404f5ec8) · ambientTemperature.
    float getAirDensity() const { return 1.2922f - ambientTemperature * 0.0041f; }
    // PhysicsEngine::mechanicalDamageRate (+0x108): 1.0 from the ctor
    // (0x140262430); who changes it later is not read.
    float mechanicalDamageRate = 1.0f;
    // PhysicsEngine::allowTyreBlankets: read by Tyre::stepThermalModel
    // (0x140284ca0). The session's assists (assists.ini TYRE_BLANKETS) set
    // it — who copies it in is not read; the caller sets it (off by default).
    bool allowTyreBlankets = false;
    // Wind::vector (PhysicsEngine::wind +0x158): (0,0,0) from the ctor;
    // written only by setWind (0x1402645a0, prints "Setting wind") and
    // stepWind (from 0.01 km/h up). The measured sessions print no
    // "Setting wind", so it stays zero; setWind/stepWind are not ported.
    core::vec3f windVector{};

    double physicsTime() const { return physicsTime_; }
    double gameTime() const { return gameTime_; }
    std::uint32_t stepCounter() const { return stepCounter_; }

private:
    PhysicsCore& core_;
    std::vector<ICarStep*> cars_;
    double physicsTime_ = 0.0;
    double gameTime_ = 0.0;
    std::uint32_t stepCounter_ = 0;
};

} // namespace oac::physics
