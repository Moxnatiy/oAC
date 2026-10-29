#include "physics/autoclutch.h"

#include <cmath>
#include <string>

namespace oac::physics {

namespace {

// A profile: (0, 1), (POINT_0 · 0.001f, 0), (POINT_1 · 0.001f, 0), (POINT_2 ·
// 0.001f, 1) — milliseconds to seconds (0x3a83126f) — from the section the
// profile's name gives; "NONE" or empty: no profile.
config::Curve readProfile(const config::Ini& ini, const std::string& name) {
    config::Curve c;
    if (name.empty() || name == "NONE") return c;
    c.addValue(0.0f, 1.0f);
    c.addValue(ini.getFloat(name, "POINT_0").value_or(0.0f) * 0.001f, 0.0f);
    c.addValue(ini.getFloat(name, "POINT_1").value_or(0.0f) * 0.001f, 0.0f);
    c.addValue(ini.getFloat(name, "POINT_2").value_or(0.0f) * 0.001f, 1.0f);
    return c;
}

} // namespace

void Autoclutch::init(const config::Ini* ini) {
    clutchSpeed = 1.0f;
    rpmMin = 1500.0f;
    rpmMax = 2500.0f;
    clutchValueSignal = 0.0f;
    useAutoOnStart = true;
    useAutoOnChange = true;
    if (!ini) return;
    // loadINI (0x1402b8890): [HEADER] VERSION > 2 → [AUTOCLUTCH] FORCED_ON.
    if (ini->hasSection("HEADER") && ini->getInt("HEADER", "VERSION").value_or(0) > 2)
        isForced = ini->getInt("AUTOCLUTCH", "FORCED_ON").value_or(0) != 0;
    const std::string up = ini->getString("AUTOCLUTCH", "UPSHIFT_PROFILE");
    const std::string down = ini->getString("AUTOCLUTCH", "DOWNSHIFT_PROFILE");
    useAutoOnChange = ini->getInt("AUTOCLUTCH", "USE_ON_CHANGES").value_or(0) != 0;
    upshiftProfile = readProfile(*ini, up);
    downshiftProfile = readProfile(*ini, down);
    rpmMin = static_cast<float>(ini->getInt("AUTOCLUTCH", "MIN_RPM").value_or(0));
    rpmMax = static_cast<float>(ini->getInt("AUTOCLUTCH", "MAX_RPM").value_or(0));
    if (rpmMin == 0.0f || rpmMax == 0.0f) {
        rpmMin = 1500.0f;
        rpmMax = 2500.0f;
    }
}

void Autoclutch::onGearRequest(bool up) {
    if (!useAutoOnChange) return;
    if (!(0.01 < static_cast<double>(clutchValueSignal))) return;
    const config::Curve& p = up ? upshiftProfile : downshiftProfile;
    if (p.getCount() != 4) return;
    // ClutchSequence::ClutchSequence (0x1402b8320): the curve, time 0, not done.
    clutchSequence.clutchCurve = p;
    clutchSequence.currentTime = 0.0f;
    clutchSequence.isDone = false;
}

void Autoclutch::stepSequence(float dt, float& clutch) {
    const float v = clutchSequence.clutchCurve.getValue(clutchSequence.currentTime);
    clutchSequence.currentTime = dt + clutchSequence.currentTime;
    clutchValueSignal = v;
    if (clutchSequence.clutchCurve.getMaxReference() < clutchSequence.currentTime) clutchSequence.isDone = true;
    clutch = clutchValueSignal <= 1.0f ? (0.0f <= clutchValueSignal ? clutchValueSignal : 0.0f) : 1.0f;
}

void Autoclutch::step(float dt, const AutoclutchInputs& in, float& clutch) {
    // A running sequence above 5 km/h (0x40a00000) drives the clutch; at or
    // below it the sequence ends.
    if (!clutchSequence.isDone) {
        if (5.0f < in.speedKMH) {
            stepSequence(dt, clutch);
            return;
        }
        clutchSequence.isDone = true;
    }
    if (!useAutoOnStart && !isForced) return;
    // rpm = (float)(engine.velocity · 0.15915507152579872 · 60) (0x1402b9646..0x1402b964e:
    // the doubles at 0x1404f67e8, bits 0x3fc45f318199117e — not 1/2π — and 0x1404abb30).
    const float rpm = static_cast<float>(in.engineVelocity * 0.15915507152579872 * 60.0);
    float target = 1.0f;
    const int g = in.currentGear;
    bool belowMin = false;
    if (g == 0 || g == 2) {
        // Reverse and 1st: the clutch follows the rpm between MIN_RPM and MAX_RPM.
        if (rpmMin <= rpm && rpm <= rpmMax) {
            target = (rpm - rpmMin) / (rpmMax - rpmMin);
            clutchValueSignal = target;
        }
        if (rpmMax <= rpm && rpm != rpmMax) target = 1.0f;
        belowMin = !(rpmMin <= rpm);
    } else if (g == 1) {
        // Neutral: engaged at 5 km/h and up, or with gas above 0.2f (0x3e4ccccd).
        if (!(5.0f <= in.speedKMH)) {
            if (0.2f < in.gas) clutchValueSignal = 1.0f;
            else belowMin = true;
        }
    } else {
        belowMin = !(rpmMin <= rpm);
    }
    if (belowMin) {
        target = 0.0f;
        clutchValueSignal = 0.0f;
    }
    // Towards the target by dt · clutchSpeed, or onto it when closer.
    const float s = clutchValueSignal;
    const float d = dt * clutchSpeed;
    if (d <= std::fabs(target - s)) clutchValueSignal = target <= s ? s - d : d + s;
    else clutchValueSignal = target;
    const float v = clutchValueSignal;
    clutch = v <= 1.0f ? (v < 0.0f ? 0.0f : v) : 1.0f;
}

} // namespace oac::physics
