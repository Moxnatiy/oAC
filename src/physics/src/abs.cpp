#include "physics/abs.h"

#include <cstdio>

namespace oac::physics {

void ABS::init(const config::Ini* ini, const CurveReader& curves) {
    // ABS::init (0x14028ec50): currentMode 0, slipRatioLimit 0.2 (0x3e4ccccd),
    // present, active, timeAccumulator 0, frequency 0.05 (0x3d4ccccd).
    currentMode = 0;
    slipRatioLimit = 0.2f;
    isPresent = true;
    isActive = true;
    timeAccumulator = 0.0f;
    frequency = 0.05f;
    if (!ini) return;
    // [ABS_V2] when it exists (version 2), else [ABS] (version 1).
    const bool v2 = ini->hasSection("ABS_V2");
    const char* s = v2 ? "ABS_V2" : "ABS";
    slipRatioLimit = ini->getFloat(s, "SLIP_RATIO_LIMIT").value_or(0.0f);
    isPresent = ini->getInt(s, "PRESENT").value_or(0) != 0;
    isActive = ini->getInt(s, "ACTIVE").value_or(0) != 0;
    // CURVE: tested in the chosen section, but the file name is read from
    // [ABS] CURVE in both versions (the code's own quirk). currentMode = the
    // first point index whose value equals SLIP_RATIO_LIMIT.
    if (!ini->getString(s, "CURVE").empty()) {
        const std::string name = ini->getString("ABS", "CURVE");
        if (auto c = curves(name)) valueCurve = *c;
        else std::printf("WARNING: ABS curve %s not found\n", name.c_str());
        for (int i = 0; i < valueCurve.getCount(); ++i) {
            if (valueCurve.getValue(static_cast<float>(i)) == slipRatioLimit) {
                currentMode = static_cast<unsigned>(i);
                break;
            }
        }
    }
    const float hz = ini->getFloat(s, "RATE_HZ").value_or(0.0f);
    if (hz != 0.0f) frequency = 1.0f / hz; // 1.0f (0x3f800000) / RATE_HZ
    if (v2) {
        channels = ini->getInt(s, "CHANNELS").value_or(0);
        if (channels < 1 || channels > 4 || channels == 3) {
            std::printf("Kunos Simulazioni: CRITICAL ERROR\nERROR: [ABS_V2] CHANNELS value %d is not valid, only 1, 2 "
                        "and 4 supported\n",
                        channels);
        }
    }
}

void cycleAssistMode(bool isPresent, bool& isActive, unsigned& currentMode, float& slipRatioLimit, const config::Curve& curve,
                     int dir) {
    if (!isPresent) return;
    if (curve.getCount() == 0) {
        isActive = !isActive;
        return;
    }
    if (!isActive) {
        isActive = true;
        currentMode = dir < 1 ? static_cast<unsigned>(curve.getCount() - 1) : 0u;
    } else if (0 < dir) {
        currentMode = (currentMode + 1) % static_cast<unsigned>(curve.getCount());
        if (currentMode == 0) {
            isActive = false;
            return;
        }
    } else {
        if (currentMode == 0) {
            isActive = false;
            return;
        }
        currentMode = currentMode - 1;
    }
    slipRatioLimit = curve.getValue(static_cast<float>(currentMode));
}

void ABS::cycleMode(int dir) { cycleAssistMode(isPresent, isActive, currentMode, slipRatioLimit, valueCurve, dir); }

bool ABS::isInAction(const float o[4]) { return !(1.0f == o[0] && 1.0f == o[1] && 1.0f == o[2] && 1.0f == o[3]); }

void ABS::step(float dt, float speed, const float sr[4], float o[4]) {
    // ABS::step (0x14028f610).
    timeAccumulator = dt + timeAccumulator;
    if (timeAccumulator < frequency) return;
    timeAccumulator = 0.0f;
    isActive = isActive && isPresent;
    // Above 20 km/h (0x41a00000): getSpeed · 3.6f (0x40666666).
    if (!(isActive && 20.0f < speed * 3.6f)) {
        o[0] = o[1] = o[2] = o[3] = 1.0f;
        currentValue = 1.0f;
        return;
    }
    const float limit = -slipRatioLimit;
    // A tyre "locks" when slipRatio < −limit (strictly).
    auto locks = [limit](float x) { return x <= limit && limit != x; };
    if (channels == 1) {
        // One channel: all four 0 when any tyre locks.
        const float front = (locks(sr[0]) || locks(sr[1])) ? 0.0f : 1.0f;
        const float rear = (locks(sr[2]) || locks(sr[3])) ? 0.0f : 1.0f;
        const float v = rear <= front ? rear : front;
        o[0] = o[1] = o[2] = o[3] = v;
    } else if (channels == 2) {
        // Two channels: per axle.
        const float front = (locks(sr[0]) || locks(sr[1])) ? 0.0f : 1.0f;
        const float rear = (locks(sr[2]) || locks(sr[3])) ? 0.0f : 1.0f;
        o[0] = o[1] = front;
        o[2] = o[3] = rear;
    } else if (channels == 4) {
        // Four channels: per wheel.
        for (int i = 0; i < 4; ++i) o[i] = locks(sr[i]) ? 0.0f : 1.0f;
    }
}

} // namespace oac::physics
