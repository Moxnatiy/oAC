#pragma once

// The car body's mass, as Car::initCarData sets it up (acs.exe 0x140272b30)
// and Car::updateBodyMass refreshes it (0x140276c70); calcBodyMass
// (0x14026fb70). docs/functions/ksPhysicsAC.md.

#include "kscommon/ini_reader.h"
#include "core/math.h"
#include "physics/rigid_body.h"

namespace oac::physics {

struct CarBodyMass {
    float mass = 0.0f;              // [BASIC] TOTALMASS
    core::vec3f bodyInertia;        // [BASIC] INERTIA — a box size, used with setMassBox
    core::vec3f explicitInertia;    // [EXPLICIT_INERTIA] INERTIA
    bool explicitSection = false;   // car.ini has [EXPLICIT_INERTIA]
    // Car::Car (0x14026c857): −1e8 (0xc197d78400000000), so the first
    // updateBodyMass — Car::Car's own — always runs.
    double lastBodyMassUpdateTime = -100000000.0;
};

// initCarData's mass part: reads car.ini, sets the body's mass, prints
// "LOCAL INERTIA: %f %f %f" as the original does.
CarBodyMass initBodyMass(const ks::INIReader& carIni, RigidBody& body);

// calcBodyMass: mass minus the four suspensions' masses, plus ballast.
float calcBodyMass(const CarBodyMass& m, const float suspensionMasses[4], float ballastKG);

// updateBodyMass's body part (every > 1000 ms of physics time). Returns true
// when it updated.
bool updateBodyMass(CarBodyMass& m, RigidBody& body, double physicsTime, const float suspensionMasses[4],
                    float ballastKG);

} // namespace oac::physics
