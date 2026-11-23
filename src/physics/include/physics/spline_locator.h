#pragma once

// SplineLocator (acs.pdb struct, 0x30; Car +0x3e38) — where the car is on the
// track's best-lap spline — and SplineLocatorData (0x28; Car +0x3ad0), what
// Car::postStep publishes of it (docs/functions/ksPhysicsAC.md, "The spline
// locator"). Car::getPhysicsState copies SplineLocatorData::npos into the
// physics state's normalizedSplinePosition (the graphics page's
// normalizedCarPosition).

#include "core/math.h"
#include "core/spline.h"
#include "physics/ai_spline.h"

#include <cstdint>
#include <vector>

namespace oac::physics {

// SplineLocatorData (0x28). Car::Car zeroes every field.
struct SplineLocatorData {
    float npos = 0.0f;                     // 0x0
    std::uint32_t currentIndex = 0;        // 0x4
    float lateralOffset = 0.0f;            // 0x8
    float splineLength = 0.0f;             // 0xc
    float sides[2] = {0.0f, 0.0f};         // 0x10
    float sidesFromIL[2] = {0.0f, 0.0f};   // 0x18
    float sideVelocity = 0.0f;             // 0x20
    bool isOutsideTrackLimits = false;     // 0x24
};

class SplineLocator {
public:
    // init(car) (0x1402ab2a0, from Car::Car at 0x14026d33a): currentIndex
    // −1, normalizedPos −1, offset 0, the track's best-lap spline.
    void init(const AISpline* bestLapSpline);
    // step(dt) (0x1402ab5c0, Car::stepComponents' call at 0x140276737):
    // the body's position located (with the starting bounds while
    // normalizedPos < 0 and there are bounds), the signed offset, and
    // isOutsideLimits against the payload's sides with carHalfWidth · 2.
    void step(const core::vec3f& bodyPosition, const std::vector<core::SplineIndexBound>& startingBounds,
              float carHalfWidth);
    // reset (0x1402ab520, Car::forcePosition's call at 0x14027000c).
    void reset() {
        normalizedPos = -1.0f;
        currentIndex = -1;
    }
    // resetToClosestPoint (0x1402ab530, Car::resetSplineLocator 0x140275960).
    void resetToClosestPoint(const core::vec3f& bodyPosition);
    // getSides(out, npos) (0x1402ab130): the distances to the track's two
    // edges at npos from the body's position (kml-side notes).
    void getSides(float out[2], float npos, const core::vec3f& bodyPosition) const;

    // locateOnSpline (0x1402ab2f0) and locateOnSplineWithBounds (0x1402ab400).
    static float locateOnSpline(const AISpline& spline, const core::vec3f& p, int& index);
    static float locateOnSplineWithBounds(const AISpline& spline, const core::vec3f& p,
                                          const std::vector<core::SplineIndexBound>& bounds, int& index);

    const AISpline* currentSpline = nullptr; // 0x0
    int currentIndex = -1;                   // 0x10
    float normalizedPos = -1.0f;             // 0x20
    float offset = 0.0f;                     // 0x24
    bool isOutsideLimits = false;            // 0x28
};

} // namespace oac::physics
