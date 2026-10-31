// SpeedLimiter::step (0x1402bb910): the pit-lane surface, the 80 and 81 km/h
// thresholds (0x1404b3724, 0x1404fef00), speed · 3.6f.

#include "check.h"
#include "physics/speed_limiter.h"

using namespace oac::physics;

int main() {
    SurfaceDef road, pit;
    pit.isPitlane = true;
    SpeedLimiter l;
    float engine = 1.0f, brake = 1.0f;
    auto run = [&](const SurfaceDef* s2, float kmh) {
        engine = 1.0f;
        brake = 1.0f;
        SpeedLimiterInputs in;
        in.surfaces = {&road, nullptr, s2, &road};
        in.speedMS = kmh / 3.6f;
        in.optimalBrake = [] { return 0.25f; };
        l.step(in, engine, brake);
    };
    // Off the pit lane nothing happens at any speed.
    run(&road, 200.0f);
    CHECK(!l.shouldLimit() && !l.isLimiting() && engine == 1.0f && brake == 1.0f);
    // One tyre on the pit lane, below 80: flagged, not limiting.
    run(&pit, 79.0f);
    CHECK(l.shouldLimit() && !l.isLimiting() && engine == 1.0f && brake == 1.0f);
    // 80.5: the engine cut only.
    run(&pit, 80.5f);
    CHECK(l.isLimiting() && engine == 0.0f && brake == 1.0f);
    // 90: the engine cut and the optimal brake.
    run(&pit, 90.0f);
    CHECK(l.isLimiting() && engine == 0.0f && brake == 0.25f);
    return CHECK_RESULT();
}
