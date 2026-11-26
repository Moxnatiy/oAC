#pragma once

// The drivetrain: Drivetrain (ksPhysicsAC, acs.exe 1.16.4;
// docs/functions/ksPhysicsAC.md, "Drivetrain"). In double, as the original:
// the engine, the gearbox's drive element and the two driven wheels' output
// shafts, the clutch between engine and gearbox, the differential, and the
// driven tyres' angular velocity, which it sets every step.
//
// Ported: init, loadINI (RWD/FWD), step → step2WD whole, reallignSpeeds,
// accelerateDrivetrainBlock, the inertias, getEngineRPM. Not ported yet: AWD
// and AWD_NEW (step4WD, step4WD_new), the dynamic controllers, the gear
// changes (gearUp/gearDown, the shift windows, auto cut-off), KERS/ERS
// torque generators, the AXLE reaction torques.

#include "kscommon/ini_reader.h"
#include "physics/ac_engine.h"

#include <functional>
#include <string>
#include <vector>

namespace oac::physics {

class Tyre;

// GearElement (acs.pdb, 0x18).
struct GearElement {
    double velocity = 0, inertia = 0, oldVelocity = 0;
};

// SGearRatio (acs.pdb, 0x28).
struct GearRatio {
    double ratio = 0;
    std::string name;
};

enum class DifferentialType { LSD = 0, Spool = 1 };
enum class TractionType { RWD = 0, FWD = 1, AWD = 2, AWD_NEW = 3 };
enum class GearChangeRequest { None = 0, Up = 1, Down = 2 };

struct DrivetrainInputs {
    float gas = 0, clutch = 0; // controls.gas, controls.clutch
    float speed = 0;           // Car::getSpeed
};

class Drivetrain {
public:
    // Drivetrain::Drivetrain (0x14026d870), init (0x140266dc0) → loadINI
    // (0x140267440). tyres: the car's four; their angular inertia is taken now.
    Drivetrain(const PhysicsEngine& physics, const ks::INIReader& drivetrainIni, const ks::INIReader& engineIni,
               const CurveReader& curves, Tyre* const tyres[4]);

    void step(float dt, const DrivetrainInputs& in); // 0x14026b130
    void reset();                                    // 0x140269280
    float getEngineRPM() const;                      // 0x140266b80
    double getInertiaFromEngine() const;             // 0x140266ba0
    double getInertiaFromWheels() const;             // 0x140266c20
    const GearRatio& getCurrentGear() const { return gears[static_cast<std::size_t>(currentGear)]; } // 0x140266b10
    // Drivetrain::setCurrentGear (0x1402692e0). isGearboxLocked is not
    // ported (taken as unlocked).
    void setCurrentGear(int gear, bool force, float gas);
    // Drivetrain::gearUp (0x1402669f0): unless the gearbox is locked or in
    // the top gear, and with no request pending: a change-up request
    // (timeout gearUpTime, requestedGear + 1), evOnGearRequest (Autoclutch:
    // not ported), cutOff = autoCutOffTime when ≠ 0, currentGear = 1
    // (neutral) until step2WD engages the requested gear.
    bool gearUp(bool gearboxLocked);
    // Drivetrain::gearDown (0x140266660): the downshift protection (when
    // active, from 1st gear up with both ratios ≠ 0: the predicted rpm
    // (((ratio[g−1] · (((gearDnTime · min(dR, 0) + vR) + (gearDnTime · min(dL,
    // 0) + vL)) · 0.5)) · finalRatio) · 0.15915494) · 60, dX = (vX − oldX) ·
    // 333.33333 — above getLimiterRPM + overrev refuses; with lockN, into
    // neutral above 2 km/h refuses), then a change-down request as gearUp's
    // (timeout gearDnTime).
    bool gearDown(bool gearboxLocked, float speedKMH);
    bool isChangingGear() const { return request != GearChangeRequest::None; } // 0x1402673b0
    // evOnGearRequest (gearUp / gearDown): true for up. Autoclutch's handler.
    std::function<void(bool up)> onGearRequest;

    // DownshiftProtection (acs.pdb): drivetrain.ini [DOWNSHIFT_PROTECTION]
    // ACTIVE, DEBUG, OVERREV, LOCK_N — read only when the section exists and
    // the car does not support an H shifter (loadINI 0x140267440).
    struct DownshiftProtection {
        bool isActive = false, isDebug = false;
        int overrev = 0;
        bool lockN = false;
    } downshiftProtection;

    // The fields as acs.pdb names them.
    float finalRatio = 1.0f;
    GearElement engine, drive, outShaftL, outShaftR, outShaftLF, outShaftRF;
    std::vector<GearRatio> gears;
    double rootVelocity = 0;
    bool clutchOpenState = false;
    double ratio = 0;
    float diffPowerRamp = 0, diffCoastRamp = 0, diffPreLoad = 0;
    DifferentialType diffType = DifferentialType::LSD;
    double cutOff = 0;
    Engine acEngine;
    double clutchMaxTorque = 0;
    float totalTorque = 0, awdFrontShare = 0.1f;
    float currentClutchTorque = 0;
    TractionType tractionType = TractionType::RWD;
    int currentGear = 0;
    double lastRatio = -1.0;
    Tyre* tyreLeft = nullptr;
    Tyre* tyreRight = nullptr;
    GearChangeRequest request = GearChangeRequest::None;
    double requestTimeAccumulator = 0, requestTimeout = 200.0;
    int requestedGear = -1;
    double gearUpTime = 0, gearDnTime = 0, autoCutOffTime = 0, validShiftRPMWindow = 0, controlsWindowGain = 0;
    double damageRpmWindow = 0, orgRpmWindow = 0;
    bool isShifterSupported = false;
    bool isGearGrinding = false;
    float clutchInertia = 1.0f, locClutch = 1.0f;

private:
    void loadINI(const ks::INIReader& ini, Tyre* const tyres[4]); // 0x140267440
    void step2WD(float dt, const DrivetrainInputs& in);        // 0x1402694e0
    void reallignSpeeds(float dt);                              // 0x140269100
    void accelerateDrivetrainBlock(double a, bool useShare);    // 0x1402664c0
};

} // namespace oac::physics
