#include "kscommon/pid_controller.h"

#include <cmath>

namespace oac::ks {

namespace {
// MSVCR120's _fdtest(float*) as eval uses it: > 0 for an infinity or a NaN
// (FP_INFINITE 1, FP_NAN 2), ≤ 0 otherwise (normal −1, subnormal −2,
// zero 0) — TEST AX,AX / JG at 0x14044e781.
bool fdtestPositive(float v) { return !std::isfinite(v); }
} // namespace

float PIDController::eval(float target, float current, float dt) {
    // PIDController::eval (0x14044e720), in the instructions' order:
    // error = target − current (SUBSS); the derivative's numerator error −
    // currentError, then ÷ dt (DIVSS); integral' = error · dt + integral;
    // the fields written; out = (integral' · I + error · P) +
    // (error − old) / dt · D.
    const float error = target - current;
    float derivative = error - currentError;
    const float newIntegral = error * dt + integral;
    currentError = error;
    const float pTerm = error * P;
    derivative = derivative / dt;
    integral = newIntegral;
    const float iTerm = newIntegral * I;
    derivative = derivative * D;
    const float out = derivative + (iTerm + pTerm);
    // _fdtest on the error, the output, then the stored integral: any of
    // them infinite or NaN → both state fields 0 (one 8-byte store at
    // +0xc), 0 returned.
    if (fdtestPositive(error) || fdtestPositive(out) || fdtestPositive(integral)) {
        currentError = 0.0f;
        integral = 0.0f;
        return 0.0f;
    }
    return out;
}

} // namespace oac::ks
