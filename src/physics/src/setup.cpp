#include "physics/setup.h"

#include "physics/aero.h"
#include "physics/antiroll_bar.h"
#include "physics/brakes.h"
#include "physics/drivetrain.h"
#include "physics/suspension.h"
#include "physics/tyre.h"

#include <cstdio>
#include <utility>

namespace oac::physics {

SetupItem::SetupItem(std::string n, float* target, std::string u, bool att, float mult, float labelMult)
    : name(std::move(n)), connectedFloat(target), units(std::move(u)), multiplier(mult), attached(att),
      labelMultiplier(labelMult) {
    newValue = *connectedFloat / multiplier; // DIVSS, 0x1402cb23e
}

void SetupManager::initItems(Suspension* const suspensions[4], Tyre* const tyres[4], BrakeSystem* brakes,
                             AntirollBar* const arbs[2], std::vector<Wing>* wings, Drivetrain* drivetrain) {
    // initItems(false): every item starts detached (`XOR EDX,EDX`, 0x1402892c9).
    const bool attached = false;
    static const char* const kWheel[4] = {"LF", "RF", "LR", "RR"};
    // The anti-roll bars' k, in N/m and N/mm (1000.0f, 0x447a0000).
    items_.emplace_back("ARB_FRONT", &arbs[0]->k, "N/m", attached, 1.0f, 1.0f);
    items_.emplace_back("ARB_REAR", &arbs[1]->k, "N/m", attached, 1.0f, 1.0f);
    items_.emplace_back("ARB_FRONT_NMM", &arbs[0]->k, "N/mm", attached, 1000.0f, 1.0f);
    items_.emplace_back("ARB_REAR_NMM", &arbs[1]->k, "N/mm", attached, 1000.0f, 1.0f);
    // WING_<n> per aeroMap.wings[n]: status.angle (Wing +0x25c), or
    // status.inputAngle (+0x260) when data.hasController (+0x240) — the
    // controller then writes the angle from it.
    for (std::size_t n = 0; n < wings->size(); ++n) {
        Wing& w = (*wings)[n];
        float* target = w.data.hasController ? &w.status.inputAngle : &w.status.angle;
        items_.emplace_back("WING_" + std::to_string(n), target, "deg", attached, 1.0f, 1.0f);
    }
    for (int i = 0; i < 4; ++i) {
        items_.emplace_back(std::string("PRESSURE_") + kWheel[i], &tyres[i]->pressureStaticRef(), "psi", attached, 1.0f, 1.0f);
    }
    // 0.01f (0x3c23d70a).
    items_.emplace_back("BRAKE_POWER_MULT", &brakes->brakePowerMultiplier, "%", attached, 0.01f, 1.0f);
    items_.emplace_back("FRONT_BIAS", &brakes->frontBias, "%", attached, 0.01f, 1.0f);
    for (int i = 0; i < 4; ++i) {
        const std::string w = kWheel[i];
        const Suspension::SetupTargets t = suspensions[i]->setupTargets();
        items_.emplace_back("DAMP_FAST_BUMP_" + w, &t.damper->bumpFast, "", attached, 1.0f, 1.0f);
        items_.emplace_back("DAMP_BUMP_" + w, &t.damper->bumpSlow, "", attached, 1.0f, 1.0f);
        items_.emplace_back("DAMP_FAST_REBOUND_" + w, &t.damper->reboundFast, "", attached, 1.0f, 1.0f);
        items_.emplace_back("DAMP_REBOUND_" + w, &t.damper->reboundSlow, "", attached, 1.0f, 1.0f);
        // 1000.0f (0x447a0000).
        items_.emplace_back("BUMP_STOP_RATE_" + w, t.bumpStopRate, "", attached, 1000.0f, 1.0f);
        items_.emplace_back("SPRING_RATE_" + w, t.k, "", attached, 1000.0f, 1.0f);
        items_.emplace_back("PROGRESSIVE_SPRING_RATE_" + w, t.progressiveK, "", attached, 1000.0f, 1.0f);
        // 1e-4f (0x38d1b717).
        items_.emplace_back("ROD_LENGTH_" + w, t.rodLength, "", attached, 0.0001f, 1.0f);
        // -0.0017453292f (0xbae4c388) on the left wheels, +0.0017453292f
        // (0x3ae4c388) on the right ones (their staticCamber is negated);
        // labelMultiplier 0.1f (0x3dcccccd).
        const float camberMult = i % 2 == 0 ? -0.0017453292f : 0.0017453292f;
        items_.emplace_back("CAMBER_" + w, t.staticCamber, "deg", attached, camberMult, 0.1f);
        // 1e-5f (0x3727c5ac).
        items_.emplace_back("TOE_OUT_" + w, t.toeOutLinear, "", attached, 0.00001f, 1.0f);
        // The rear toe items reseat their steer link when the value changes:
        // TOE_OUT_LR's lambda (_Do_call 0x140288f00) calls
        // car->suspensions[2]->setSteerLengthOffset(0.0f), TOE_OUT_RR's
        // (0x140288ee0) suspensions[3] — ISuspension vtable +0x28. The front
        // ones have none (SteeringSystem::step reseats them every step). This
        // is what moves the rear steer-link anchors off their construction
        // values at session start (03-car-at-rest.md, sixteenth pass).
        if (i >= 2) {
            Suspension* s = suspensions[i];
            items_.back().onValueChanged = [s](SetupItem*) { s->setSteerLengthOffset(0.0f); };
        }
        // 0.001f (0x3a83126f).
        items_.emplace_back("PACKER_RANGE_" + w, t.packerRange, "mm", attached, 0.001f, 1.0f);
    }
    // INTERNAL_GEAR_n (gearSettings, an onValueChanged lambda): not created
    // yet. FINAL_RATIO → drivetrain.finalRatio, multiplier 1, attached = true
    // (the item's flag set after the push); ENGINE_LIMITER →
    // Engine::limiterMultiplier (+0x14c), COAST_TORQUE_MULT →
    // coastTorqueMultiplier (+0x148), multiplier 0.01f, detached.
    if (drivetrain) {
        items_.emplace_back("FINAL_RATIO", &drivetrain->finalRatio, "", attached, 1.0f, 1.0f);
        items_.back().attached = true;
        items_.emplace_back("ENGINE_LIMITER", &drivetrain->acEngine.limiterMultiplier, "", attached, 0.01f, 1.0f);
        items_.emplace_back("COAST_TORQUE_MULT", &drivetrain->acEngine.coastTorqueMultiplier, "", attached, 0.01f, 1.0f);
    }
}

SetupItem* SetupManager::find(const std::string& name) {
    for (auto& item : items_) {
        if (item.name == name) return &item;
    }
    return nullptr;
}

void SetupManager::initRules(const config::Ini& carIni) {
    // SetupManager::init (0x140289290): INIReader::hasSection("RULES"), then
    // getFloat("RULES", "MIN_HEIGHT") — a missing key reads 0 — and, when
    // 0 < it, a second getFloat stored in minimumHeight_m.
    if (!carIni.hasSection("RULES")) return;
    checkRules = true;
    const float v = carIni.getFloat("RULES", "MIN_HEIGHT").value_or(0.0f);
    if (0.0f < v) minimumHeight_m = carIni.getFloat("RULES", "MIN_HEIGHT").value_or(0.0f);
}

void SetupManager::step() {
    // The For_each lambda (0x140288b20).
    for (auto& item : items_) {
        const float v = item.newValue * item.multiplier;
        if (item.attached && v != *item.connectedFloat) {
            // The number in brackets is not read yet (0 in the measured log).
            std::printf("Setup change for Car: %s [%d] Changing: %s from %f to %f\n", carName.c_str(), 0, item.name.c_str(),
                        static_cast<double>(*item.connectedFloat), static_cast<double>(v));
            *item.connectedFloat = v;
            // The rules' waitTime = maxWaitTime comes before the printf; not ported.
            if (item.onValueChanged) item.onValueChanged(&item);
        }
    }
}

} // namespace oac::physics
