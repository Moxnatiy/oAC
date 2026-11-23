#include "physics/spline_locator.h"

#include <cmath>

namespace oac::physics {

namespace {

// (dy² + dx²) + dz² of p − q, the locate functions' order (0x1402ab32a..).
float distSq(const core::vec3f& p, const core::vec3f& q) {
    const float dy = p.y - q.y, dx = p.x - q.x, dz = p.z - q.z;
    return (dy * dy + dx * dx) + dz * dz;
}

constexpr float kRelocateSq = 2500.0f; // 0x1404bb950: beyond 50 m a full search

} // namespace

void SplineLocator::init(const AISpline* bestLapSpline) {
    currentIndex = -1;
    normalizedPos = -1.0f;
    offset = 0.0f;
    currentSpline = bestLapSpline;
}

float SplineLocator::locateOnSpline(const AISpline& spline, const core::vec3f& p, int& index) {
    const core::InterpolatingSpline& s = spline.spline;
    if (index != -1) {
        const float d0 = distSq(p, s.pointAt(static_cast<std::uint32_t>(index)));
        const int next = s.wrapIndex(index + 1);
        const float d1 = distSq(p, s.pointAt(static_cast<std::uint32_t>(next)));
        if (!(d1 >= d0)) index = next;               // COMISS d1, d0; JNC
        if (!(d0 > kRelocateSq)) return s.worldToSpline(p, index); // COMISS d0, 2500; JBE
    }
    index = static_cast<int>(s.closestPointIndex(p, nullptr));
    return s.worldToSpline(p, index);
}

float SplineLocator::locateOnSplineWithBounds(const AISpline& spline, const core::vec3f& p,
                                              const std::vector<core::SplineIndexBound>& bounds, int& index) {
    const core::InterpolatingSpline& s = spline.spline;
    if (index == -1) {
        index = static_cast<int>(s.closestPointIndexWithBounds(p, bounds, nullptr));
        return s.worldToSpline(p, index);
    }
    const float d0 = distSq(p, s.pointAt(static_cast<std::uint32_t>(index)));
    const int next = s.wrapIndex(index + 1);
    const float d1 = distSq(p, s.pointAt(static_cast<std::uint32_t>(next)));
    if (!(d1 >= d0)) index = next;
    if (!(d0 > kRelocateSq)) return s.worldToSpline(p, index);
    // Beyond 50 m the full search, without the bounds.
    index = static_cast<int>(s.closestPointIndex(p, nullptr));
    return s.worldToSpline(p, index);
}

void SplineLocator::step(const core::vec3f& bodyPosition, const std::vector<core::SplineIndexBound>& startingBounds,
                         float carHalfWidth) {
    // COMISS 0, normalizedPos; JBE: a position ≥ 0 (or NaN) locates freely.
    float npos;
    if (!(normalizedPos < 0.0f) || startingBounds.empty())
        npos = locateOnSpline(*currentSpline, bodyPosition, currentIndex);
    else
        npos = locateOnSplineWithBounds(*currentSpline, bodyPosition, startingBounds, currentIndex);
    normalizedPos = npos;
    offset = currentSpline->spline.getSignedDistanceFromSpline(bodyPosition, normalizedPos);
    const AISplinePayload pl = currentSpline->payloadAtPosition(normalizedPos);
    const float w = carHalfWidth * 2.0f; // 0x1404a6864
    // COMISS (w − offset), −sides[0]; JC (below or unordered) → outside;
    // COMISS (−offset − w), sides[1]; JA → outside.
    isOutsideLimits = !((w - offset) >= -pl.sides[0]) || (-offset - w) > pl.sides[1];
}

void SplineLocator::resetToClosestPoint(const core::vec3f& bodyPosition) {
    currentIndex = -1;
    normalizedPos = locateOnSpline(*currentSpline, bodyPosition, currentIndex);
    offset = currentSpline->spline.getSignedDistanceFromSpline(bodyPosition, normalizedPos);
}

// getSides (0x1402ab130), the grouping from its disassembly. The spline is
// the track's best-lap spline (getBestLapSpline), the same as currentSpline.
void SplineLocator::getSides(float out[2], float npos, const core::vec3f& b) const {
    const core::vec3f s = currentSpline->spline.splineToWorld(npos);
    const AISplinePayload pl = currentSpline->payloadAtPosition(npos);
    const float dx = s.x - b.x, dy = s.y - b.y, dz = s.z - b.z;
    const float cross = pl.forwardVector.z * dx - pl.forwardVector.x * dz;
    const float d2 = (dy * dy + dx * dx) + dz * dz;
    const float dist = (d2 < 0.0f || d2 > 0.0f) ? std::sqrt(d2) : 0.0f; // UCOMISS + JZ
    // The side's sign: 1 above 0, 0 at 0, −1 below (and for a NaN).
    const float sign = cross > 0.0f ? 1.0f : (cross >= 0.0f ? 0.0f : -1.0f);
    out[0] = std::fabs(sign * dist + pl.sides[0]); // ANDPS 0x141419790
    out[1] = std::fabs(pl.sides[1] - sign * dist);
}

} // namespace oac::physics
