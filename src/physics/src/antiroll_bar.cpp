#include "physics/antiroll_bar.h"

#include <cmath>

namespace oac::physics {

void AntirollBar::init(RigidBody& carBody, Suspension& left, Suspension& right) {
    carBody_ = &carBody;
    hubs_[0] = &left;
    hubs_[1] = &right;
    k = 0.0f;
}

void AntirollBar::step(float) {
    // AntirollBar::step (0x1402bb640), from the disassembly. The controller
    // (ctrl.ready → k = DynamicController::eval) is not ported.
    if (!(0.0f < k)) return;
    // Each hub's position: getHubWorldMatrix's translation (ISuspension +0x8).
    const core::mat44f m0 = hubs_[0]->getHubWorldMatrix();
    const core::mat44f m1 = hubs_[1]->getHubWorldMatrix();
    const core::vec3f p0{m0.M41, m0.M42, m0.M43};
    const core::vec3f p1{m1.M41, m1.M42, m1.M43};
    // Both in the body's frame (IRigidBody +0x58); the bar sees only y.
    const core::vec3f l0 = carBody_->worldToLocal(p0);
    const core::vec3f l1 = carBody_->worldToLocal(p1);
    const float d = l1.y - l0.y;
    // The body's up: getWorldMatrix (+0x48) row 2, normalised as
    // (y·y + x·x) + z·z, the sqrt skipped when 0.
    const core::mat44f w = carBody_->getWorldMatrix();
    core::vec3f up{w.M21, w.M22, w.M23};
    const float len = std::sqrt(up.y * up.y + up.x * up.x + up.z * up.z);
    if (len != 0.0f) {
        const float inv = 1.0f / len;
        up = {up.x * inv, up.y * inv, up.z * inv};
    }
    // Hub 0 up by (up · d) · k at its position (ISuspension +0x18, both flags
    // false); the body down by d · k at hub 0's local position (+0xf0).
    hubs_[0]->addForceAtPos({up.x * d * k, up.y * d * k, up.z * d * k}, p0);
    carBody_->addLocalForceAtLocalPos({0.0f, -(d * k), 0.0f}, l0);
    // Hub 1 the other way, (up · −d) · k; the body up by d · k at hub 1.
    const float nd = -d;
    hubs_[1]->addForceAtPos({up.x * nd * k, up.y * nd * k, up.z * nd * k}, p1);
    carBody_->addLocalForceAtLocalPos({0.0f, d * k, 0.0f}, l1);
}

} // namespace oac::physics
