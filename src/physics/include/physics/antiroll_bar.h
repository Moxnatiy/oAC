#pragma once

// AntirollBar (ksPhysicsAC, acs.exe 1.16.4; docs/functions/ksPhysicsAC.md,
// "AntirollBar"): a spring between the two hubs of an axle on the difference
// of their heights in the body's frame, with the reaction on the body.
//
// Not ported yet: the DynamicController (ctrl_arb_front.ini /
// ctrl_arb_rear.ini, which replaces k every step when present) and the
// ARB_FRONT / ARB_REAR setup items.

#include "physics/rigid_body.h"
#include "physics/suspension.h"

#include <cstring>
#include <vector>

namespace oac::physics {

// AntirollBar (acs.pdb, 0x48): carBody 0x0, hubs 0x8, ctrl 0x18, k 0x40.
class AntirollBar {
public:
    // AntirollBar::init (0x1402bb610): the body and the axle's two hubs; k = 0.
    void init(RigidBody& carBody, Suspension& left, Suspension& right);
    void step(float dt); // 0x1402bb640

    float k = 0.0f; // N/m; Car::buildARBS sets it from suspensions.ini [ARB]

    // As acs.exe lays it out (acs.pdb `AntirollBar`, 0x48): carBody 0x0 and
    // hubs 0x8 (pointers: left 0), ctrl 0x18 (zero: ready false — the
    // controller is not ported), k 0x40. For tools/ode_oracle.
    static constexpr std::size_t kAcsSize = 0x48;
    std::vector<std::uint8_t> acsImage() const {
        std::vector<std::uint8_t> img(kAcsSize, 0);
        std::memcpy(img.data() + 0x40, &k, 4);
        return img;
    }

private:
    RigidBody* carBody_ = nullptr;
    Suspension* hubs_[2] = {nullptr, nullptr};
};

} // namespace oac::physics
