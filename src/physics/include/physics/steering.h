#pragma once

// SteeringSystem (ksPhysicsAC, acs.exe 1.16.4; docs/functions/ksPhysicsAC.md,
// "SteeringSystem"): every step it moves the front steer links by the steer
// signal — and so re-anchors them at the car's current pose, even with the
// wheel centred (see step()).
//
// Not ported yet: the four-wheel steering controller (ctrl_4ws.ini, has4ws).

#include "physics/suspension.h"

namespace oac::physics {

// SteeringSystem (acs.pdb, 0x40): linearRatio 0x0, car 0x8, has4ws 0x10,
// ctrl4ws 0x18.
class SteeringSystem {
public:
    // SteeringSystem::step (0x1402b81b0): both front suspensions get
    // setSteerLengthOffset(−(finalSteerAngleSignal · linearRatio)) — every
    // step. setSteerLengthOffset reseats the steer link's joint
    // (reseatDistanceJointLocal: car-local → world at the current pose →
    // each body's frame), which rounds differently at every pose: skipping
    // it at rest changes the joints' inputs by ulps (docs/research/
    // 03-car-at-rest.md, twelfth pass).
    void step(float finalSteerAngleSignal, Suspension& frontLeft, Suspension& frontRight) const;

    // SteeringSystem::init (0x1402b80d0): 0.003f (immediate 0x3b449ba6 at
    // 0x1402b80ff); Car::Car then overwrites it with Car::steerLinearRatio
    // (car.ini [CONTROLS] LINEAR_STEER_ROD_RATIO, 0 → 0.003f) — car.cpp.
    float linearRatio = 0.003f;
};

} // namespace oac::physics
