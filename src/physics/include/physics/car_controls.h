#pragma once

// The driver's inputs and who supplies them: CarControls (Car::controls,
// +0x140), CarControlsInput, DriverActions, VibrationDef and the
// ICarControlsProvider interface (acs.pdb layouts; docs/functions/
// ksPhysicsAC.md, "The controls").

namespace oac::physics {

// acs.pdb CarControls (0x34). Car::pollControls fills it through the
// provider each step; a locked car's gas, brake, steer, clutch are then
// overwritten by Car::step.
struct CarControls {
    bool gearUp = false;              // 0x0: the paddles, edge-triggered by GearChanger
    bool gearDn = false;              // 0x1
    bool drs = false;                 // 0x2: not used yet (DRS not ported)
    bool kers = false;                // 0x3: not used yet (KERS not ported)
    bool brakeBalanceUp = false;      // 0x4: not used yet
    bool brakeBalanceDn = false;      // 0x5: not used yet
    int requestedGearIndex = -1;      // 0x8: an H shifter's gate, −1 none
    bool isShifterSupported = false;  // 0xc: not used yet
    float handBrake = 0;              // 0x10
    bool absUp = false, absDn = false;                     // 0x14, 0x15: not used yet
    bool tcUp = false, tcDn = false;                       // 0x16, 0x17: not used yet
    bool turboUp = false, turboDn = false;                 // 0x18, 0x19: not used yet
    bool engineBrakeUp = false, engineBrakeDn = false;     // 0x1a, 0x1b: not used yet
    bool MGUKDeliveryUp = false, MGUKDeliveryDn = false;   // 0x1c, 0x1d: not used yet
    bool MGUKRecoveryUp = false, MGUKRecoveryDn = false;   // 0x1e, 0x1f: not used yet
    bool MGUHMode = false;            // 0x20: not used yet
    float gas = 0;                    // 0x24
    float brake = 0;                  // 0x28
    float steer = 0;                  // 0x2c: −1..1, · steerLock = degrees of wheel
    float clutch = 0;                 // 0x30: 1 engaged
};

// acs.pdb CarControlsInput (8): what Car::pollControls (0x140274e70) hands
// the provider — Car::steerLock and Car::getSpeed (m/s).
struct CarControlsInput {
    float steerLock = 0;
    float speed = 0;
};

// acs.pdb DriverActions (values from the enum).
enum class DriverActions {
    LookingLeft = 0,
    LookingRight = 1,
    Deprecated2 = 2,
    Deprecated1 = 3,
    HeadlightsSwitch = 4,
    ChangingCamera = 5,
    Horn = 6,
    ShiftingUp = 7,
    ShiftingDown = 8,
    LookingBack = 9,
    HeadlightsFlash = 10,
    TcUp = 11,
    TcDown = 12,
    AbsUp = 13,
    AbsDown = 14,
    TurboUp = 15,
    TurboDown = 16,
    BrakeBiasUp = 17,
    BrakeBiasDown = 18,
    DRS = 19,
    KERS = 20,
    EngineBrakeUp = 21,
    EngineBrakeDown = 22,
    MGUKDeliveryUp = 23,
    MGUKDeliveryDown = 24,
    MGUKRecoveryUp = 25,
};

// What Car::pollControls hands ICarControlsProvider::setVibrations (vtable
// +0x48): five floats (0x14 bytes on the stack, 0x140274e70). Which
// field is which, and VibrationDef's names: not read — the computation is
// not ported (no ported provider uses it).
struct VibrationDef {
    float v[5] = {0, 0, 0, 0, 0};
};

// acs.pdb ICarControlsProvider (0x18): the fields and the virtual slots.
class ICarControlsProvider {
public:
    virtual ~ICarControlsProvider() = default;                                         // +0x0
    virtual void acquireControls(CarControls& controls, float dt, const CarControlsInput& in) = 0; // +0x8
    virtual bool getAction(DriverActions action) = 0;                                  // +0x10
    virtual void sendFF(float, float, float) = 0;                                      // +0x18
    virtual const char* getName() = 0;                                                 // +0x20
    virtual float getFFGlobalGain() = 0;                                               // +0x28
    virtual bool isDeviceConnected() = 0;                                              // +0x30
    virtual void onAutoShifterChanged(bool) {}                                         // +0x38: body not read
    virtual bool IsKeyboardControl() { return false; }                                 // +0x40: body not read
    virtual void setVibrations(const VibrationDef&) {}                                 // +0x48: body not read
    virtual void setEngineRPM(float, float, float) {}                                  // +0x50: body not read
    virtual bool shouldDelete() { return true; }                                       // +0x58: body not read

    // The base's constructor as inlined in KeyboardCarControl's
    // (0x14010f103..0x14010f116): 0x8 = 1, 0xc = 0, 0x10 = 0, 0x11 and
    // 0x12 = 0, 0x13 = 1.
    bool ffEnabled = true;           // 0x8: not used yet
    float ffFilter = 0;              // 0xc: not used yet
    bool suppressPenalties = false;  // 0x10: LapInvalidator reads it
    bool isAutoclutchNeeded = false; // 0x11: not used yet
    bool useFakeUndersteerFF = false;// 0x12: not used yet
    bool keyboardEnabled = true;     // 0x13: gates every key the keyboard provider reads
};

} // namespace oac::physics
