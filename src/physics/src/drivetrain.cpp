#include "physics/drivetrain.h"

#include "physics/tyre.h"

#include "core/crt.h"

#include <cmath>
#include <cstdio>

namespace oac::physics {

Drivetrain::Drivetrain(const PhysicsEngine& physics, const config::Ini& ini, const config::Ini& engineIni,
                       const CurveReader& curves, Tyre* const tyres[4])
    : acEngine(physics, engineIni, curves) {
    // init (0x140266dc0), after Engine::init (the member above).
    totalTorque = 0.0f;
    isShifterSupported = false;
    rootVelocity = 0.0;
    clutchOpenState = false;
    ratio = 12.0;
    diffPowerRamp = 0.7f;
    diffCoastRamp = 0.2f;
    diffPreLoad = 0.0f;
    gearUpTime = 0.10000000149011612; // 0.1f
    gearDnTime = 0.15000000596046448; // 0.15f
    awdFrontShare = 0.3f;
    engine.inertia = 0.009999999776482582; // 0.01f
    drive.inertia = 0.009999999776482582;
    tractionType = TractionType::RWD;
    currentGear = 0;
    finalRatio = 4.0f;
    tyreLeft = tyres[2];
    tyreRight = tyres[3];
    // The tyres' angular inertia now: the compound of Tyre::init.
    outShaftL.inertia = static_cast<double>(tyres[2]->angularInertia());
    outShaftR.inertia = static_cast<double>(tyres[3]->angularInertia());
    cutOff = 0.0;
    lastRatio = -1.0;
    loadINI(ini, tyres);
    // KERS / ERS torque generators, initControllers: not ported.
}

void Drivetrain::loadINI(const config::Ini& ini, Tyre* const tyres[4]) {
    // Drivetrain::loadINI (0x140267440).
    const int version = ini.hasSection("HEADER") ? ini.getInt("HEADER", "VERSION").value_or(0) : 0;
    if (1 < version && ini.hasSection("DAMAGE")) {
        damageRpmWindow = static_cast<double>(ini.getFloat("DAMAGE", "RPM_WINDOW_K").value_or(0.0f));
    }
    const int count = ini.getInt("GEARS", "COUNT").value_or(0);
    auto addGear = [&](const std::string& name, double r) {
        std::printf("ADDING GEAR:%s\n", name.c_str());
        gears.push_back({r, name});
    };
    addGear("R", static_cast<double>(ini.getFloat("GEARS", "GEAR_R").value_or(0.0f)));
    addGear("N", 0.0);
    for (int i = 1; i <= count; ++i) {
        addGear(std::to_string(i), static_cast<double>(ini.getFloat("GEARS", "GEAR_" + std::to_string(i)).value_or(0.0f)));
    }
    finalRatio = ini.getFloat("GEARS", "FINAL").value_or(0.0f);
    diffPowerRamp = ini.getFloat("DIFFERENTIAL", "POWER").value_or(0.0f);
    diffCoastRamp = ini.getFloat("DIFFERENTIAL", "COAST").value_or(0.0f);
    if (1.0f <= diffPowerRamp && 1.0f <= diffCoastRamp) {
        diffType = DifferentialType::Spool;
        std::printf("Activating differential spool code\n");
    }
    diffPreLoad = ini.getFloat("DIFFERENTIAL", "PRELOAD").value_or(0.0f);
    const std::string type = ini.getString("TRACTION", "TYPE");
    if (type == "FWD") {
        tractionType = TractionType::FWD;
        tyreLeft = tyres[0];
        tyreRight = tyres[1];
        outShaftL.inertia = static_cast<double>(tyres[0]->angularInertia());
        outShaftR.inertia = static_cast<double>(tyres[1]->angularInertia());
    } else if (type == "RWD") {
        tractionType = TractionType::RWD;
    } else if (type == "AWD" || ini.hasSection("AWD2")) {
        std::printf("WARNING: AWD drivetrains are not ported; treated as RWD\n");
    } else {
        std::printf("ERROR: TRACTION TYPE NOT FOUND\n");
    }
    gearUpTime = static_cast<double>(ini.getFloat("GEARBOX", "CHANGE_UP_TIME").value_or(0.0f) * 0.001f);
    gearDnTime = static_cast<double>(ini.getFloat("GEARBOX", "CHANGE_DN_TIME").value_or(0.0f) * 0.001f);
    if (gearDnTime == 0.0) gearDnTime = 0.15;
    if (gearUpTime == 0.0) gearUpTime = 0.1;
    autoCutOffTime = static_cast<double>(ini.getFloat("GEARBOX", "AUTO_CUTOFF_TIME").value_or(0.0f)) * 0.001;
    isShifterSupported = ini.getInt("GEARBOX", "SUPPORTS_SHIFTER").value_or(0) != 0;
    // [DOWNSHIFT_PROTECTION], only when the car has no H shifter.
    if (ini.hasSection("DOWNSHIFT_PROTECTION") && !isShifterSupported) {
        downshiftProtection.isActive = ini.getInt("DOWNSHIFT_PROTECTION", "ACTIVE").value_or(0) != 0;
        downshiftProtection.isDebug = ini.getInt("DOWNSHIFT_PROTECTION", "DEBUG").value_or(0) != 0;
        downshiftProtection.overrev = ini.getInt("DOWNSHIFT_PROTECTION", "OVERREV").value_or(0);
        downshiftProtection.lockN = ini.getInt("DOWNSHIFT_PROTECTION", "LOCK_N").value_or(0) != 0;
    }
    clutchMaxTorque = static_cast<double>(ini.getFloat("CLUTCH", "MAX_TORQUE").value_or(0.0f));
    if (clutchMaxTorque == 0.0) clutchMaxTorque = 450.0;
    validShiftRPMWindow = static_cast<double>(ini.getFloat("GEARBOX", "VALID_SHIFT_RPM_WINDOW").value_or(0.0f));
    orgRpmWindow = validShiftRPMWindow;
    controlsWindowGain = static_cast<double>(ini.getFloat("GEARBOX", "CONTROLS_WINDOW_GAIN").value_or(0.0f));
    if (validShiftRPMWindow == 0.0) validShiftRPMWindow = 500.0;
    const float gearboxInertia = ini.getFloat("GEARBOX", "INERTIA").value_or(0.0f);
    if (gearboxInertia != 0.0f) {
        clutchInertia = gearboxInertia;
        drive.inertia = static_cast<double>(gearboxInertia);
    }
}

void Drivetrain::reset() {
    clutchOpenState = true;
    rootVelocity = 0.0;
    engine.velocity = outShaftL.velocity = outShaftR.velocity = outShaftLF.velocity = outShaftRF.velocity = drive.velocity = 0.0;
    request = GearChangeRequest::None;
    validShiftRPMWindow = orgRpmWindow;
    acEngine.reset();
}

bool Drivetrain::gearUp(bool locked) {
    if (locked) return false;
    if (static_cast<std::size_t>(currentGear) >= gears.size() - 1) return false;
    if (request != GearChangeRequest::None) return false;
    requestTimeout = gearUpTime;
    request = GearChangeRequest::Up;
    requestTimeAccumulator = 0.0;
    requestedGear = currentGear + 1;
    if (onGearRequest) onGearRequest(true); // evOnGearRequest (Autoclutch::onGearRequest)
    if (autoCutOffTime != 0.0) cutOff = autoCutOffTime;
    currentGear = 1;
    return true;
}

bool Drivetrain::gearDown(bool locked, float speedKMH) {
    if (locked) return false;
    if (downshiftProtection.isActive && 0 < currentGear) {
        const double lower = gears[static_cast<std::size_t>(currentGear - 1)].ratio;
        if (lower != 0.0 && gears[static_cast<std::size_t>(currentGear)].ratio != 0.0) {
            // 333.33333 (0x1404f67f0), 0.5 (0x1404abb18), 0.15915507152579872
            // (0x1404f67e8, bits 0x3fc45f318199117e — not 1/2π), 60
            // (0x1404abb30); the grouping of 0x140266702..0x14026677d.
            double dL = (outShaftL.velocity - outShaftL.oldVelocity) * 333.33333043588533;
            if (0.0 < dL) dL = 0.0;
            double dR = (outShaftR.velocity - outShaftR.oldVelocity) * 333.33333043588533;
            if (0.0 < dR) dR = 0.0;
            const double left = gearDnTime * dL + outShaftL.velocity;
            const double right = gearDnTime * dR + outShaftR.velocity;
            const double rpm = lower * ((right + left) * 0.5) * static_cast<double>(finalRatio) * 0.15915507152579872 * 60.0;
            // Engine::getLimiterRPM (0x140285a50): (int)((float)limiter · limiterMultiplier).
            const int limiter = static_cast<int>(static_cast<float>(acEngine.data.limiter) * acEngine.limiterMultiplier);
            if (static_cast<double>(limiter + downshiftProtection.overrev) < rpm) {
                if (downshiftProtection.isDebug) std::printf("DSP: G:%d pRPM: %d , limitRPM: %d\n", currentGear - 1, static_cast<int>(rpm), limiter + downshiftProtection.overrev);
                // downshiftProtectionFunction (the HUD's warning): not ported.
                return false;
            }
        } else if (downshiftProtection.lockN && lower == 0.0 && 2.0f < speedKMH) {
            return false;
        }
    }
    if (currentGear <= 0 || request != GearChangeRequest::None) return false;
    request = GearChangeRequest::Down;
    requestTimeout = gearDnTime;
    requestTimeAccumulator = 0.0;
    requestedGear = currentGear - 1;
    if (onGearRequest) onGearRequest(false); // evOnGearRequest
    currentGear = 1;
    return true;
}

void Drivetrain::setCurrentGear(int gear, bool force, float gas) {
    // isGearboxLocked (a gear other than N while locked → N): not ported.
    isGearGrinding = false;
    if (gear < 0 || static_cast<std::size_t>(gear) >= gears.size() || gear == currentGear) return;
    if (gear != 1 && !force) {
        // The rev-matching window: · 0.15915507152579872 · 60 turns rad/s
        // into rpm (0x3fc45f318199117e, 0x404e000000000000).
        const double window = validShiftRPMWindow;
        const double miss =
            std::fabs(engine.velocity - gears[static_cast<std::size_t>(gear)].ratio * drive.velocity * static_cast<double>(finalRatio));
        const double clutchMiss = static_cast<double>(locClutch) * miss;
        if (window <= ((static_cast<double>(gas) * static_cast<double>(locClutch) * miss - clutchMiss) * controlsWindowGain + clutchMiss) *
                          0.15915507152579872 * 60.0) {
            isGearGrinding = true;
            // The window shrinks with mechanical damage: mechanicalDamageRate
            // is not ported.
            return;
        }
    }
    currentGear = gear;
}

float Drivetrain::getEngineRPM() const {
    // (float)engine.velocity · 0.15915507f (0x1404f67d0) · 60 (0x1404b4d30).
    return static_cast<float>(engine.velocity) * 0.15915507f * 60.0f;
}

double Drivetrain::getInertiaFromEngine() const {
    if (ratio == 0.0) return engine.inertia;
    const double shafts = outShaftL.inertia + drive.inertia + outShaftR.inertia;
    // The asm adds (clutchInertia + engine.inertia) as one term (0x140266bed).
    return shafts / std::fabs(ratio * ratio) + (static_cast<double>(clutchInertia) + engine.inertia);
}

double Drivetrain::getInertiaFromWheels() const {
    // RWD / FWD (AWD is not ported).
    if (ratio == 0.0) return outShaftL.inertia + drive.inertia + outShaftR.inertia;
    const double r2 = std::fabs(ratio * ratio);
    if (clutchOpenState) return r2 * static_cast<double>(clutchInertia) + drive.inertia + outShaftL.inertia + outShaftR.inertia;
    return r2 * (static_cast<double>(clutchInertia) + engine.inertia) + drive.inertia + outShaftL.inertia + outShaftR.inertia;
}

void Drivetrain::accelerateDrivetrainBlock(double a, bool) {
    drive.velocity = a + drive.velocity;
    // AWD's share split: not ported. diffType < 2 always.
    outShaftR.velocity = a + outShaftR.velocity;
    outShaftL.velocity = a + outShaftL.velocity;
}

void Drivetrain::reallignSpeeds(float) {
    if (ratio == 0.0) return;
    const double dv = drive.velocity;
    if (locClutch <= 0.9f) { // 0x3f666666
        rootVelocity = dv * ratio;
    } else {
        const double root = rootVelocity;
        rootVelocity = root - (1.0 - engine.inertia / getInertiaFromEngine()) * (root / ratio - dv) * std::fabs(ratio);
    }
    accelerateDrivetrainBlock(static_cast<double>(static_cast<float>(rootVelocity / ratio - dv)), false);
    if (!clutchOpenState) engine.velocity = rootVelocity;
    if (ratio != 0.0 && 0.5 < std::fabs(drive.velocity - rootVelocity / ratio)) {
        std::printf("NOT GOOD, WE ARE STUFFED %f expected %f\n", drive.velocity, rootVelocity / ratio);
    }
}

void Drivetrain::step(float dt, const DrivetrainInputs& in) {
    // Drivetrain::step (0x14026b130).
    outShaftLF.oldVelocity = outShaftLF.velocity;
    outShaftRF.oldVelocity = outShaftRF.velocity;
    outShaftL.oldVelocity = outShaftL.velocity;
    outShaftR.oldVelocity = outShaftR.velocity;
    locClutch = crt::powf(in.clutch, 1.5f); // powf (Drivetrain::step 0x14026b130)
    currentClutchTorque = 0.0f;
    // stepControllers: no dynamic controllers ported.
    step2WD(dt, in);
}

void Drivetrain::step2WD(float dt, const DrivetrainInputs& in) {
    // Drivetrain::step2WD (0x1402694e0), from the disassembly.
    const double ddt = static_cast<double>(dt);
    if ((request == GearChangeRequest::Up || request == GearChangeRequest::Down) && requestTimeout < requestTimeAccumulator) {
        request = GearChangeRequest::None;
        currentGear = requestedGear;
    }
    if (request != GearChangeRequest::None) requestTimeAccumulator = ddt + requestTimeAccumulator;
    ratio = static_cast<double>(finalRatio) * getCurrentGear().ratio;
    engine.inertia = static_cast<double>(acEngine.inertia);
    // Wheel torque generators (KERS on the wheels): none ported.
    if (lastRatio != ratio) {
        reallignSpeeds(dt);
        lastRatio = ratio;
    }
    float gas;
    if (0.0 < cutOff) {
        gas = 0.0f;
        cutOff = cutOff - ddt;
    } else {
        gas = in.gas;
    }
    acEngine.step({gas, 0.0f, 0.0f, static_cast<float>(engine.velocity) * 0.15915507f * 60.0f}, dt);

    if (locClutch < 1.0f) {
        clutchOpenState = true;
    } else if (engine.velocity == 0.0) {
        clutchOpenState = rootVelocity != 0.0;
    } else {
        // 1.0 (0x1404abb20), 0.1 (0x1404abb10).
        clutchOpenState = 0.1 <= std::fabs(rootVelocity / engine.velocity - 1.0);
    }

    double I = engine.inertia; // getInertiaFromEngine inline
    if (ratio != 0.0) {
        I = (outShaftL.inertia + drive.inertia + outShaftR.inertia) / std::fabs(ratio * ratio) +
            (static_cast<double>(clutchInertia) + engine.inertia);
    }
    const double Iw = getInertiaFromWheels();
    const double outTorque = acEngine.status.outTorque;
    auto& left = tyreLeft->statusForDrivetrain();
    auto& right = tyreRight->statusForDrivetrain();
    double clutchT = 0.0; // XMM10: 0 unless the clutch is open
    if (clutchOpenState) {
        const double ev = engine.velocity;
        const double root = rootVelocity;
        const double dv = ev - root;
        // 4.0 (0x1404c8108).
        clutchT = -(dv / (std::fabs(dv) + 4.0) * (static_cast<double>(locClutch) * clutchMaxTorque));
        currentClutchTorque = static_cast<float>(clutchT);
        if (ratio == 0.0) {
            engine.velocity = outTorque / engine.inertia * ddt + ev;
            rootVelocity = engine.velocity;
            const double d = static_cast<double>(right.feedbackTorque + left.feedbackTorque) / Iw * ddt;
            drive.velocity = d + drive.velocity;
            outShaftR.velocity = d + outShaftR.velocity;
            outShaftL.velocity = d + outShaftL.velocity;
        } else {
            engine.velocity = (clutchT + outTorque) / engine.inertia * ddt + ev;
            const double r = ddt * (-clutchT / (I - engine.inertia));
            rootVelocity = r + root;
            accelerateDrivetrainBlock(r / ratio, true);
            const double d = ddt * (static_cast<double>(right.feedbackTorque + left.feedbackTorque) / Iw);
            rootVelocity = d * ratio + rootVelocity;
            drive.velocity = d + drive.velocity;
            outShaftR.velocity = d + outShaftR.velocity;
            outShaftL.velocity = d + outShaftL.velocity;
        }
    } else if (ratio == 0.0) {
        rootVelocity = outTorque / I * ddt + rootVelocity;
        const double d = static_cast<double>(right.feedbackTorque + left.feedbackTorque) / Iw * ddt;
        drive.velocity = d + drive.velocity;
        outShaftR.velocity = d + outShaftR.velocity;
        outShaftL.velocity = d + outShaftL.velocity;
    } else {
        const double r = ddt * (outTorque / I);
        rootVelocity = r + rootVelocity;
        accelerateDrivetrainBlock(r / ratio, true);
        const double d = ddt * (static_cast<double>(right.feedbackTorque + left.feedbackTorque) / Iw);
        rootVelocity = d * ratio + rootVelocity;
        drive.velocity = d + drive.velocity;
        outShaftR.velocity = d + outShaftR.velocity;
        outShaftL.velocity = d + outShaftL.velocity;
    }

    // The differential.
    if (diffType == DifferentialType::LSD) {
        double T = static_cast<double>(locClutch) * outTorque;
        if (clutchT != 0.0) T = -clutchT;
        const double ar = std::fabs(ratio);
        if (0.0 < T) {
            T = ar * (static_cast<double>(diffPowerRamp) * T);
        } else {
            T = std::fabs(ar * (static_cast<double>(diffCoastRamp) * T));
        }
        T = T + static_cast<double>(diffPreLoad);
        const double L = outShaftL.velocity, R = outShaftR.velocity, D = drive.velocity;
        // 0.01f and 0.1f as doubles (0x1404c7e98, 0x1404f67e0).
        const double s = -((L - R) / (std::fabs(L - R) + 0.009999999776482582) * T);
        const float fbDiff = right.feedbackTorque - left.feedbackTorque;
        if (0.10000000149011612 <= std::fabs(L - D) || T < std::fabs(static_cast<double>(fbDiff))) {
            const double a = ddt * (s / outShaftL.inertia * 0.5);
            double l = L + a;
            const double r = R - a;
            const double k = ddt * (static_cast<double>(fbDiff) / outShaftR.inertia * 0.5);
            l = l - k;
            outShaftL.velocity = l;
            outShaftR.velocity = k + r;
        } else {
            outShaftR.velocity = D;
            outShaftL.velocity = D;
        }
    } else {
        outShaftL.velocity = drive.velocity;
        outShaftR.velocity = drive.velocity;
    }

    // Both driven wheels locked: the brakes hold the drivetrain.
    if (left.isLocked && right.isLocked) {
        const double engineT = std::fabs(std::fabs(ratio) * outTorque);
        const float brakes = tyreLeft->absOverride() * tyreLeft->brakeTorque() + tyreLeft->handBrakeTorque() +
                             tyreRight->absOverride() * tyreRight->brakeTorque() + tyreRight->handBrakeTorque();
        if (static_cast<double>(brakes) < engineT || 1.0f < in.speed) {
            left.isLocked = false;
            right.isLocked = false;
        } else if (clutchOpenState) {
            rootVelocity = 0.0;
            drive.velocity = 0.0;
            outShaftL.velocity = 0.0;
            outShaftR.velocity = 0.0;
        }
    }

    if (!clutchOpenState) engine.velocity = rootVelocity;
    if (ratio != 0.0 && 0.5 < std::fabs(drive.velocity - rootVelocity / ratio)) {
        std::printf("NOT GOOD, WE ARE STUFFED %f expected %f\n", drive.velocity, rootVelocity / ratio);
    }
    left.angularVelocity = static_cast<float>(outShaftL.velocity);
    right.angularVelocity = static_cast<float>(outShaftR.velocity);
    // stepRotationMatrix on both (the visual wheel only).
    tyreLeft->stepRotationMatrix(dt);
    tyreRight->stepRotationMatrix(dt);

    if (ratio == 0.0) {
        totalTorque = std::fabs(static_cast<float>(outTorque) * locClutch);
    } else {
        totalTorque = std::fabs(std::fabs(static_cast<float>(ratio)) * (static_cast<float>(outTorque) * locClutch) -
                                (left.feedbackTorque + right.feedbackTorque));
    }
    // The reaction torque on the body / rigid axle: AXLE suspensions and
    // torqueModeEx == reactionTorques only — not ported (lotus: double
    // wishbone, torqueModeEx original).
}

} // namespace oac::physics
