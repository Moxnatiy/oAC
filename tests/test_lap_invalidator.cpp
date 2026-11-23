// LapInvalidator::step (0x1402c0580): the tyres off valid track, the
// collision safe time (5000 ms from the Car ctor), the ctor's −1, and the
// penalty zone with allowedTyresOut.

#include "check.h"
#include "physics/lap_invalidator.h"

using namespace oac::physics;

int main() {
    SurfaceDef track, grass, sand;
    track.isValidTrack = true;
    sand.blackFlagTime = 2.0f;
    LapInvalidator l;
    CHECK(l.currentTyresOut() == -1); // Car::Car (0x14026c4c6)

    LapInvalidatorInputs in;
    in.physicsTime = 100000.0;
    in.surfaces = {&track, &grass, &sand, nullptr};
    l.step(in);
    CHECK(l.currentTyresOut() == 2 && !l.isInPenaltyZone() && !l.penaltyRequested());

    // Within 5000 ms of a car–car collision nothing counts.
    in.lastCollisionWithCarTime = in.physicsTime - 4999.0;
    l.step(in);
    CHECK(l.currentTyresOut() == 0);
    in.lastCollisionWithCarTime = in.physicsTime - 5000.0;
    l.step(in);
    CHECK(l.currentTyresOut() == 2);

    // allowedTyresOut −1 never enters the zone; 1 does, with a provider.
    in.allowedTyresOut = 1;
    in.hasControlsProvider = true;
    in.penaltyMode = PenaltyMode::CutDetection;
    in.speedMS = 20.0f; // 72 km/h > 35
    l.step(in);
    // CutDetection above 35 km/h with a black-flag surface: TimeTransponder::addCut.
    CHECK(l.isInPenaltyZone() && l.cutsRequested() == 1 && !l.penaltyRequested() && l.lastBlackFlagTime() == 2.0f);
    // Back on track: the zone is left.
    in.surfaces = {&track, &track, &track, &track};
    l.step(in);
    CHECK(!l.isInPenaltyZone() && l.currentTyresOut() == 0);
    return CHECK_RESULT();
}
