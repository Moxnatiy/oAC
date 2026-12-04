// ksGame's input objects (src/ksgame): KeyboardManager's dispatch order and
// focus, X360Joypad's scaling and button mask on a synthetic XInput state.

#include "check.h"

#include "ksgame/joypad.h"
#include "ksgame/keyboard_manager.h"

#include <cstring>
#include <string>

using namespace oac;

namespace {
std::string g_log;

struct Listener : ksgame::IKeyEventListener {
    char id;
    ksgame::KeyboardManager* km = nullptr;
    Listener* spawn = nullptr; // added to the manager on the first key
    explicit Listener(char c) : id(c) {}
    void onKeyDown(const ksgame::OnKeyEvent& e) override {
        g_log += std::string("d") + id + std::to_string(e.keyCode);
        if (spawn && km) {
            km->addGodListener(spawn);
            spawn = nullptr;
        }
    }
    void onKeyChar(unsigned int key) override { g_log += std::string("c") + id + std::to_string(key); }
};

ksgame::XInputState g_pad;
void fakeGetState(unsigned int, ksgame::XInputState* s) { *s = g_pad; }
std::uint16_t g_motors[2];
void fakeSetState(unsigned int, std::uint16_t l, std::uint16_t r) {
    g_motors[0] = l;
    g_motors[1] = r;
}

bool bitsEqual(float a, float b) { return std::memcmp(&a, &b, sizeof a) == 0; }
} // namespace

int main() {
    // The focus first, then the listeners in order; one added during the
    // dispatch waits for the next event; the focus that is also a listener
    // hears it twice.
    {
        ksgame::KeyboardManager km;
        Listener a('A'), b('B'), c('C');
        a.km = &km;
        a.spawn = &c;
        km.addGodListener(&a);
        km.addGodListener(&b);
        km.getFocus(&b);
        g_log.clear();
        km.onKeyDownEvent({27});
        CHECK(g_log == "dB27dA27dB27");
        g_log.clear();
        km.onKeyPressEvent({65});
        CHECK(g_log == "cB65cA65cB65cC65");
        km.releaseFocus(&a); // not the focus: kept
        CHECK(km.focusListener == &b);
        km.releaseFocus(&b);
        CHECK(km.focusListener == nullptr);
    }

    // No XInput: acquire leaves the zeroed state.
    {
        ksgame::JoypadManager jm;
        ksgame::Joypad* p = jm.getJoypad();
        p->acquire();
        CHECK(p->getButtonMask() == 0);
        CHECK(p->getLeftTrigger() == 0.0f);
    }

    // With a pad: the scales, the mask by the table's bits.
    {
        ksgame::xinputGetState = fakeGetState;
        ksgame::xinputSetState = fakeSetState;
        g_pad = {};
        g_pad.sThumbLX = 32767;
        g_pad.sThumbLY = -32768;
        g_pad.sThumbRX = 1;
        g_pad.bLeftTrigger = 255;
        g_pad.bRightTrigger = 128;
        g_pad.wButtons = 0x1000 | 0x0001 | 0x0020; // A, Up, Back
        ksgame::X360Joypad pad;
        pad.acquire();
        const core::vec2f l = pad.getLeftStick();
        CHECK(bitsEqual(l.x, 32767.0f * 3.05185095e-05f));
        CHECK(bitsEqual(l.y, -32768.0f * 3.05185095e-05f));
        CHECK(bitsEqual(pad.getRightStick().x, 3.05185095e-05f));
        CHECK(bitsEqual(pad.getLeftTrigger(), 255.0f * 0.00392156886f));
        CHECK(bitsEqual(pad.getRightTrigger(), 128.0f * 0.00392156886f));
        CHECK(pad.getButtonMask() == ((1u << 5) | (1u << 3) | (1u << 14)));
        pad.setVibrations(1.0f, 0.5f);
        CHECK(g_motors[0] == 65535 && g_motors[1] == 32767);
        ksgame::xinputGetState = nullptr;
        ksgame::xinputSetState = nullptr;
    }
    return CHECK_RESULT();
}
