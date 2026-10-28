// ABS (ABS::init 0x14028ec50, ABS::step 0x14028f610) on synthetic
// electronics.ini text: the sections, the rate, the 20 km/h gate, the three
// channel layouts.

#include "check.h"
#include "physics/abs.h"

#include <optional>

using namespace oac;
using namespace oac::physics;

int main() {
    const CurveReader noCurves = [](const std::string&) -> std::optional<config::Curve> { return std::nullopt; };
    const float fast = 30.0f / 3.6f, slow = 10.0f / 3.6f;
    {
        // [ABS]: version 1, four channels (the ctor's), 1 / RATE_HZ.
        ABS a;
        const auto ini = config::Ini::parse("[ABS]\nSLIP_RATIO_LIMIT=0.15\nPRESENT=1\nACTIVE=1\nRATE_HZ=100\n", "e.ini");
        a.init(&ini, noCurves);
        CHECK(a.isPresent && a.isActive && a.channels == 4 && a.slipRatioLimit == 0.15f && a.frequency == 1.0f / 100.0f);
        const float sr[4] = {-0.2f, -0.1f, -0.15f, 0.0f};
        float o[4] = {1, 1, 1, 1};
        a.step(0.003f, fast, sr, o); // 0.003 < 0.01: no check yet
        CHECK(o[0] == 1.0f);
        for (int k = 0; k < 3; ++k) a.step(0.003f, fast, sr, o);
        // Per wheel: only below −limit (−0.15 itself is not).
        CHECK(o[0] == 0.0f && o[1] == 1.0f && o[2] == 1.0f && o[3] == 1.0f);
        CHECK(ABS::isInAction(o));
        for (int k = 0; k < 4; ++k) a.step(0.003f, slow, sr, o); // below 20 km/h: released
        CHECK(o[0] == 1.0f && !ABS::isInAction(o));
    }
    {
        // [ABS_V2] CHANNELS=2: per axle; CHANNELS=1: all four together.
        ABS a;
        const auto ini = config::Ini::parse("[ABS_V2]\nSLIP_RATIO_LIMIT=0.1\nPRESENT=1\nACTIVE=1\nCHANNELS=2\n", "e.ini");
        a.init(&ini, noCurves);
        CHECK(a.channels == 2 && a.frequency == 0.05f);
        const float sr[4] = {0.0f, -0.2f, 0.0f, 0.0f};
        float o[4] = {1, 1, 1, 1};
        for (int k = 0; k < 17; ++k) a.step(0.003f, fast, sr, o);
        CHECK(o[0] == 0.0f && o[1] == 0.0f && o[2] == 1.0f && o[3] == 1.0f);
        a.channels = 1;
        for (int k = 0; k < 17; ++k) a.step(0.003f, fast, sr, o);
        CHECK(o[0] == 0.0f && o[1] == 0.0f && o[2] == 0.0f && o[3] == 0.0f);
    }
    {
        // Not present: active is cleared on the first check, all released.
        ABS a;
        const auto ini = config::Ini::parse("[ABS]\nSLIP_RATIO_LIMIT=0.1\nPRESENT=0\nACTIVE=1\n", "e.ini");
        a.init(&ini, noCurves);
        const float sr[4] = {-1, -1, -1, -1};
        float o[4] = {0, 0, 0, 0};
        for (int k = 0; k < 17; ++k) a.step(0.003f, fast, sr, o);
        CHECK(!a.isActive && o[0] == 1.0f && o[3] == 1.0f);
    }
    return CHECK_RESULT();
}
