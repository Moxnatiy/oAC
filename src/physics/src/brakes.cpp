#include "physics/brakes.h"

#include "physics/tyre.h"

#include <cstdio>

namespace oac::physics {

BrakeSystem::BrakeSystem(const config::Ini& ini, const config::Ini* setupIni) {
    // init (0x14028d690): set before loadINI.
    brakePower = 2000.0f;
    frontBias = 0.7f;
    brakePowerMultiplier = 1.0f;
    electronicOverride = 0.0f;

    // loadINI (0x14028d870).
    brakePower = ini.getFloat("DATA", "MAX_TORQUE").value_or(0.0f);
    frontBias = ini.getFloat("DATA", "FRONT_SHARE").value_or(0.0f);
    handBrakeTorque = ini.getFloat("DATA", "HANDBRAKE_TORQUE").value_or(0.0f);
    hasCockpitBias = ini.getInt("DATA", "COCKPIT_ADJUSTABLE").value_or(0) != 0;
    biasStep = ini.getFloat("DATA", "ADJUST_STEP").value_or(0.0f) * 0.01f; // 0x3c23d70a
    if (ini.hasSection("EBB")) {
        ebbMode = EBBMode::Internal;
        // At least 1.1f (0x3f8ccccd): a smaller value keeps the default.
        const float m = ini.getFloat("EBB", "FRONT_SHARE_MULTIPLIER").value_or(0.0f);
        ebbFrontMultiplier = 1.1f <= m ? m : 1.1f;
    }
    // steer_brake_controller.ini and ctrl_ebb.ini (DynamicController): not
    // ported — the files are not looked for.

    // [TEMPS_FRONT] → discs 0, 1; [TEMPS_REAR] → discs 2, 3. hasBrakeTempsData
    // is whatever the last section's presence was. PERF_CURVE is not read
    // yet (stepTemps is not ported).
    const char* const sections[2] = {"TEMPS_FRONT", "TEMPS_REAR"};
    for (int s = 0; s < 2; ++s) {
        if (ini.hasSection(sections[s])) {
            for (int d = s * 2; d < s * 2 + 2; ++d) {
                discs[d].torqueK = ini.getFloat(sections[s], "TORQUE_K").value_or(0.0f);
                discs[d].coolTransfer = ini.getFloat(sections[s], "COOL_TRANSFER").value_or(0.0f);
                discs[d].coolSpeedFactor = ini.getFloat(sections[s], "COOL_SPEED_FACTOR").value_or(0.0f);
            }
            hasBrakeTempsData = true;
        } else {
            hasBrakeTempsData = false;
        }
    }
    if (hasBrakeTempsData) std::printf("WARNING: brake temperatures are not ported; the discs stay cold\n");

    if (setupIni && setupIni->hasSection("FRONT_BIAS")) {
        limitDown = setupIni->getFloat("FRONT_BIAS", "MIN").value_or(0.0f) * 0.01f;
        limitUp = setupIni->getFloat("FRONT_BIAS", "MAX").value_or(0.0f) * 0.01f;
        std::printf("Brake bias limits set to (%f , %f)\n", static_cast<double>(limitDown), static_cast<double>(limitUp));
    }
}

void BrakeSystem::setManualFrontBias(int dir) {
    if (!hasCockpitBias) return;
    if (-1.0f == biasOverride) biasOverride = frontBias;
    const float v = static_cast<float>(dir) * biasStep + biasOverride;
    if (v > limitUp) biasOverride = limitUp;
    else if (v >= limitDown) biasOverride = v;
    else biasOverride = limitDown;
}

void BrakeSystem::reset(float ambientTemperature) {
    biasOverride = -1.0f;
    for (auto& d : discs) d.t = ambientTemperature;
}

void BrakeSystem::step(float, const BrakeInputs& in, Tyre* const tyres[4]) {
    const float loads[4] = {tyres[0]->status().load, tyres[1]->status().load, tyres[2]->status().load,
                            tyres[3]->status().load};
    const BrakeTorques t = torques(loads, in);
    tyres[0]->brakeTorque() = t.front;
    tyres[1]->brakeTorque() = t.front;
    tyres[2]->brakeTorque() = t.rear;
    tyres[3]->brakeTorque() = t.rear;
    tyres[2]->handBrakeTorque() = t.handBrake;
    tyres[3]->handBrakeTorque() = t.handBrake;
    // steerBrake, stepTemps, the run file: not ported.
    electronicOverride = 0.0f;
}

BrakeTorques BrakeSystem::torques(const float loads[4], const BrakeInputs& in) {
    float bias = biasOverride != -1.0f ? biasOverride : frontBias;
    if (ebbMode == EBBMode::Internal) {
        const float front = loads[1] + loads[0];
        const float all = loads[3] + loads[2] + front;
        // speed · 3.6f (0x1404acd78) against 10 km/h (0x41200000).
        if (all != 0.0f && 10.0f < in.speed * 3.6f) {
            const float e = (front / all) * ebbFrontMultiplier;
            ebbInstant = 1.0f < e ? 1.0f : (e < 0.0f ? 0.0f : e);
        } else {
            ebbInstant = frontBias;
        }
        bias = ebbInstant;
    }
    // EBBMode::DynamicController: ebbController.eval() — not ported.
    float b = limitUp;
    if (bias <= limitUp) b = bias < limitDown ? limitDown : bias;
    const float input = electronicOverride <= in.brake ? in.brake : electronicOverride;
    const float t = brakePower * brakePowerMultiplier * input;
    BrakeTorques out;
    out.front = t * b;
    out.rear = (1.0f - b) * t - rearCorrectionTorque;
    if (out.rear < 0.0f) out.rear = 0.0f;
    out.handBrake = in.handBrake * handBrakeTorque;
    return out;
}

} // namespace oac::physics
