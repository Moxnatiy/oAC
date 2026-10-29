#pragma once

// StabilityControl (ksPhysicsAC, acs.exe 1.16.4; docs/functions/ksPhysicsAC.md,
// "StabilityControl"): a yaw torque on the body against the rear axle sliding
// more than the front (the player, assists.ini STABILITY_CONTROL), or against
// the body's slip angle (the AI, useBeta).

#include "core/math.h"

#include <optional>

namespace oac::physics {

// What step reads from the car: body->getMass (vtable +0x28),
// body->getLocalVelocity (+0xb8), Car::getSpeed, tyres[i].status.slipAngleRAD.
struct StabilityControlInputs {
    float mass = 0.0f;
    core::vec3f localVelocity;
    float speed = 0.0f;
    float slipAngleRAD[4] = {};
};

// StabilityControl (acs.pdb, 0x18).
class StabilityControl {
public:
    // init (0x1402bfa30): maxGain 30, gain 0, useBeta false (the car pointer
    // at +0x8 is the caller's).
    void init();
    // step (0x1402bfa50): the local torque Car's body gets through
    // addLocalTorque (vtable +0xe0), or nothing when the original makes no
    // call. `dt` is unused.
    std::optional<core::vec3f> step(float dt, const StabilityControlInputs& in) const;

    float gain = 0.0f;     // +0x0: CarAvatar::setStabilityControl, max(0, value); AIDriver 2 or 0
    bool useBeta = false;  // +0x4: AIDriver::acquireControls sets it
    float maxGain = 30.0f; // +0x10: init, 30 (0x41f00000)
};

} // namespace oac::physics
