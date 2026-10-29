#include "physics/autoshifter.h"

#include <cstdio>

namespace oac::physics {

void AutoShifter::init(const config::Ini* drivetrain, const config::Ini* ai) {
    changeDnRpm = 4000;
    slipThreshold = 0.8f;
    gasCutoffTime = 0.5f;
    changeUpRpm = 0;
    isActive = false;
    gasCutoff = 0.0f;
    const config::Ini* ini = nullptr;
    const char* s = nullptr;
    if (drivetrain && drivetrain->hasSection("AUTO_SHIFTER")) {
        ini = drivetrain;
        s = "AUTO_SHIFTER";
    } else if (ai) {
        ini = ai;
        s = "GEARS";
    }
    if (!ini) return;
    changeUpRpm = ini->getInt(s, "UP").value_or(0);
    changeDnRpm = ini->getInt(s, "DOWN").value_or(0);
    slipThreshold = ini->getFloat(s, "SLIP_THRESHOLD").value_or(0.0f);
    gasCutoffTime = ini->getFloat(s, "GAS_CUTOFF_TIME").value_or(0.0f);
}

void AutoShifter::step(float dt, const AutoShifterInputs& in, AutoShifterControls c) {
    if (!in.sessionStarted || !isActive || in.currentGear == 0) return;
    if (changeUpRpm == 0) {
        // The limiter, or the max-power rpm when that is lower, · 0.98f
        // (0x3f7ae148); the max-torque rpm · 1.1f (0x3f8ccccd).
        const int top = in.limiterRPM < static_cast<int>(in.maxPowerRPM) ? in.limiterRPM : static_cast<int>(in.maxPowerRPM);
        changeUpRpm = static_cast<int>(static_cast<float>(top) * 0.98f);
        changeDnRpm = static_cast<int>(in.maxTorqueRPM * 1.1f);
        std::printf("CHANGE UP: %d  CHANGE DN: %d\n", changeUpRpm, changeDnRpm);
    }
    if (c.gearUp || c.gearDn) return;
    c.gearDn = false;
    c.gearUp = false;
    // Slipping: the driven tyres' ndSlip above the threshold and faster than
    // 5 m/s (0x40a00000, Car::getSpeed unscaled).
    const bool slipping = slipThreshold < in.drivingTyresSlip && 5.0f < in.speed;
    if (!in.isChangingGear && (0.99f < c.clutch || in.currentGear == 1) && !slipping) {
        const float rpm = in.engineRPM;
        // Up: above changeUpRpm, below the top gear, gas above 0.2f, no cutoff running.
        if (static_cast<float>(changeUpRpm) < rpm && in.currentGear < in.gearCount - 1 && 0.2f < c.gas && gasCutoff <= 0.0f) {
            c.gearUp = true;
            gasCutoff = gasCutoffTime;
        }
        // Down: below changeDnRpm (in 2nd · 0.65f, 0x3f266666), from 2nd up,
        // clutch above 0.85f (0x3f59999a), no cutoff running.
        const int dn = in.currentGear == 3 ? static_cast<int>(static_cast<float>(changeDnRpm) * 0.65f) : changeDnRpm;
        if (rpm < static_cast<float>(dn) && 2 < in.currentGear && 0.85f < c.clutch && gasCutoff <= 0.0f) c.gearDn = true;
    }
    // Rolling slower than 2 m/s (0x40000000) with gas below 0.1f, no change
    // pending and no cutoff: down.
    if (in.speed < 2.0f && !in.isChangingGear && c.gas < 0.1f && gasCutoff <= 0.0f && 2 < in.currentGear) c.gearDn = true;
    if (0.0f < gasCutoff) {
        gasCutoff = gasCutoff - dt;
        c.gas = 0.0f;
    }
}

} // namespace oac::physics
