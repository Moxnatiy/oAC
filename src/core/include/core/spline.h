#pragma once

// kml's Spline and InterpolatingSpline (acs.pdb; docs/functions/kml.md):
// a polyline with cumulative lengths, and its Catmull-Rom interpolation by
// normalised position. Only the Catmull-Rom mode (the ctor's) is ported.

#include "core/math.h"

#include <cstdint>
#include <vector>

namespace oac::core {

// SplinePoint (0x14).
struct SplinePoint {
    vec3f point;              // 0x0
    float pointLength = 0.0f; // 0xc
    int tag = 0;              // 0x10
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

    std::vector<SplinePoint> points; // 0x8
    float m_length = 0.0f;           // 0x20
    bool m_closed = false;           // 0x24
};

// eAISplineInterpolationMode (acs.pdb enum).
enum class SplineInterpolation { Linear = 0, Bezier = 1, CatmulRom = 2, BSpline = 3, NThBezier = 4, CubicSpline = 5 };

// InterpolatingSpline (0x70). The grid (0x28, 0x40) and the CubicSpline
// (0x48) are not ported.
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

    bool isSplineReady = false;                                    // 0x68
    SplineInterpolation interpolationMode = SplineInterpolation::CatmulRom; // 0x6c (the ctor's)
};

} // namespace oac::core
