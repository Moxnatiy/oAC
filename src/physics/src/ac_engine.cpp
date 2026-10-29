#include "physics/ac_engine.h"

#include "core/crt.h"
#include "physics/engine.h"

#include <cmath>
#include <cstdio>

namespace oac::physics {
namespace {

float clamp01(float v) { return 1.0f < v ? 1.0f : (v < 0.0f ? 0.0f : v); }

} // namespace

void Engine::precalculatePowerAndTorque() {
    maxPowerW = maxTorqueNM = maxPowerRPM = maxTorqueRPM = 0.0f;
    float rpm = 0.0f;
    int i = 0;
    while (rpm < data.powerCurve.getMaxReference()) {
        const float t = data.powerCurve.getValue(rpm);
        if (t > maxTorqueNM) { // COMISS + JBE: strictly greater, NaN skipped
            maxTorqueNM = t;
            maxTorqueRPM = rpm;
        }
        const float p = rpm * t * 0.1047f; // (rpm · torque) · 0.1047f (0x140287d88..0x140287d8c; 0x1404f958c)
        if (p > maxPowerW) {
            maxPowerW = p;
            maxPowerRPM = rpm;
        }
        i += 50; // 0x32
        rpm = static_cast<float>(i);
    }
}

Engine::Engine(const PhysicsEngine& physics, const config::Ini& ini, const CurveReader& curves) : physics_(physics) {
    // init (0x140285e10): set before loadINI.
    isEngineStallEnabled = false;
    limiterMultiplier = 1.0f;
    coastTorqueMultiplier = 1.0f;
    limiterOn = 0;
    electronicOverride = 1.0f;
    loadINI(ini, curves);
    reset();
    precalculatePowerAndTorque(); // 0x140287d10
    restrictor = 0.0f;
}

void Engine::loadINI(const config::Ini& ini, const CurveReader& curves) {
    // Engine::loadINI (0x140286100).
    const int version = ini.getInt("HEADER", "VERSION").value_or(0);
    std::printf("VERSION=%d\n", version);
    const std::string powerCurve = ini.getString("HEADER", "POWER_CURVE");
    if (!powerCurve.empty()) {
        if (auto c = curves(powerCurve)) data.powerCurve = *c;
        else std::printf("WARNING: power curve %s not found\n", powerCurve.c_str());
    }
    data.minimum = ini.getInt("ENGINE_DATA", "MINIMUM").value_or(0);
    if (data.minimum == 0) data.minimum = 1000;

    const std::string coast = ini.getString("HEADER", "COAST_CURVE");
    if (coast == "FROM_COAST_REF") {
        // loadCoastSettings (0x140285ea0) over [COAST_REF].
        std::printf("GENERATING COAST CURVE PARAMETERS for section COAST_REF\n");
        const float rpm = ini.getFloat("COAST_REF", "RPM").value_or(0.0f);
        const float torque = ini.getFloat("COAST_REF", "TORQUE").value_or(0.0f);
        const float n = ini.getFloat("COAST_REF", "NON_LINEARITY").value_or(0.0f);
        const float linear = (1.0f - n) * rpm - static_cast<float>(data.minimum);
        const float quad = n * rpm;
        data.coast1 = linear == 0.0f ? 0.0f : -(torque / linear);
        data.coast2 = quad == 0.0f ? 0.0f : torque / (quad * quad);
    } else {
        std::printf("WARNING: COAST_CURVE=%s is not ported (only FROM_COAST_REF)\n", coast.c_str());
    }

    inertia = ini.getFloat("ENGINE_DATA", "INERTIA").value_or(0.0f);
    defaultEngineLimiter = ini.getInt("ENGINE_DATA", "LIMITER").value_or(0);
    data.limiter = ini.getInt("ENGINE_DATA", "LIMITER").value_or(0);
    const int hz = ini.getInt("ENGINE_DATA", "LIMITER_HZ").value_or(0);
    // (1000 / hz) / 3 in integer division; 0 → 50 (0x32).
    data.limiterCycles = hz == 0 ? 50 : (1000 / hz) / 3;

    if (ini.hasSection("COAST_SETTINGS")) std::printf("WARNING: [COAST_SETTINGS] is not ported\n");
    if (ini.hasSection("TURBO_0")) std::printf("WARNING: turbos are not ported; turboBoost stays 0\n");
    if (ini.hasSection("OVERLAP")) {
        data.overlapFreq = ini.getFloat("OVERLAP", "FREQUENCY").value_or(0.0f);
        data.overlapGain = ini.getFloat("OVERLAP", "GAIN").value_or(0.0f);
        data.overlapIdealRPM = ini.getFloat("OVERLAP", "IDEAL_RPM").value_or(0.0f);
    }
    if (auto c = curves("throttle.lut")) {
        std::printf("LOADING THROTTLE LUT\n");
        throttleResponseCurve = *c;
    }
    if (defaultEngineLimiter != 0) {
        rpmDamageThreshold = static_cast<float>(defaultEngineLimiter) * 1.05f; // 0x3f866666
        rpmDamageK = 10.0f;
    }
    if (ini.hasSection("DAMAGE")) {
        turboBoostDamageThreshold = ini.getFloat("DAMAGE", "TURBO_BOOST_THRESHOLD").value_or(0.0f);
        turboBoostDamageK = ini.getFloat("DAMAGE", "TURBO_DAMAGE_K").value_or(0.0f);
        rpmDamageThreshold = ini.getFloat("DAMAGE", "RPM_THRESHOLD").value_or(0.0f);
        rpmDamageK = ini.getFloat("DAMAGE", "RPM_DAMAGE_K").value_or(0.0f);
    }
    if (ini.hasSection("BOV")) bovThreshold = ini.getFloat("BOV", "PRESSURE_THRESHOLD").value_or(0.0f);
    if (ini.hasSection("PUSH_TO_PASS")) std::printf("WARNING: [PUSH_TO_PASS] is not ported\n");
    if (ini.hasSection("THROTTLE_RESPONSE")) std::printf("WARNING: [THROTTLE_RESPONSE] is not ported\n");
}

float Engine::getThrottleResponseGas(float gas, float rpm) const {
    // 0x140285b90; the curves read percent (· 100, 0x42c80000; · 0.01, 0x3c23d70a).
    if (throttleResponseCurve.getCount() == 0 || throttleResponseCurveMax.getCount() == 0) {
        if (throttleResponseCurve.getCount() != 0) return clamp01(throttleResponseCurve.getValue(gas * 100.0f) * 0.01f);
        return gas;
    }
    const float g = gas * 100.0f;
    const float lo = clamp01(throttleResponseCurve.getValue(g) * 0.01f);
    const float hi = clamp01(throttleResponseCurveMax.getValue(g) * 0.01f);
    const float k = clamp01(rpm / throttleResponseCurveMaxRef);
    return (hi - lo) * k + lo;
}

void Engine::step(const EngineInput& input, float) {
    // Engine::step (0x1402880e0), from the disassembly.
    lastInput = input;
    lastInput.gasInput = getThrottleResponseGas(lastInput.gasInput, input.rpm);
    // p2p: not ported.
    if (0.0f < gasCoastOffset) {
        const float o = gasCoastOffset * clamp01((input.rpm - static_cast<float>(data.minimum)) / static_cast<float>(coastEntryRpm));
        lastInput.gasInput = clamp01((1.0f - o) * lastInput.gasInput + o);
    }
    if (data.limiter != 0 && static_cast<float>(data.limiter) * limiterMultiplier < lastInput.rpm) limiterOn = data.limiterCycles;
    if (0 < limiterOn) {
        lastInput.gasInput = 0.0f;
        limiterOn = limiterOn - 1;
    }
    if (lifeLeft <= 0.0) fuelPressure = 0.0f;
    const float gas = electronicOverride * lastInput.gasInput;
    lastInput.gasInput = gas;
    gasUsage = gas;
    const float rpm = lastInput.rpm;
    float P = data.powerCurve.getValue(rpm);
    float C = data.coast1 != 0.0f ? (rpm - static_cast<float>(data.minimum)) * data.coast1 : 0.0f;
    // stepTurbos: not ported (turboBoost stays 0).
    if (status.turboBoost != 0.0f) P = P * (status.turboBoost + 1.0f);
    if (data.coast2 != 0.0f) {
        const float d = rpm - static_cast<float>(data.minimum);
        const float s = 0.0f < rpm ? 1.0f : (rpm < 0.0f ? -1.0f : 0.0f);
        C = C - d * d * data.coast2 * s;
    }
    // Coast generators (ERS): none ported.
    if (rpm <= static_cast<float>(data.minimum)) {
        C = 0.0f;
        status.externalCoastTorque = 0.0;
    }
    bov = bovThreshold < (1.0f - lastInput.gasInput) * status.turboBoost ? 1.0f : 0.0f;
    // Turbo and rpm damage (lifeLeft): not ported — mechanicalDamageRate is
    // not read.
    float air = physics_.getAirDensity() * 0.82630974f; // 0x1404f9598
    if (0.0f < restrictor) {
        air = air - restrictor * input.rpm * 0.0001f * gas; // 1e-4f (0x1404b1f78)
        if (air < 0.0f) air = 0.0f;
    }
    status.outTorque = static_cast<double>(((P - C) * gas + C) * air);
    if (0.0f < fuelPressure) {
        if (static_cast<float>(data.minimum) <= rpm) {
            if (data.overlapGain != 0.0f) {
                // The overlap noise (0x14028855c..0x1402885d9), on the absolute
                // physicsTime: s = sin((((physicsTime · 0.001) · overlapFreq) ·
                // rpm) · 0.00033333333 (double, 0x1404f9590)); outTorque +=
                // (float)(s · 0.5 − 0.5) · (|rpm − overlapIdealRPM| · overlapGain).
                const double s = crt::sin(physics_.physicsTime() * 0.001 * static_cast<double>(data.overlapFreq) *
                                          static_cast<double>(rpm) * 0.0003333333333333333);
                const float amp = std::fabs(rpm - data.overlapIdealRPM) * data.overlapGain;
                status.outTorque = static_cast<double>(static_cast<float>(s * 0.5 - 0.5) * amp) + status.outTorque;
            }
        } else if (!isEngineStallEnabled) {
            // max(outTorque, 15.0) (0x1404bb940).
            if (status.outTorque < 15.0) status.outTorque = 15.0;
        } else {
            // rpm · -0.01f, or starterTorque while the starter key is held:
            // the stall path — not ported (isEngineStallEnabled is false after init).
            status.outTorque = static_cast<double>(rpm * -0.01f);
        }
    }
    if (fuelPressure < 1.0f) {
        const double x = static_cast<double>(lastInput.rpm) * -0.01;
        status.outTorque = (status.outTorque - x) * static_cast<double>(fuelPressure) + x;
    }
    // Torque generators (KERS, ERS): none ported.
    status.isLimiterOn = limiterOn != 0;
    if (!std::isfinite(status.outTorque)) std::printf("!_finite(output->outTorque) : %f\n", status.outTorque);
    electronicOverride = 1.0f;
    // rpm · torque · 0.1047f (as a double, 0x3fbacd9e80000000): watts.
    const double w = static_cast<double>(input.rpm) * status.outTorque * 0.1046999990940094;
    if (static_cast<double>(maxPowerW_Dynamic) < w) maxPowerW_Dynamic = static_cast<float>(w);
}

} // namespace oac::physics
