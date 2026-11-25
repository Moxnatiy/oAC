#include "physics/driving_assists.h"

#include "physics/car.h"
#include "physics/engine.h"

#include <algorithm>

namespace oac::physics {

DrivingAssists DrivingAssists::read(const config::Ini* a, const config::Ini* controls) {
    DrivingAssists d;
    if (a) {
        const auto i = [&](const char* k) { return a->getInt("ASSISTS", k).value_or(0); };
        const auto f = [&](const char* k) { return a->getFloat("ASSISTS", k).value_or(0.0f); };
        d.idealLine = i("IDEAL_LINE");
        d.autoBlip = i("AUTO_BLIP");
        d.stabilityControl = f("STABILITY_CONTROL");
        d.autoShifter = i("AUTO_SHIFTER");
        d.abs = i("ABS");
        d.tractionControl = i("TRACTION_CONTROL");
        d.autoClutch = i("AUTO_CLUTCH");
        d.damage = i("DAMAGE");
        d.fuelRate = f("FUEL_RATE");
        d.tyreWear = f("TYRE_WEAR");
        d.tyreBlankets = i("TYRE_BLANKETS");
        d.slipStream = f("SLIPSTREAM");
    }
    if (controls) d.inputMethod = controls->getString("HEADER", "INPUT_METHOD");
    return d;
}

void DrivingAssists::apply(Car& car, PhysicsEngine& engine) const {
    // AUTO_BLIP → CarAvatar::setAutoBlip (0x1400d9c50; lambda 0x1400d07a0):
    // autoBlip.isActive (Car +0x3340); off with drivetrain.isShifterSupported
    // (Car +0x7d8) → drivetrain.autoCutOffTime (Car +0x8e0) = 0.
    car.autoBlip().isActive = autoBlip != 0;
    if (autoBlip == 0 && car.drivetrain().isShifterSupported) car.drivetrain().autoCutOffTime = 0.0;
    // STABILITY_CONTROL · 0.01f (0x3c23d70a) → CarAvatar::setStabilityControl
    // (0x1400da8c0; lambda 0x1400d0b40): stabilityControl.gain (Car +0x34f0)
    // = v when 0 < v, else 0.
    {
        const float v = stabilityControl * 0.01f;
        car.stabilityControl().gain = 0.0f < v ? v : 0.0f;
    }
    // AUTO_SHIFTER → CarAvatar::setAutoShifter (0x1400d9d50; lambda
    // 0x1400d09b0): autoShift.isActive (Car +0x33e8); the controls
    // provider's vfunc +0x38 with the same flag is not ported.
    car.autoShift().isActive = autoShifter != 0;
    // ABS → CarAvatar::setAbsEnabled(on, factory) (0x1400d9bc0; lambda
    // 0x1400d0bc0): abs.isActive (+0x959) = on; with factory also
    // abs.isPresent (+0x958) = on. 0 → (false, true), 1 → (true, false),
    // 2 → (true, true); any other value: no call.
    const auto setFlags = [](bool& present, bool& active, int mode) {
        if (mode == 0) { active = false; present = false; }
        else if (mode == 1) active = true;
        else if (mode == 2) { active = true; present = true; }
    };
    setFlags(car.abs().isPresent, car.abs().isActive, abs);
    // TRACTION_CONTROL → CarAvatar::setTcEnabled (0x1400da950; lambda
    // 0x1400d0a90): tractionControl +0xa01 / +0xa00, the same rule.
    setFlags(car.tractionControl().isPresent, car.tractionControl().isActive, tractionControl);
    // AUTO_CLUTCH, forced on by INPUT_METHOD X360 or KEYBOARD →
    // CarAvatar::setAutoClutchEnabled (0x1400d9ce0): useAutoOnStart = on;
    // on → useAutoOnChange = true. (A controls provider that needs the
    // clutch refusing "off" is not ported.)
    const bool clutchOn = autoClutch != 0 || inputMethod == "X360" || inputMethod == "KEYBOARD";
    car.autoClutch().useAutoOnStart = clutchOn;
    if (clutchOn) car.autoClutch().useAutoOnChange = true;
    // Offline only (no ACClient): DAMAGE · 0.01f → mechanicalDamageRate,
    // FUEL_RATE → fuelConsumptionRate, TYRE_WEAR → tyreConsumptionRate,
    // TYRE_BLANKETS ≠ 0 → allowTyreBlankets. SLIPSTREAM → max(v, 1): car 0's
    // CarAvatar::setSlipStreamEffects(v, 1) (the others' (1, v): one car here).
    engine.mechanicalDamageRate = static_cast<float>(damage) * 0.01f;
    engine.fuelConsumptionRate = fuelRate;
    engine.tyreConsumptionRate = tyreWear;
    engine.allowTyreBlankets = tyreBlankets != 0;
    car.setSlipStreamEffects(std::max(slipStream, 1.0f), 1.0f);
}

} // namespace oac::physics
