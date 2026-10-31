#include "physics/speed_limiter.h"

namespace oac::physics {

// SpeedLimiter::step (0x1402bb910).
void SpeedLimiter::step(const SpeedLimiterInputs& in, float& engineOverride, float& brakeOverride) {
    // Both flags cleared (0x1402bb936), then shoudLimit = any tyre's
    // surfaceDef->isPitlane (SurfaceDef +0xb0), tyres in order, a missing
    // surface skipped.
    shoudLimit_ = false;
    isLimiting_ = false;
    for (const SurfaceDef* s : in.surfaces)
        if (s) shoudLimit_ = shoudLimit_ || s->isPitlane;
    if (!shoudLimit_) return;
    // km/h = getSpeed · 3.6f (0x1404acd78). Above 80.0f (0x1404b3724): the
    // engine's electronicOverride (Car +0x5e8) = 0, isLimiting. Above 81.0f
    // (0x1404fef00): the brakes' electronicOverride (Car +0x2ca8) =
    // getOptimalBrake.
    const float kmh = in.speedMS * 3.6f;
    if (kmh > 80.0f) {
        engineOverride = 0.0f;
        isLimiting_ = true;
    }
    if (kmh > 81.0f && in.optimalBrake) brakeOverride = in.optimalBrake();
}

} // namespace oac::physics
