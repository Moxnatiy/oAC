#include "physics/steering.h"

namespace oac::physics {

void SteeringSystem::step(float finalSteerAngleSignal, Suspension& frontLeft, Suspension& frontRight) const {
    // 0x1402b81c9..: MULSS signal · linearRatio, XORPS with the sign mask —
    // computed once per suspension, the same value.
    const float offset = -(finalSteerAngleSignal * linearRatio);
    frontLeft.setSteerLengthOffset(offset);
    frontRight.setSteerLengthOffset(offset);
}

} // namespace oac::physics
