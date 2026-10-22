// The setup round trip at session start (docs/functions/ksPhysicsAC.md, "The
// setup at session start"): SetupItem, the spinner SetupTab::addItem builds,
// the write back, SetupManager::step. Synthetic items; the expected values are
// the ones the original's log.txt printed for lotus_elise_sc
// (docs/research/03-car-at-rest.md), reproduced in float32.

#include "check.h"
#include "physics/setup.h"
#include "physics/setup_screen.h"

using namespace oac::physics;

int main() {
    // CAMBER_LF: STATIC_CAMBER=-0.7 → staticCamber = -(-0.7f · 0.017453f); the
    // item's multiplier -0.0017453292f, labelMultiplier 0.1f; setup.ini
    // MIN=-1.7 MAX=0.7 STEP=1, SHOW_CLICKS=0.
    {
        float staticCamber = -(-0.7f * 0.017453f);
        SetupItem item("CAMBER_LF", &staticCamber, "deg", true, -0.0017453292f, 0.1f);
        CHECK(item.newValue > -7.0f && item.newValue < -6.99f); // -6.9998827, not -7
        SetupItemDef def;
        def.connection = &item;
        def.minValue = static_cast<double>(-1.7f / 0.1f);
        def.maxValue = static_cast<double>(0.7f / 0.1f);
        def.step = 1.0;
        def.showClicksMode = ShowClicks::None;
        const SpinnerState s = makeSpinner(def);
        CHECK(s.minValue == -17 && s.maxValue == 7);
        CHECK(s.value == -6); // truncated
        writeBack(def, s.value);
        CHECK(item.newValue == -6.0f);

        SetupManager m;
        m.items().push_back(item);
        m.items().back().connectedFloat = &staticCamber;
        m.step();
        CHECK(staticCamber == -6.0f * -0.0017453292f); // 0.010472 in the log
    }

    // CAMBER_LR: -2.0° → -19.999664 → -19, clamped to (int)(-1.8f / 0.1f).
    {
        float staticCamber = -(-2.0f * 0.017453f);
        SetupItem item("CAMBER_LR", &staticCamber, "deg", true, -0.0017453292f, 0.1f);
        SetupItemDef def;
        def.connection = &item;
        def.minValue = static_cast<double>(-1.8f / 0.1f);
        def.maxValue = static_cast<double>(-0.1f / 0.1f);
        def.step = 1.0;
        const SpinnerState s = makeSpinner(def);
        CHECK(s.minValue == -18);
        CHECK(s.value == -18);
    }

    // SHOW_CLICKS=1 rounds with + 0.5 in double, toward zero after it.
    {
        float target = 7.0f;
        SetupItem item("X", &target, "", true, -1.0f, 1.0f); // newValue -7
        SetupItemDef def;
        def.connection = &item;
        def.minValue = -20.0;
        def.maxValue = 20.0;
        def.step = 2.0;
        def.showClicksMode = ShowClicks::Clicks;
        const SpinnerState s = makeSpinner(def);
        CHECK(s.minValue == -10 && s.maxValue == 10 && s.step == 1);
        CHECK(s.value == -3); // (int)(-3.5 + 0.5)
        writeBack(def, s.value);
        CHECK(item.newValue == -6.0f);
    }

    // SHOW_CLICKS=2: TOE_OUT with MIN=-50 MAX=50 STEP=5, toe 0.0003 m.
    {
        float toe = 0.0003f;
        SetupItem item("TOE_OUT_LR", &toe, "", true, 0.00001f, 1.0f);
        SetupItemDef def;
        def.connection = &item;
        def.minValue = -50.0;
        def.maxValue = 50.0;
        def.step = 5.0;
        def.showClicksMode = ShowClicks::Abs;
        const SpinnerState s = makeSpinner(def);
        CHECK(s.minValue == 0 && s.maxValue == 20);
        CHECK(s.value == 16); // last.ini's VALUE=16
        writeBack(def, s.value);
        CHECK(item.newValue == 30.0f);
    }

    // SetupManager::step: only attached items, and only when the value differs.
    {
        float a = 1.0f, b = 1.0f;
        SetupManager m;
        m.items().emplace_back("A", &a, "", false, 1.0f, 1.0f);
        m.items().emplace_back("B", &b, "", true, 1.0f, 1.0f);
        m.items()[0].newValue = 5.0f;
        m.items()[1].newValue = 5.0f;
        m.step();
        CHECK(a == 1.0f);
        CHECK(b == 5.0f);
    }

    // onValueChanged: called after the write, only when the write happens
    // (0x140288b20).
    {
        float a = 0.0f;
        int calls = 0;
        float seen = 0.0f;
        SetupManager m;
        m.items().emplace_back("TOE_OUT_LR", &a, "", true, 0.00001f, 1.0f);
        m.items()[0].newValue = 30.0f;
        m.items()[0].onValueChanged = [&](SetupItem* it) {
            ++calls;
            seen = *it->connectedFloat;
        };
        m.step(); // a write and a call, the callback seeing the new value
        CHECK(calls == 1 && seen == 30.0f * 0.00001f && a == seen);
        m.step(); // now equal: no write, no call
        CHECK(calls == 1);
    }

    return CHECK_RESULT();
}
