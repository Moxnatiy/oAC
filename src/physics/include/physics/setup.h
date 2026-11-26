#pragma once

// The car's setup: SetupItem and SetupManager (ksPhysicsAC, acs.exe 1.16.4;
// docs/functions/ksPhysicsAC.md, "The setup at session start"). An item
// connects a float of the car to a value in setup units; SetupManager::step
// writes the value back into the car every physics step when it differs.

#include "kscommon/ini_reader.h"

#include <functional>
#include <string>
#include <vector>

namespace oac::physics {

class AntirollBar;
class BrakeSystem;
class Drivetrain;
class Suspension;
class Tyre;
class Wing;

// SetupItem (acs.pdb, 0x88).
struct SetupItem {
    std::string name;
    float* connectedFloat = nullptr;
    std::string units;
    float multiplier = 1.0f;
    float newValue = 0.0f;
    bool attached = false;
    float labelMultiplier = 1.0f;
    // onValueChanged (acs.pdb, +0x60): called by SetupManager::step right
    // after the new value is written (0x140288b20). initItems gives one to
    // TOE_OUT_LR/RR (reseat the rear steer link) and INTERNAL_GEAR_n (not
    // created yet); every other item has none.
    std::function<void(SetupItem*)> onValueChanged;

    // SetupItem::SetupItem (0x1402cb170): newValue = *connectedFloat / multiplier.
    SetupItem(std::string name, float* target, std::string units, bool attached, float multiplier, float labelMultiplier);
};

class SetupManager {
public:
    // SetupManager::init (0x140289290) calls initItems(false) (0x140289570): the
    // items whose targets this port has, in initItems' order — ARB_FRONT,
    // ARB_REAR, ARB_FRONT_NMM, ARB_REAR_NMM, WING_n, PRESSURE_x,
    // BRAKE_POWER_MULT, FRONT_BIAS, then per wheel LF RF LR RR the dampers,
    // BUMP_STOP_RATE, SPRING_RATE, PROGRESSIVE_SPRING_RATE, ROD_LENGTH, CAMBER,
    // TOE_OUT, PACKER_RANGE. Not created yet (their components are not
    // ported): the differentials, the heave springs, INTERNAL_GEAR_n,
    // FINAL_RATIO, ENGINE_LIMITER, COAST_TORQUE_MULT, FF_GAIN, STEER_ASSIST —
    // an item of the car's setup.ini that is not here is not applied
    // (applySetupScreenAtSessionStart says which).
    void initItems(Suspension* const suspensions[4], Tyre* const tyres[4], BrakeSystem* brakes,
                   AntirollBar* const arbs[2], std::vector<Wing>* wings, Drivetrain* drivetrain = nullptr);

    // SetupManager::init's rest (0x140289290, after initItems): car.ini
    // (read through data.acd) with [RULES] → checkRules = true and
    // MIN_HEIGHT read; only when it is > 0 is it (read again) stored in
    // minimumHeight_m.
    void initRules(const ks::INIReader& carIni);
    // SetupManager::checkRules (acs.pdb): false from the ctor; the check
    // that uses it (SetupManager::step, waitTime, setupState) is not ported.
    bool checkRules = false;
    // SetupManager::minimumHeight_m: −1.0 from Car::Car (car_ctor, the
    // setupManager's fields); Car::getPhysicsState picks the ride height's
    // branch on it.
    float minimumHeight_m = -1.0f;

    // SetupManager::step (0x14028d090), from Car::stepComponents. The rules
    // check (checkRules, waitTime, minimumHeight_m) is not ported yet.
    void step();

    SetupItem* find(const std::string& name);
    std::vector<SetupItem>& items() { return items_; }

    std::string carName = "car"; // for the log line only

private:
    std::vector<SetupItem> items_;
};

} // namespace oac::physics
