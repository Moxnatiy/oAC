#include "physics/stability_control.h"

#include "core/crt.h"

#include <cmath>

namespace oac::physics {

void StabilityControl::init() {
    // 0x1402bfa34: maxGain = 30 (0x41f00000), gain = 0, useBeta = false.
    maxGain = 30.0f;
    gain = 0.0f;
    useBeta = false;
}

std::optional<core::vec3f> StabilityControl::step(float, const StabilityControlInputs& in) const {
    // 0x1402bfa6b: COMISS gain, 0; JBE — nothing at gain <= 0 (or NaN).
    if (!(gain > 0.0f)) return std::nullopt;
    if (useBeta) {
        // 0x1402bfa9c: local velocity z against 5.0f (0x141419708); JBE.
        if (!(in.localVelocity.z > 5.0f)) return std::nullopt;
        // atanf (MSVCR120) of x / z, clamped to ±0.52358997f (0x1404ff62c,
        // 0x1404ff630): above +c → +c; below −c, or NaN (JC) → −c.
        const float beta = crt::atanf(in.localVelocity.x / in.localVelocity.z);
        float b = 0.52358997f;
        if (!(beta > 0.52358997f)) {
            b = -0.52358997f;
            if (!(beta < -0.52358997f) && beta == beta) b = beta;
        }
        // 0x1402bfaea..0x1402bfb0b: mass · ((b · gain) · 10.0f (0x14141970c)).
        return core::vec3f{0.0f, in.mass * ((b * gain) * 10.0f), 0.0f};
    }
    // 0x1402bfb30..0x1402bfb6c: (|t3 + t2| − |t1 + t0|) · 0.5f (0x1414196ec),
    // the tyres' status.slipAngleRAD (Car +0xe1c + i · 0x858).
    const float front = std::fabs(in.slipAngleRAD[1] + in.slipAngleRAD[0]);
    const float rear = std::fabs(in.slipAngleRAD[3] + in.slipAngleRAD[2]);
    const float d = (rear - front) * 0.5f;
    // d > 0, gain > 0, Car::getSpeed · 3.6f (0x1404acd78) > 5.0f.
    if (!(d > 0.0f) || !(in.speed * 3.6f > 5.0f)) return std::nullopt;
    // 0x1402bfbca: the sign of tyre 2's slip angle: > 0 → 1, == 0 → 0,
    // < 0 or NaN → −1 (0x1404abb9c).
    const float s2 = in.slipAngleRAD[2];
    float sign = 0.0f;
    if (s2 > 0.0f) sign = 1.0f;
    else if (!(s2 == 0.0f)) sign = -1.0f;
    // 0x1402bfc04..0x1402bfc22: −((((mass · d) · gain) · maxGain) · sign).
    return core::vec3f{0.0f, -((((in.mass * d) * gain) * maxGain) * sign), 0.0f};
}

} // namespace oac::physics
