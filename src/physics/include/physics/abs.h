#pragma once

// ABS (ksPhysicsAC, acs.exe 1.16.4; docs/functions/ksPhysicsAC.md, "ABS"):
// electronics.ini [ABS] or [ABS_V2]; every 1/RATE_HZ s, above 20 km/h, it
// sets each tyre's absOverride to 0 while that tyre (or its pair) locks
// below −SLIP_RATIO_LIMIT, else 1 — Tyre's brake torque is multiplied by it.

#include "config/curve.h"
#include "kscommon/ini_reader.h"
#include "physics/curve_reader.h"

#include <utility>

namespace oac::physics {

// ABS (acs.pdb, 0xa8). Built inside Car::Car (0x14026c168): flags false,
// slipRatioLimit 0, frequency 0, channels 4, timeAccumulator 0, currentMode
// 0, currentValue 1.
class ABS {
public:
    // ABS::init (0x14028ec50).
    void init(const ks::INIReader* electronics, const CurveReader& curves);
    // ABS::step (0x14028f610). `speed` is Car::getSpeed (m/s), `slipRatio`
    // each tyre's status.slipRatio; writes each tyre's absOverride.
    void step(float dt, float speed, const float slipRatio[4], float absOverride[4]);
    // ABS::isInAction (0x14028f5d0): any absOverride ≠ 1.
    static bool isInAction(const float absOverride[4]);
    // ABS::cycleMode(dir) (0x14028eae0; CarAvatar::cycleAbsMode's lambda):
    // not present → nothing; an empty CURVE toggles isActive; off → on at
    // mode count − 1 (dir < 1) or 0; on → dir > 0: (mode + 1) % count, 0
    // turning it off; dir ≤ 0: mode 0 turns it off, else mode − 1; then
    // slipRatioLimit = valueCurve.getValue((float)mode).
    void cycleMode(int dir);

    bool isPresent = false;      // +0x0
    bool isActive = false;       // +0x1
    float slipRatioLimit = 0.0f; // +0x4
    float frequency = 0.0f;      // +0x8
    int channels = 4;            // +0xc: 1, 2 or 4 ([ABS_V2] CHANNELS)
    float timeAccumulator = 0.0f; // +0x18
    config::Curve valueCurve;    // +0x20: CURVE, mode → slip ratio limit (the setup's spinner)
    unsigned currentMode = 0;    // +0xa0
    float currentValue = 1.0f;   // +0xa4: purpose not established beyond "1 when idle"
};

// The body ABS::cycleMode (0x14028eae0) and TractionControl::cycleMode
// (0x14028f8e0) share instruction for instruction, on each one's fields.
void cycleAssistMode(bool isPresent, bool& isActive, unsigned& currentMode, float& slipRatioLimit, const config::Curve& curve,
                     int dir);
// ABS::getCurrentMode (0x14028ebc0), TractionControl::getCurrentMode
// (0x14028f9b0), the same code: inactive → {0, 0}; a CURVE → {mode + 1,
// count}; none → {1, 1}.
inline std::pair<unsigned, unsigned> assistCurrentMode(bool isActive, unsigned currentMode, const config::Curve& curve) {
    if (!isActive) return {0u, 0u};
    if (curve.getCount() != 0) return {currentMode + 1, static_cast<unsigned>(curve.getCount())};
    return {1u, 1u};
}

} // namespace oac::physics
