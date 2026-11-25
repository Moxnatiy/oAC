#pragma once

// kml's Spline and InterpolatingSpline (acs.pdb; docs/functions/kml.md):
// a polyline with cumulative lengths, and its Catmull-Rom interpolation by
// normalised position. Only the Catmull-Rom mode (the ctor's) is ported.

#include "core/math.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace oac::core {

// SplinePoint (0x14).
struct SplinePoint {
    vec3f point;              // 0x0
    float pointLength = 0.0f; // 0xc
    int tag = 0;              // 0x10
};

// SplineIndexBound (0x8): a range of point indices (Track::startingBounds).
struct SplineIndexBound {
    std::uint32_t minIndex = 0; // 0x0
    std::uint32_t maxIndex = 0; // 0x4
};

// GridData (0x20): the lookup grid's extent and cell size. The ctor's values
// (loadGrid / buildGrid, 0x1401f31a0 / 0x1401ef980): max (FLT_MIN, 0,
// FLT_MIN), min (FLT_MAX, 0, FLT_MAX), samplingDensity 10, 10 neighbours.
struct GridData {
    vec3f maxExtreme{1.17549435e-38f, 0.0f, 1.17549435e-38f};  // 0x0
    vec3f minExtreme{3.40282347e+38f, 0.0f, 3.40282347e+38f};  // 0xc
    float samplingDensity = 10.0f;                             // 0x18: metres per cell
    std::uint32_t neighborsConsideredNumber = 10;              // 0x1c
};

// Spline (0x28).
class Spline {
public:
    // addPoint (0x1401ed660): m_length += the distance from the last point
    // (0 for the first), pushed with pointLength = m_length.
    void addPoint(const vec3f& p, int tag);
    // addSplinePoint (0x1401ed720): pushed as it is.
    void addSplinePoint(const SplinePoint& p) { points.push_back(p); }
    // length (0x1401ee3a0): 0 without points.
    float length() const { return points.empty() ? 0.0f : m_length; }
    // pointsCount (0x1401ee880).
    std::uint32_t pointsCount() const { return static_cast<std::uint32_t>(points.size()); }
    // pointAt (0x1401ee820): (0, 0, 0) out of range.
    vec3f pointAt(std::uint32_t i) const { return i < points.size() ? points[i].point : vec3f{}; }
    // isClosed (0x1401ee310): the ends within 75 m (0x1404afedc).
    bool isClosed() const;
    // boundInsideSpline (0x1401ed860): x clamped to [0, count − 1].
    float boundInsideSpline(float x) const;
    // wrapIndex (0x1401eead0).
    int wrapIndex(int i) const;
    // getSplineDirection(p) (0x1401ee1d0): fewer than 2 points → 0; i =
    // Spline::closestPointIndex(p) (the base one, a direct call); j =
    // wrapIndex(i + 1), and when j == i, i − 1; point j − point i normalised
    // — ((dy·dy + dx·dx) + dz·dz), SQRTSS, 1/len (DIVSS) times each, skipped
    // at length 0.
    vec3f getSplineDirection(const vec3f& p) const;
    // closestPointIndex(p, dist) (0x1401ed900): no points or p not finite
    // (vec3f::isFinite) → 0; else the first point with the least (dy² + dx²)
    // + dz² of p − point, strictly below 9999999 (0x1404e7b68); `dist` its
    // root when given.
    std::uint32_t closestPointIndex(const vec3f& p, float* dist) const;
    // closestPointIndexWithBounds (0x1401eda10, its lambda 8901ba00 at
    // 0x1401ec5e0): the same over the points whose index lies in some
    // [minIndex, maxIndex], the squared distance as (dx² + dy²) + dz².
    std::uint32_t closestPointIndexWithBounds(const vec3f& p, const std::vector<SplineIndexBound>& bounds,
                                              float* dist) const;

    std::vector<SplinePoint> points; // 0x8
    float m_length = 0.0f;           // 0x20
    bool m_closed = false;           // 0x24
};

// eAISplineInterpolationMode (acs.pdb enum).
enum class SplineInterpolation { Linear = 0, Bezier = 1, CatmulRom = 2, BSpline = 3, NThBezier = 4, CubicSpline = 5 };

// InterpolatingSpline (0x70). The CubicSpline (0x48) is not ported; the
// grid (0x28, 0x40) is, as loadGrid reads it (buildGrid, which makes one
// when the file has none, is read — kml.md — and not ported).
class InterpolatingSpline : public Spline {
public:
    // addPoint (0x1401ef700): not ready, then Spline::addPoint.
    void addPoint(const vec3f& p, int tag) {
        isSplineReady = false;
        Spline::addPoint(p, tag);
    }
    // addSplinePoint (0x1401ef710).
    void addSplinePoint(const SplinePoint& p) {
        isSplineReady = false;
        Spline::addSplinePoint(p);
    }
    // getNormalizedPosition (0x1401f2d80): pointLength / length.
    float getNormalizedPosition(std::uint32_t i) const;
    // getLastIndexFromNorm (0x1401f2b90): the point at or before t's
    // length; `frac` the fraction to the next one, when given.
    std::uint32_t getLastIndexFromNorm(float t, float* frac) const;
    // splineToWorld (0x1401f3a20): t clamped to [0, 1]; 0 (or NaN) → the
    // first point; else the mode's interpolation (Catmull-Rom only; the
    // others give (0, 0, 0) here — not ported).
    vec3f splineToWorld(float t) const;
    // calculateCatmullRom (0x1401efde0).
    vec3f calculateCatmullRom(float t) const;
    // computeSplineLength (0x1401f1db0): each point's pointLength and
    // m_length from the Catmull-Rom curve sampled at t steps of 0.001;
    // m_closed.
    void computeSplineLength();
    // closestPointIndex (0x1401f0d80): no points → 0; with a grid
    // closestPointIndexGrid, else Spline's.
    std::uint32_t closestPointIndex(const vec3f& p, float* dist) const;
    // closestPointIndexGrid (0x1401f0da0): the cell (x, z) =
    // (int64)((p − minExtreme) · (1.0f / samplingDensity)), low 32 bits as an
    // unsigned index; outside the grid Spline::closestPointIndex; else the
    // nearest of the cell's indices (each clamped to count − 1), (dy² + dx²)
    // + dz², strictly below 9999999; an empty cell → 0.
    std::uint32_t closestPointIndexGrid(const vec3f& p, float* dist) const;
    // worldToSpline(p, index) (0x1401f3bf0): the normalised position of the
    // spline point nearest p — index −1 finds it (kml.md).
    float worldToSpline(const vec3f& p, int index) const;
    // getSignedDistanceFromSpline(p, t) (0x1401f2df0): |p − splineToWorld(t)|
    // signed by the side (kml.md).
    float getSignedDistanceFromSpline(const vec3f& p, float t) const;
    // wrapPosition (0x1401f41e0): an open spline → boundInsideSpline(t);
    // closed: !(t ≥ 0) → t + 1, then t > 1 → t + (−1).
    float wrapPosition(float t) const;

    std::vector<std::vector<std::vector<std::uint32_t>>> grid; // 0x28: [x][z] GridElement::closestIndices
    std::optional<GridData> gridData;                          // 0x40 (a pointer: empty = null)

    bool isSplineReady = false;                                  // 0x68
    SplineInterpolation interpolationMode = SplineInterpolation::CatmulRom; // 0x6c (the ctor's)
};

} // namespace oac::core
