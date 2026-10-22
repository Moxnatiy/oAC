// TyreThermalModel (docs/functions/ksPhysicsAC.md, "TyreThermalModel"): the
// 3 × 12 patch grid buildTyre connects (0x1402ad300), reset and getIMO at the
// ambient temperature (0x1402ae1c0, 0x1402addb0), and one step with a car
// where the road temperature heats the contact element only
// (addThermalInput 0x1402ad090, step 0x1402ae340).

#include "check.h"
#include "physics/core.h"
#include "physics/tyre_thermal.h"

using namespace oac::physics;

int main() {
    PhysicsCore core;
    PhysicsEngine physics(core);
    physics.ambientTemperature = 26.0f;
    physics.roadTemperature = 32.0f;
    const float speed = 0.0f;
    TyreThermalModel m;
    m.init(12, 3, &physics, &speed);
    CHECK(m.patches.size() == 36);
    // Stripes 0 and 2: the ring (element before and after) and the middle
    // stripe; stripe 1: both outer stripes too.
    for (int e = 0; e < 12; ++e) {
        CHECK(m.getPatchAt(0, e).connections.size() == 3);
        CHECK(m.getPatchAt(1, e).connections.size() == 4);
        CHECK(m.getPatchAt(2, e).connections.size() == 3);
    }
    // Patch (0,0)'s connections in buildTyre's order: (1,0) from stripe 1's
    // pass is appended later, so first the ring's closing link from
    // element 11, then element 1, then stripe 1.
    {
        const auto& c = m.getPatchAt(0, 0).connections;
        CHECK(c[0] == 11 && c[1] == 1 && c[2] == 12);
    }
    m.reset();
    float imo[3];
    m.getIMO(imo);
    // 12 × 26 · 0.083333336f rounds back to 26.
    CHECK(imo[0] == 26.0f && imo[1] == 26.0f && imo[2] == 26.0f);
    CHECK(m.coreTemp == 26.0f);

    // No slip, no rolling: only the road's 32 °C goes into element 0 (phase 0)
    // of each stripe, and only element 0 and its neighbours move.
    m.addThermalInput(0.0f, 0.0f, 0.0f);
    CHECK(m.getPatchAt(0, 0).inputT == 32.0f);
    CHECK(m.getPatchAt(1, 0).inputT == 32.0f);
    CHECK(m.getPatchAt(2, 0).inputT == 32.0f);
    m.step(0.003f, 0.0f, 0.0f);
    CHECK(m.getPatchAt(0, 0).inputT == 0.0f);
    CHECK(m.getPatchAt(0, 0).T > 26.0f);
    CHECK(m.getPatchAt(1, 6).T == 26.0f);
    CHECK(m.coreTemp > 26.0f);
    return 0;
}
