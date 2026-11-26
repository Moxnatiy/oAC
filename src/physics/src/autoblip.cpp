#include "physics/autoblip.h"

namespace oac::physics {

void AutoBlip::init(const ks::INIReader* ini) {
    blipStartTime = 0.0;
    isActive = true;
    if (!ini) return;
    const float level = ini->getFloat("AUTOBLIP", "LEVEL");
    blipProfile = config::Curve{};
    blipProfile.addValue(0.0f, 0.0f);
    blipProfile.addValue(ini->getFloat("AUTOBLIP", "POINT_0"), level);
    blipProfile.addValue(ini->getFloat("AUTOBLIP", "POINT_1"), level);
    blipProfile.addValue(ini->getFloat("AUTOBLIP", "POINT_2"), 0.0f);
    blipPerformTime = static_cast<double>(blipProfile.getMaxReference());
    isElectronic = ini->getFloat("AUTOBLIP", "ELECTRONIC") != 0.0f;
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
