#include "physics/autoblip.h"

namespace oac::physics {

void AutoBlip::init(const config::Ini* ini) {
    blipStartTime = 0.0;
    isActive = true;
    if (!ini) return;
    const float level = ini->getFloat("AUTOBLIP", "LEVEL").value_or(0.0f);
    blipProfile = config::Curve{};
    blipProfile.addValue(0.0f, 0.0f);
    blipProfile.addValue(ini->getFloat("AUTOBLIP", "POINT_0").value_or(0.0f), level);
    blipProfile.addValue(ini->getFloat("AUTOBLIP", "POINT_1").value_or(0.0f), level);
    blipProfile.addValue(ini->getFloat("AUTOBLIP", "POINT_2").value_or(0.0f), 0.0f);
    blipPerformTime = static_cast<double>(blipProfile.getMaxReference());
    isElectronic = ini->getFloat("AUTOBLIP", "ELECTRONIC").value_or(0.0f) != 0.0f;
}

void AutoBlip::onGearRequest(bool up, float clutch, double physicsTime) {
    if (!up && 0.1f < clutch) blipStartTime = physicsTime;
}

void AutoBlip::step(double physicsTime, float speedKMH, bool controlsLocked, float& gas) const {
    // 5 km/h (0x40a00000).
    if (controlsLocked || !(5.0f <= speedKMH)) return;
    if (!(isElectronic || isActive)) return;
    const double t = physicsTime - blipStartTime;
    if (!(0.0 <= t) || !(t < blipPerformTime) || blipProfile.getCount() != 4) return;
    const float p = blipProfile.getValue(static_cast<float>(t));
    const float g = gas <= p ? blipProfile.getValue(static_cast<float>(t)) : gas;
    gas = g <= 1.0f ? (0.0f <= g ? g : 0.0f) : 1.0f;
}

} // namespace oac::physics
