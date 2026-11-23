// InterpolatingSpline::worldToSpline (0x1401f3bf0), getSignedDistanceFrom
// Spline (0x1401f2df0), the nearest-point searches (0x1401ed900,
// 0x1401eda10) and SplineLocator (step 0x1402ab5c0, locateOnSpline
// 0x1402ab2f0) on a synthetic closed spline: a circle of radius 100 m
// in the x–z plane, 64 points, counter-clockwise seen from above.

#include "check.h"
#include "core/spline.h"
#include "physics/spline_locator.h"

#include <cmath>

using namespace oac;

int main() {
    physics::AISpline ai;
    constexpr int n = 64;
    for (int i = 0; i < n; ++i) {
        const float a = static_cast<float>(i) * (6.28318548f / n);
        ai.spline.addPoint({100.0f * std::cos(a), 0.0f, 100.0f * std::sin(a)}, i);
        physics::AISplinePayload p;
        p.sides[0] = 5.0f;
        p.sides[1] = 5.0f;
        ai.payloads.push_back(p);
    }
    ai.spline.computeSplineLength();
    CHECK(ai.spline.isClosed());
    const core::InterpolatingSpline& s = ai.spline;

    // The nearest point: the point itself, and (x, z) slightly outside it.
    CHECK(s.closestPointIndex({0.0f, 0.0f, 100.0f}, nullptr) == 16);
    CHECK(s.closestPointIndex({-101.0f, 0.0f, 1.0f}, nullptr) == 32);
    // A point that is not finite → 0.
    CHECK(s.Spline::closestPointIndex({NAN, 0.0f, 0.0f}, nullptr) == 0);
    // Bounds keep the search to [40, 50]: the nearest of those to point 16.
    const std::vector<core::SplineIndexBound> bounds{{40, 50}};
    CHECK(s.closestPointIndexWithBounds({0.0f, 0.0f, 100.0f}, bounds, nullptr) == 40);

    // worldToSpline: a point on the circle a quarter round is near 0.25 of
    // the length; between points 16 and 17 lies between their positions.
    const float q = s.worldToSpline({0.0f, 0.0f, 100.0f}, -1);
    CHECK(std::fabs(q - s.getNormalizedPosition(16)) < 1e-3f);
    const float a165 = 16.5f * (6.28318548f / n);
    const float mid = s.worldToSpline({100.0f * std::cos(a165), 0.0f, 100.0f * std::sin(a165)}, -1);
    CHECK(mid > s.getNormalizedPosition(16) && mid < s.getNormalizedPosition(17));

    // The signed distance: 10 m outside the circle and 10 m inside have
    // opposite signs and |10| within the interpolation's error.
    const float t = s.getNormalizedPosition(16);
    const float out = s.getSignedDistanceFromSpline({0.0f, 0.0f, 110.0f}, t);
    const float in = s.getSignedDistanceFromSpline({0.0f, 0.0f, 90.0f}, t);
    CHECK(std::fabs(std::fabs(out) - 10.0f) < 0.05f && std::fabs(std::fabs(in) - 10.0f) < 0.05f);
    CHECK((out > 0.0f) != (in > 0.0f));
    // On the spline itself: 0.
    CHECK(s.getSignedDistanceFromSpline(s.splineToWorld(t), t) == 0.0f);

    // SplineLocator: from −1 (no bounds) a full search; then the index
    // follows the car; 20 m off → outside the 5 m sides with a 1 m half width.
    physics::SplineLocator loc;
    loc.init(&ai);
    CHECK(loc.currentIndex == -1 && loc.normalizedPos == -1.0f);
    loc.step({0.0f, 0.0f, 100.0f}, {}, 1.0f);
    CHECK(loc.currentIndex == 16 && std::fabs(loc.normalizedPos - q) < 1e-6f && !loc.isOutsideLimits);
    const float a17 = 17.2f * (6.28318548f / n);
    loc.step({100.0f * std::cos(a17), 0.0f, 100.0f * std::sin(a17)}, {}, 1.0f);
    CHECK(loc.currentIndex == 17);
    loc.step({0.0f, 0.0f, 120.0f}, {}, 1.0f);
    CHECK(loc.isOutsideLimits);
    // Far away (> 50 m from the index's point): the full search again.
    loc.step({-100.0f, 0.0f, 0.0f}, {}, 1.0f);
    CHECK(loc.currentIndex == 32);
    loc.reset();
    CHECK(loc.currentIndex == -1 && loc.normalizedPos == -1.0f);
    // With bounds while the position is below 0: the bounded search.
    loc.step({0.0f, 0.0f, 100.0f}, bounds, 1.0f);
    CHECK(loc.currentIndex == 40);
    return CHECK_RESULT();
}
