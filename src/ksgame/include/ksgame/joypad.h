#pragma once

// JoypadManager.obj (ksGame): Game::Game's JoypadManager and its one pad, an
// XInput controller (docs/functions/ksGame.md "JoypadManager"). Layouts
// from acs.pdb.

#include "core/math.h"

#include <cstdint>
#include <memory>

namespace oac::ksgame {

// JoypadButton (acs.pdb enum): the bit index getButtonMask sets.
enum class JoypadButton : unsigned int {
    None = 0, Left, Right, Up, Down, A, B, X, Y, LeftShoulder, RightShoulder,
    LeftThumb, RightThumb, Start, Back, LeftTrigger, RightTrigger,
};

// Joypad (0x8): the interface, vtable +0x0 acquire … +0x30 setVibrations.
// The virtual destructor is ours (the original's has none: the pad is
// deleted through Joypad*, its destructor trivial).
class Joypad {
public:
    virtual ~Joypad() = default;
    virtual void acquire() = 0;
    virtual core::vec2f getLeftStick() = 0;
    virtual core::vec2f getRightStick() = 0;
    virtual float getLeftTrigger() = 0;
    virtual float getRightTrigger() = 0;
    virtual unsigned int getButtonMask() = 0;
    virtual void setVibrations(float left, float right) = 0;
};

// _XINPUT_STATE (0x10): dwPacketNumber, then XINPUT_GAMEPAD.
struct XInputState {
    std::uint32_t dwPacketNumber = 0; // 0x0
    std::uint16_t wButtons = 0;       // 0x4
    std::uint8_t bLeftTrigger = 0;    // 0x6
    std::uint8_t bRightTrigger = 0;   // 0x7
    std::int16_t sThumbLX = 0;        // 0x8
    std::int16_t sThumbLY = 0;        // 0xa
    std::int16_t sThumbRX = 0;        // 0xc
    std::int16_t sThumbRY = 0;        // 0xe
};

// XInputGetState(0, &state) / XInputSetState(0, &vibration) — xinput's,
// imported by acs.exe. Ours: the platform's stand-ins, null on a platform
// without XInput (then the state stays as acquire zeroed it: no pad).
using XInputGetStateFn = void (*)(unsigned int user, XInputState* state);
using XInputSetStateFn = void (*)(unsigned int user, std::uint16_t leftMotor, std::uint16_t rightMotor);
inline XInputGetStateFn xinputGetState = nullptr;
inline XInputSetStateFn xinputSetState = nullptr;

// X360Joypad (0x18): Joypad, state (0x8).
class X360Joypad : public Joypad {
public:
    // acquire (0x140243ff0): the state zeroed, XInputGetState(0, &state).
    void acquire() override;
    // getLeftStick / getRightStick (0x140244050 / 0x1402440b0): each thumb
    // (MOVSX, CVTDQ2PS) · 3.05185095e-05f (0x38000100, 0x1404a6860).
    core::vec2f getLeftStick() override;
    core::vec2f getRightStick() override;
    // getLeftTrigger / getRightTrigger (0x140244090 / 0x1402440f0): the byte
    // (MOVZX, CVTDQ2PS) · 0.00392156886f (0x3b808081, 0x1404abae4).
    float getLeftTrigger() override;
    float getRightTrigger() override;
    // getButtonMask (0x140244010): over buttonMappings, each XInput bit set
    // in wButtons sets 1 << (button & 31).
    unsigned int getButtonMask() override;
    // setVibrations(l, r) (0x140244110): each · 65535.0f (0x477fff00,
    // 0x1404f1198), CVTTSS2SI to 64 bits, the low 16 as the motor speed;
    // XInputSetState(0, …).
    void setVibrations(float left, float right) override;

    // buttonMappings (0x14151d1b0, .data, 14 pairs): XInput's bit, the
    // button.
    struct ButtonMapping {
        unsigned int bit;
        JoypadButton button;
    };
    static const ButtonMapping buttonMappings[14];

    XInputState state; // 0x8
};

// JoypadManager (0x8): joypad. JoypadManager() (0x140243fa0): a new
// X360Joypad. ~JoypadManager (0x140241ea0): the pad deleted. getJoypad:
// in acs.pdb, inlined at its callers.
class JoypadManager {
public:
    JoypadManager() : joypad(std::make_unique<X360Joypad>()) {}
    Joypad* getJoypad() { return joypad.get(); }

    std::unique_ptr<Joypad> joypad; // 0x0
};

} // namespace oac::ksgame
