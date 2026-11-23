#pragma once

// KeyboardCarControl (acs.pdb, 0x120): the keyboard as the car's controls
// provider (docs/functions/ksPhysicsAC.md, "The keyboard provider").
// CarAvatar::initControls (0x1400d6f30) creates it for Documents'
// cfg/controls.ini [HEADER] INPUT_METHOD=KEYBOARD and hands it to
// Car::setControllerProvider. Each key goes through GetAsyncKeyState; here
// through `keyDown` (non-zero GetAsyncKeyState: down now, or pressed since
// the last call — the caller decides what its platform can give).
// Mouse steering (getMouseSteering, GetCursorPos / GetWindowRect): not
// ported — MOUSE_STEER is read, its branch is not.

#include "config/ini.h"
#include "physics/car_controls.h"

#include <functional>

namespace oac::physics {

class Car;
class AISpline;

// INIReader::getHex (0x140235a70): getString into a wstringstream; "" (a
// missing key) → −1; else `>> hex >> int` (a value with no hex number:
// the stream's failed extraction, 0).
int iniGetHex(const config::Ini& ini, const std::string& section, const std::string& key);

class KeyboardCarControl : public ICarControlsProvider {
public:
    using KeyDown = std::function<bool(int vk)>;

    // KeyboardCarControl::KeyboardCarControl (0x14010f0e0): the defaults
    // below, the car's autoClutch.useAutoOnStart and useAutoOnChange true,
    // validate, the track's best-lap spline, then readFromIni(controlsIni)
    // when the file was opened (null: not).
    KeyboardCarControl(Car& car, const AISpline& aiSpline, const config::Ini* controlsIni, KeyDown keyDown);

    // acquireControls (0x14010f2e0).
    void acquireControls(CarControls& controls, float dt, const CarControlsInput& in) override;
    // getAction (0x14010f820): the glance, headlight, camera and horn keys.
    bool getAction(DriverActions action) override;
    void sendFF(float, float, float) override {}              // body not read
    const char* getName() override { return "KEYBOARD"; }     // 0x14010fc40: string not read
    float getFFGlobalGain() override { return 0.0f; }         // body not read
    bool isDeviceConnected() override { return true; }       // body not read
    bool IsKeyboardControl() override { return true; }       // body not read

    // readFromIni (0x14010ff60): cfg/controls.ini's [KEYBOARD] and the
    // actions' [<NAME>] KEY.
    void readFromIni(const config::Ini& ini);
    // computeGasCoefficient (0x14010f6f0).
    float computeGasCoefficient(float dt);
    // getKeyboardSteering (0x14010faa0).
    float getKeyboardSteering(float dt, const CarControlsInput& in);
    // steeringMovement (0x140111360).
    float steeringMovement(float target, float dt);
    // stepSteer (0x140111650).
    float stepSteer(float dt);
    // getPointAtDistance (0x14010fc50); `index` the point reached.
    core::vec3f getPointAtDistance(float distance, int& index) const;
    // getCarPositionOnSpline (0x14010f8e0).
    core::vec3f getCarPositionOnSpline() const;

    // acs.pdb's fields, in order.
    float minSteering = 0.0f;                  // 0x18
    float steerSpeed = 1.1f;                   // 0x1c
    float steerOppositeDirectionFactor = 2.0f; // 0x20
    float steerGain = 0.18f;                   // 0x24
    float steerResetFactor = 1.5f;             // 0x28
    float lookAhead = 8.0f;                    // 0x2c
    float targetSpeed = 0.0f;                  // 0x30: not used yet
    float steerDecelerator = 1.0f;             // 0x34
    float speedDeceleringFactor = 1.0f;        // 0x38
    float turnDeceleringFactor = 0.0f;         // 0x3c
    float intGas = 0.0f;                       // 0x40
    float intSteer = 0.0f;                     // 0x44
    // 0x48 RaceEngineer eng: its getOptimalBrake and driven tyres (Car's).
    float gasPedalSpeed = 4.0f;                // 0x60
    float understeerSteerCorrection = 0.0f;    // 0x64: nothing writes it but the ctor
    int currentSplinePos = -1;                 // 0x68
    float oldSteer = 0.0f;                     // 0x6c
    bool validated = true;                     // 0x70: see the constructor
    bool mouseSteering = false;                // 0x71
    bool mouseAcceleratorBrake = false;        // 0x72
    float oldMouseValue = 0.0f;                // 0x74: not used yet
    float mouseSpeed = 1000.0f;                // 0x78: not used yet
    // 0x80 activeWindow, 0x88 mouseCoordinates: the mouse, not ported.
    int keyGas = 0, keyRight = 0, keyLeft = 0, keyBrake = 0;                // 0x90..0x9c
    int keyGearUp = 0, keyGearDown = 0;                                     // 0xa0, 0xa4
    int keyGlanceLeft = 0, keyGlanceRight = 0, keyGlanceBack = 0;           // 0xa8..0xb0
    int keyTurnOnHeadlights = 8, keyFlashHeadlights = 0, keyHorn = 9;       // 0xb4..0xbc
    int keyHandbrake = 0x78;                                                // 0xc0
    int keyBrakeBalanceUp = 0, keyBrakeBalanceDn = 0;                       // 0xc4, 0xc8
    int keyChangeCamera = 0;                                                // 0xcc
    int keyAbsUp = 0, keyAbsDn = 0, keyTcUp = 0, keyTcDn = 0;               // 0xd0..0xdc
    int keyTurboUp = 0, keyTurboDn = 0, keyKers = 0, keyDrs = 0;            // 0xe0..0xec
    int keyEngineBrakeUp = 0, keyEngineBrakeDn = 0;                         // 0xf0, 0xf4
    int keyMGUKDeliveryUp = 0, keyMGUKDeliveryDn = 0;                       // 0xf8, 0xfc
    int keyMGUKRecoveryUp = 0, keyMGUKRecoveryDn = 0, keyMGUHMode = 0;      // 0x100..0x108

private:
    // GetAsyncKeyState(vk) != 0 && keyboardEnabled — every key's test.
    bool key(int vk) const { return keyDown && keyDown(vk) && keyboardEnabled; }

    Car& car_;                 // 0x118
    const AISpline& aiSpline_; // 0x110: Track::aiSplineRecorder's best-lap spline
    KeyDown keyDown;
};

} // namespace oac::physics
