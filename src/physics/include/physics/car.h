#pragma once

// The car as far as it is reversed (Car, ksPhysicsAC, acs.exe 1.16.4;
// docs/functions/ksPhysicsAC.md): the body and its mass, the fuel tank on a
// fixed joint, four DWB suspensions, four V10 tyres, the brakes, the setup,
// and Car::step's speed-dependent joint stiffness, updateBodyMass, and the
// brake, suspension, tyre and setup steps of stepComponents in their order.
//
// The drivetrain and the engine: 2WD (physics/drivetrain.h).
//
// Not reversed yet, so absent: AWD, gear changes, anti-roll bars, heave
// springs, aero, steering, the controls
// provider (CarControls is set by the caller), electronics, the thermal
// model, Car::forcePosition (placing the car: done here by moving every body
// rigidly), the fuel consumption.

#include "config/ini.h"
#include "physics/brakes.h"
#include "physics/car_body.h"
#include "physics/drivetrain.h"
#include "physics/engine.h"
#include "physics/setup.h"
#include "physics/setup_screen.h"
#include "physics/suspension.h"
#include "physics/tyre.h"

#include <memory>

namespace oac::physics {

struct CarFiles {
    const config::Ini* car;          // car.ini
    const config::Ini* suspensions;  // suspensions.ini
    const config::Ini* tyres;        // tyres.ini
    const config::Ini* drivetrain;   // drivetrain.ini
    const config::Ini* brakes;       // brakes.ini
    const config::Ini* setup;        // setup.ini, or null when the car has none
    const config::Ini* engine;       // engine.ini
    CurveReader curves;              // the car's .lut files (data.acd or data/)
};

// The driver's inputs the ported components read (Car::controls; acs.pdb
// names). Who fills them is the controls provider — not ported: the caller
// sets them.
struct CarControls {
    float gas = 0, brake = 0, clutch = 0, steer = 0, handBrake = 0;
};

class Car : public ICarStep {
public:
    Car(PhysicsCore& core, PhysicsEngine& engine, const TrackSurfaces& track, const CarFiles& files);
    ~Car() override;

    // Moves every body of the car rigidly so the body's world matrix becomes
    // `pose` (a stand-in for Car::forcePosition, which is not reversed).
    void place(const core::mat44f& pose);

    void stepPreCacheValues(float dt) override;
    void step(float dt) override;

    // What the setup screen does to the player's car when the session loads
    // (physics/setup_screen.h): the default compound and every setup.ini item
    // through its spinner. Applied by the next step's SetupManager::step.
    void applySetupScreen(const config::Ini& setupIni, const config::Ini& tyresIni);
    SetupManager& setupManager() { return *setupManager_; }
    BrakeSystem& brakeSystem() { return *brakeSystem_; }
    Drivetrain& drivetrain() { return *drivetrain_; }
    CarControls controls;
    // Car::getSpeed (0x140272160): valueCache.speed, set by stepPreCacheValues.
    float getSpeed() const { return speed_; }

    RigidBody& body() { return *body_; }
    Suspension& suspension(int i) { return *suspensions_[i]; }
    Tyre& tyre(int i) { return *tyres_[i]; }
    double fuel() const { return fuel_; }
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
    std::unique_ptr<Suspension> suspensions_[4];
    std::unique_ptr<Tyre> tyres_[4];
    std::unique_ptr<SetupManager> setupManager_;
    std::unique_ptr<BrakeSystem> brakeSystem_;
    std::unique_ptr<Drivetrain> drivetrain_;
    float speed_ = 0.0f;
    int framesToSleep_ = 50; // 0x32 (Car::Car, Car::forcePosition)
    int sleepingFrames_ = 0;
};

} // namespace oac::physics
