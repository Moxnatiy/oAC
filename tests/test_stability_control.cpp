// StabilityControl (init 0x1402bfa30, step 0x1402bfa50): no torque at gain 0
// or below 5 km/h, the player's yaw torque against the rear sliding more than
// the front, the AI's beta torque clamped to ±0.52358997 rad.

#include "check.h"
#include "core/crt.h"
#include "physics/stability_control.h"

#include <cmath>

using namespace oac;
using namespace oac::physics;

int main() {
    StabilityControl s;
    s.init();
    CHECK(s.maxGain == 30.0f && s.gain == 0.0f && !s.useBeta);
    StabilityControlInputs in;
    in.mass = 1000.0f;
    in.speed = 20.0f;
    in.slipAngleRAD[0] = 0.01f;
    in.slipAngleRAD[1] = 0.01f;
    in.slipAngleRAD[2] = 0.05f;
    in.slipAngleRAD[3] = 0.05f;
    // gain 0: no call.
    CHECK(!s.step(0.003f, in));
    s.gain = 1.0f;
    // d = (|0.1| − |0.02|) · 0.5; sign of tyre 2 positive: −(((m · d) · 1) · 30) · 1.
    {
        const auto t = s.step(0.003f, in);
        CHECK(t && t->x == 0.0f && t->z == 0.0f);
        const float d = (std::fabs(0.05f + 0.05f) - std::fabs(0.01f + 0.01f)) * 0.5f;
        CHECK(t->y == -((((1000.0f * d) * 1.0f) * 30.0f) * 1.0f));
    }
    // Below 5 km/h: no call.
    in.speed = 1.0f;
    CHECK(!s.step(0.003f, in));
    // The front sliding more: no call.
    in.speed = 20.0f;
    in.slipAngleRAD[0] = in.slipAngleRAD[1] = 0.2f;
    CHECK(!s.step(0.003f, in));
    // The AI: atanf(x / z), clamped; z <= 5 → no call.
    s.useBeta = true;
    s.gain = 2.0f;
    in.localVelocity = {1.0f, 0.0f, 20.0f};
    {
        const auto t = s.step(0.003f, in);
        const float b = crt::atanf(1.0f / 20.0f);
        CHECK(t && t->y == 1000.0f * ((b * 2.0f) * 10.0f));
    }
    in.localVelocity = {100.0f, 0.0f, 10.0f};
    CHECK(s.step(0.003f, in)->y == 1000.0f * ((0.52358997f * 2.0f) * 10.0f));
    in.localVelocity = {-100.0f, 0.0f, 10.0f};
    CHECK(s.step(0.003f, in)->y == 1000.0f * ((-0.52358997f * 2.0f) * 10.0f));
    in.localVelocity = {1.0f, 0.0f, 5.0f};
    CHECK(!s.step(0.003f, in));
    return CHECK_RESULT();
}
