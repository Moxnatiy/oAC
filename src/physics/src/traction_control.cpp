#include "physics/traction_control.h"

#include "physics/abs.h" // cycleAssistMode

#include <cmath>
#include <cstdio>

namespace oac::physics {

void TractionControl::init(const config::Ini* ini, const CurveReader& curves) {
    // TractionControl::init (0x14028fa40): the defaults above; then, when
    // electronics.ini is there, [TRACTION_CONTROL] SLIP_RATIO_LIMIT,
    // MIN_SPEED_KMH (Speed::fromKMH: · 0.2777778, 0x3e8e38e4), CURVE (when
    // not empty: loaded from the car's data, and currentMode = the last point
    // index whose value equals SLIP_RATIO_LIMIT), PRESENT, ACTIVE, RATE_HZ
    // (frequency = 1 / RATE_HZ when not 0).
    timeAccumulator = 0.0f;
    currentMode = 0;
    slipRatioLimit = 0.2f;
    isPresent = true;
    isActive = true;
    isInAction = false;
    frequency = 0.05f;
    if (!ini) return;
    const char* s = "TRACTION_CONTROL";
    slipRatioLimit = ini->getFloat(s, "SLIP_RATIO_LIMIT").value_or(0.0f);
    minSpeedMS = ini->getFloat(s, "MIN_SPEED_KMH").value_or(0.0f) * 0.2777778f;
    const std::string curve = ini->getString(s, "CURVE");
    if (!curve.empty()) {
        if (auto c = curves(curve)) valueCurve = *c;
        else std::printf("WARNING: traction control curve %s not found\n", curve.c_str());
        for (int i = 0; i < valueCurve.getCount(); ++i) {
            if (valueCurve.getValue(static_cast<float>(i)) == slipRatioLimit) currentMode = static_cast<unsigned>(i);
        }
    }
    isPresent = ini->getInt(s, "PRESENT").value_or(0) != 0;
    isActive = ini->getInt(s, "ACTIVE").value_or(0) != 0;
    const float hz = ini->getFloat(s, "RATE_HZ").value_or(0.0f);
    if (hz != 0.0f) frequency = 1.0f / hz;
}

void TractionControl::cycleMode(int dir) { cycleAssistMode(isPresent, isActive, currentMode, slipRatioLimit, valueCurve, dir); }

void TractionControl::step(float dt, const TractionControlInputs& in, float& electronicOverride) {
    // TractionControl::step (0x140290200), from the disassembly.
    if (!isPresent) {
        isInAction = false;
        isActive = false;
        return;
    }
    const core::vec3f& v = in.velocity;
    const float sq = v.x * v.x + v.y * v.y + v.z * v.z;
    const float speed = sq == 0.0f ? 0.0f : std::sqrt(sq);
    if (!(speed >= minSpeedMS)) {
        isInAction = false;
        timeAccumulator = 0.0f;
        return;
    }
    timeAccumulator = dt + timeAccumulator;
    if (timeAccumulator < frequency) {
        // Between checks: keep cutting while in action.
        if (isInAction) electronicOverride = 0.0f;
        return;
    }
    timeAccumulator = 0.0f;
    // A check: active and Car::getSpeed above 1.0f (0x1414196f0).
    if (isActive && 1.0f < in.speed) {
        float maxSlip = 0.0f;
        for (int i = 0; i < 4; ++i) {
            if (in.driven[i] && in.slipRatio[i] > maxSlip) maxSlip = in.slipRatio[i];
        }
        if (maxSlip > slipRatioLimit) electronicOverride = 0.0f;
    }
    isInAction = electronicOverride != 1.0f;
}

} // namespace oac::physics
