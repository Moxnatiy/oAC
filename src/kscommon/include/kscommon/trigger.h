#pragma once

// Trigger (ksCommon, Trigger.obj; acs.pdb 0xc): a key's edge and a repeat
// timer (docs/functions/ksCommon.md "Trigger"). Trigger() (0x14023b390):
// accumulator, accumulatorLimit 0, state, lastState false.

namespace oac::ks {

struct Trigger {
    bool state = false;           // 0x0
    bool lastState = false;       // 0x1
    float accumulator = 0.0f;     // 0x4
    float accumulatorLimit = 0.0f; // 0x8: the ctor's 0; who sets it is not read

    // ignoreSubsequentTrue(v) (0x14023b3a0): v with lastState false → state
    // true and lastState = v; otherwise state false; a false v also clears
    // lastState. Returns state — true on the press only.
    bool ignoreSubsequentTrue(bool v) {
        if (v && !lastState) {
            state = true;
            lastState = v;
        } else {
            state = false;
        }
        if (!v) lastState = v;
        return state;
    }
    // keepSteady(dt, v) (0x14023b3c0): with v and the accumulator at 0, the
    // accumulator = dt, true; else with the accumulator ≠ 0: accumulator +=
    // dt, back to 0 when it is not below accumulatorLimit (COMISS / JC),
    // true; else false.
    bool keepSteady(float dt, bool v) {
        if (v && 0.0f == accumulator) {
            accumulator = dt;
            return true;
        }
        if (accumulator == 0.0f) return false;
        accumulator = accumulator + dt;
        if (!(accumulator < accumulatorLimit)) accumulator = 0.0f;
        return true;
    }
};

} // namespace oac::ks
