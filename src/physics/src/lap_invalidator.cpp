#include "physics/lap_invalidator.h"

namespace oac::physics {

// LapInvalidator::step (0x1402c0580).
void LapInvalidator::step(const LapInvalidatorInputs& in) {
    penaltyRequested_ = false;
    cutsRequested_ = 0;
    // Within collisionSafeTime of the last car–car collision nothing counts
    // (COMISD + JNC, 0x1402c05a8: unordered counts as "within").
    if (!(in.physicsTime - in.lastCollisionWithCarTime >= collisionSafeTime_)) {
        currentTyresOut_ = 0;
        return;
    }
    // Every tyre on a surface that is not valid track; the largest
    // blackFlagTime among them (from 0, 0x1402c05e8..0x1402c061b).
    int out = 0;
    float blackFlag = 0.0f;
    for (const SurfaceDef* s : in.surfaces) {
        if (!s || s->isValidTrack) continue;
        ++out;
        if (blackFlag < s->blackFlagTime) blackFlag = s->blackFlagTime;
    }
    // CutGas: lastBlackFlagTime cleared while no penalty time is pending;
    // CutDetection: while no tyre is on a black-flag surface. Then a larger
    // black-flag time leaves the zone (0x1402c061d..0x1402c064e). Other modes
    // skip both.
    if (in.penaltyMode == PenaltyMode::CutGas || in.penaltyMode == PenaltyMode::CutDetection) {
        const bool clear = in.penaltyMode == PenaltyMode::CutGas ? in.penaltyTime == 0.0 : blackFlag == 0.0f;
        if (clear) lastBlackFlagTime_ = 0.0f;
        if (lastBlackFlagTime_ < blackFlag) {
            lastBlackFlagTime_ = blackFlag;
            isInPenaltyZone_ = false;
        }
    }
    if (!isInPenaltyZone_) {
        // More tyres out than allowed (allowedTyresOut −1: never), the
        // provider not suppressing penalties (0x1402c0656..0x1402c06a5).
        if (in.hasControlsProvider && !in.suppressPenalties && in.allowedTyresOut < out && in.allowedTyresOut != -1) {
            onEnterPenaltyZone(in, out, blackFlag);
            isInPenaltyZone_ = true;
        }
    } else if (out == 0) {
        isInPenaltyZone_ = false;
    } else if (in.penaltyMode == PenaltyMode::CutGas) {
        // Below 35 km/h (speed · 3.6f, 0x1404acd78; 35.0f, 0x1404b3b88):
        // Car::clearPenalty — not ported.
        if (in.speedMS * 3.6f < 35.0f) penaltyRequested_ = true;
    }
    currentTyresOut_ = out;
}

// LapInvalidator::onEnterPenaltyZone (0x1402c03d0): what each mode asks for.
// CutGas: with blackFlagTime > 0 and above 35 km/h, Car::addPenalty(time)
// — not ported, reported. InvalidateLap: TimeTransponder::addCut (the call
// at 0x1402c0475). RecoverTime (once per zone): with PerformanceMeter data,
// Car::addPenalty(5.0) and penaltyPerfTarget = the current split's t + 5.0
// — not ported, reported. CutDetection: with blackFlagTime > 0 and above
// 35 km/h (speed · 3.6f > 35.0f, 0x40666666, 0x420c0000), addCut.
void LapInvalidator::onEnterPenaltyZone(const LapInvalidatorInputs& in, int, float blackFlagTime) {
    const bool fast = in.speedMS * 3.6f > 35.0f;
    switch (in.penaltyMode) {
    case PenaltyMode::CutGas: penaltyRequested_ = 0.0f < blackFlagTime && fast; break;
    case PenaltyMode::CutDetection:
        if (0.0f < blackFlagTime && fast) ++cutsRequested_;
        break;
    case PenaltyMode::InvalidateLap: ++cutsRequested_; break;
    case PenaltyMode::RecoverTime: penaltyRequested_ = true; break;
    case PenaltyMode::Nothing: break;
    }
}

} // namespace oac::physics
