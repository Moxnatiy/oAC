#pragma once

// PIDController (ksCommon, PIDController.obj; acs.pdb 0x14)
// (docs/functions/ksCommon.md "PIDController"). Users: AIDriver,
// AIDriverDrag, ActiveActuator.

namespace oac::ks {

class PIDController {
public:
    // PIDController() (0x14044e710): every field 0.
    PIDController() = default;

    // eval(target, current, dt) (0x14044e720).
    float eval(float target, float current, float dt);
    // reset() (0x14044e7e0): currentError and integral 0.
    void reset() {
        currentError = 0.0f;
        integral = 0.0f;
    }
    // setPID(p, i, d) (0x14044e7f0).
    void setPID(float p, float i, float d) {
        P = p;
        I = i;
        D = d;
    }

    float P = 0.0f;            // 0x0
    float I = 0.0f;            // 0x4
    float D = 0.0f;            // 0x8
    float currentError = 0.0f; // 0xc
    float integral = 0.0f;     // 0x10
};

} // namespace oac::ks
