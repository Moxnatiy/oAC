#pragma once

// DrivingAssistManager's constructor (acs, acs.exe 1.16.4, 0x1400fbd90;
// docs/functions/ksPhysicsAC.md, "The driving assists"): cfg/assists.ini
// [ASSISTS] (and cfg/controls.ini [HEADER] INPUT_METHOD) applied to car 0
// and to the physics engine, offline (no ACClient: the server's overrides
// are not ported).

#include "kscommon/ini_reader.h"

#include <string>

namespace oac::physics {

class Car;
class PhysicsEngine;

// The keys the constructor reads, in its order. A missing key throws in the
// original (INIReader::getInt / getFloat are std::stoi / std::stof on "");
// here it reads as 0.
struct DrivingAssists {
    int idealLine = 0;             // IDEAL_LINE → track->idealLine (not ported)
    int autoBlip = 0;              // AUTO_BLIP → CarAvatar::setAutoBlip
    float stabilityControl = 0.0f; // STABILITY_CONTROL, % → · 0.01f
    int autoShifter = 0;           // AUTO_SHIFTER → CarAvatar::setAutoShifter
    int abs = 0;                   // ABS: 0 off, 1 on (if the car has it), 2 factory
    int tractionControl = 0;       // TRACTION_CONTROL: the same
    std::string inputMethod;       // controls.ini [HEADER] INPUT_METHOD
    int autoClutch = 0;            // AUTO_CLUTCH
    int damage = 0;                // DAMAGE, % → engine.mechanicalDamageRate · 0.01f
    float fuelRate = 0.0f;         // FUEL_RATE → engine.fuelConsumptionRate
    float tyreWear = 0.0f;         // TYRE_WEAR → engine.tyreConsumptionRate
    int tyreBlankets = 0;          // TYRE_BLANKETS → engine.allowTyreBlankets
    float slipStream = 0.0f;       // SLIPSTREAM → setSlipStreamEffects (not ported)

    // assists may be null (all 0); controls null → no INPUT_METHOD.
    static DrivingAssists read(const ks::INIReader* assists, const ks::INIReader* controls);
    // What the constructor does with them to car 0 and the engine — the
    // CarAvatar setters' physics-thread lambdas, applied at once.
    void apply(Car& car, PhysicsEngine& engine) const;
};

} // namespace oac::physics
