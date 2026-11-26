#pragma once

// AutoBlip (ksPhysicsAC, acs.exe 1.16.4; docs/functions/ksPhysicsAC.md,
// "AutoShifter and AutoBlip"): the throttle blip on downshifts.

#include "config/curve.h"
#include "kscommon/ini_reader.h"

namespace oac::physics {

// AutoBlip (acs.pdb, 0xa8).
class AutoBlip {
public:
    // init (0x1402b9910): blipStartTime 0, active; loadINI (0x1402b99b0):
    // drivetrain.ini [AUTOBLIP] — the profile (0, 0), (POINT_0, LEVEL),
    // (POINT_1, LEVEL), (POINT_2, 0) (ms), blipPerformTime = its last
    // reference, ELECTRONIC ≠ 0 → isElectronic.
    void init(const ks::INIReader* drivetrainIni);
    // The evOnGearRequest handler (lambda a8ef7489, 0x1402b9880): a change
    // down with controls.clutch > 0.1f (0x3dcccccd) starts a blip now.
    void onGearRequest(bool up, float clutch, double physicsTime);
    // step (0x1402b9ef0): unless the controls are locked or below 5 km/h,
    // with isElectronic or isActive, 0 ≤ t = physicsTime − blipStartTime <
    // blipPerformTime and a 4-point profile: gas = clamp(max(gas,
    // profile((float)t)), 0, 1). physicsTime is the absolute clock (ms).
    void step(double physicsTime, float speedKMH, bool controlsLocked, float& gas) const;

    bool isActive = true;         // +0x0: the AUTO_BLIP assist; the AI turns it on
    config::Curve blipProfile;    // +0x10
    double blipStartTime = 0.0;   // +0x90
    bool isElectronic = false;    // +0x98
    double blipPerformTime = 0.0; // +0xa0
};

} // namespace oac::physics
