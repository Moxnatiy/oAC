// TractionControl (docs/functions/ksPhysicsAC.md, "TractionControl"): init
// from an electronics.ini, and step's cut — below the minimum speed nothing,
// a check every 1/RATE_HZ s, and the cut held between checks while in action.

#include "check.h"
#include "config/ini.h"
#include "physics/traction_control.h"

#include <optional>

using namespace oac;
using namespace oac::physics;

int main() {
    const auto ini = config::Ini::parse("[TRACTION_CONTROL]\nSLIP_RATIO_LIMIT=0.10\nPRESENT=1\nACTIVE=1\nRATE_HZ=100\n"
                                        "MIN_SPEED_KMH=36\n",
                                        "electronics.ini");
    const CurveReader none = [](const std::string&) -> std::optional<config::Curve> { return std::nullopt; };
    TractionControl tc;
    tc.init(&ini, none);
    CHECK(tc.isPresent && tc.isActive && tc.slipRatioLimit == 0.10f && tc.frequency == 0.01f);
    CHECK(tc.minSpeedMS == 36.0f * 0.2777778f);

    TractionControlInputs in;
    in.driven[2] = in.driven[3] = true;
    in.slipRatio[3] = 0.3f;
    // Below 10 m/s: no cut.
    in.velocity = {5, 0, 0};
    in.speed = 5;
    float override = 1.0f;
    tc.step(0.003f, in, override);
    CHECK(override == 1.0f && !tc.isInAction);
    // Above: no check until 0.01 s have gathered, then the cut.
    in.velocity = {20, 0, 0};
    in.speed = 20;
    for (int k = 0; k < 3; ++k) {
        tc.step(0.003f, in, override);
        CHECK(override == 1.0f);
    }
    tc.step(0.003f, in, override);
    CHECK(override == 0.0f && tc.isInAction);
    // Between checks the cut is held while in action.
    override = 1.0f;
    tc.step(0.003f, in, override);
    CHECK(override == 0.0f);
    // An undriven tyre's slip does not count.
    TractionControl tc2;
    tc2.init(&ini, none);
    TractionControlInputs front;
    front.driven[2] = front.driven[3] = true;
    front.slipRatio[0] = 0.5f;
    front.velocity = {20, 0, 0};
    front.speed = 20;
    float o2 = 1.0f;
    for (int k = 0; k < 4; ++k) tc2.step(0.003f, front, o2);
    CHECK(o2 == 1.0f);
    return CHECK_RESULT();
}
