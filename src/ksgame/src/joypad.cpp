#include "ksgame/joypad.h"

#include <cmath>

namespace oac::ksgame {

const X360Joypad::ButtonMapping X360Joypad::buttonMappings[14] = {
    // acs.exe 0x14151d1b0 (.data), in its order.
    {0x0200, JoypadButton::RightShoulder}, {0x0100, JoypadButton::LeftShoulder},
    {0x1000, JoypadButton::A},             {0x2000, JoypadButton::B},
    {0x4000, JoypadButton::X},             {0x8000, JoypadButton::Y},
    {0x0004, JoypadButton::Left},          {0x0008, JoypadButton::Right},
    {0x0001, JoypadButton::Up},            {0x0002, JoypadButton::Down},
    {0x0040, JoypadButton::LeftThumb},     {0x0080, JoypadButton::RightThumb},
    {0x0010, JoypadButton::Start},         {0x0020, JoypadButton::Back},
};

namespace {
// 3.05185095e-05f (0x38000100, acs.exe 0x1404a6860).
constexpr float kThumbScale = 3.05185095e-05f;
// 0.00392156886f (0x3b808081, acs.exe 0x1404abae4).
constexpr float kTriggerScale = 0.00392156886f;
// 65535.0f (0x477fff00, acs.exe 0x1404f1198).
constexpr float kMotorScale = 65535.0f;

// CVTTSS2SI to 64 bits: truncation; NaN or out of range → INT64_MIN.
std::int64_t cvttss2si64(float x) {
    if (!(x >= -9223372036854775808.0f && x < 9223372036854775808.0f)) return INT64_MIN;
    return static_cast<std::int64_t>(x);
}
} // namespace

void X360Joypad::acquire() {
    state = {};
    if (xinputGetState) xinputGetState(0, &state);
}

core::vec2f X360Joypad::getLeftStick() {
    return {static_cast<float>(static_cast<int>(state.sThumbLX)) * kThumbScale,
            static_cast<float>(static_cast<int>(state.sThumbLY)) * kThumbScale};
}

core::vec2f X360Joypad::getRightStick() {
    return {static_cast<float>(static_cast<int>(state.sThumbRX)) * kThumbScale,
            static_cast<float>(static_cast<int>(state.sThumbRY)) * kThumbScale};
}

float X360Joypad::getLeftTrigger() { return static_cast<float>(static_cast<int>(state.bLeftTrigger)) * kTriggerScale; }

float X360Joypad::getRightTrigger() { return static_cast<float>(static_cast<int>(state.bRightTrigger)) * kTriggerScale; }

unsigned int X360Joypad::getButtonMask() {
    unsigned int mask = 0;
    for (const ButtonMapping& m : buttonMappings) {
        if ((m.bit & state.wButtons) != 0) mask |= 1u << (static_cast<unsigned int>(m.button) & 0x1f);
    }
    return mask;
}

void X360Joypad::setVibrations(float left, float right) {
    const auto l = static_cast<std::uint16_t>(cvttss2si64(left * kMotorScale));
    const auto r = static_cast<std::uint16_t>(cvttss2si64(right * kMotorScale));
    if (xinputSetState) xinputSetState(0, l, r);
}

} // namespace oac::ksgame
