#pragma once

// AutoShifter and AutoBlip (ksPhysicsAC, acs.exe 1.16.4;
// docs/functions/ksPhysicsAC.md, "AutoShifter and AutoBlip"): the automatic
// gearbox assist and the throttle blip on downshifts. Both act on the car's
// controls in stepComponents, before GearChanger.

#include "config/curve.h"
#include "kscommon/ini_reader.h"

namespace oac::physics {

// What AutoShifter::step reads, and the controls it writes.
struct AutoShifterInputs {
    bool sessionStarted = false; // PhysicsEngine::hasSessionStarted(300.0) (0x4072c00000000000)
    int currentGear = 0, gearCount = 0;
    bool isChangingGear = false;
    float engineRPM = 0;         // Drivetrain::getEngineRPM
    int limiterRPM = 0;          // Engine::getLimiterRPM
    float maxPowerRPM = 0, maxTorqueRPM = 0;
    float drivingTyresSlip = 0;  // RaceEngineer::getDrivingTyresSlip (0x14027bc20): the driven pair's largest ndSlip
    float speed = 0;             // Car::getSpeed, m/s
};
struct AutoShifterControls {
    bool& gearUp;
    bool& gearDn;
    float& gas;
    float clutch;
};

// AutoShifter (acs.pdb, 0x28).
class AutoShifter {
public:
    // init (0x1402ba020): changeDnRpm 4000, slipThreshold 0.8, gasCutoffTime
    // 0.5, changeUpRpm 0, inactive, gasCutoff 0; loadINI (0x1402ba050):
    // drivetrain.ini [AUTO_SHIFTER] when it exists, else ai.ini [GEARS] — UP,
    // DOWN, SLIP_THRESHOLD, GAS_CUTOFF_TIME.
    void init(const ks::INIReader* drivetrainIni, const ks::INIReader* aiIni);
    void step(float dt, const AutoShifterInputs& in, AutoShifterControls c); // 0x1402ba7f0

    bool isActive = false;        // +0x0: the AUTO_SHIFTER assist (DrivingAssistManager); the AI turns it off
    int changeUpRpm = 0;          // +0x4
    int changeDnRpm = 4000;       // +0x8
    float slipThreshold = 0.8f;   // +0xc
    float gasCutoff = 0.0f;       // +0x1c
    float gasCutoffTime = 0.5f;   // +0x20
};

} // namespace oac::physics
