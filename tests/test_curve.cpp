// Curve (.lut) and CubicSpline against the rules in docs/functions/KunosSim.md:
// the two parsers, linear interpolation with clamping, the file's order kept,
// and the natural cubic spline.

#include "check.h"
#include "config/curve.h"

#include <cmath>

using oac::config::Curve;
using oac::config::CubicSpline;

int main() {
    std::string err;
    const Curve file = Curve::parseFile("0|0\r\n1000|100 ; comment\n2000|50\nnot a pair\n3000|50|7\n", &err);
    CHECK(file.getCount() == 3); // "3000|50|7" splits into three parts: skipped
    CHECK(err.empty());
    CHECK(file.getValue(-5.0f) == 0.0f);   // clamped below
    CHECK(file.getValue(500.0f) == 50.0f); // linear
    CHECK(file.getValue(1000.0f) == 100.0f);
    CHECK(file.getValue(1500.0f) == 75.0f);
    CHECK(file.getValue(9999.0f) == 50.0f); // clamped above
    CHECK(file.getMaxReference() == 2000.0f);
    CHECK(file.getPairAtIndex(1) == std::make_pair(1000.0f, 100.0f));
    CHECK(file.getPairAtIndex(7) == std::make_pair(0.0f, 0.0f));

    const Curve trailing = Curve::parseFile("1|2|\n");
    CHECK(trailing.getCount() == 1); // getline makes no third part for a trailing '|'

    const Curve dec = Curve::parseDecrypted("\n\n|10|1\n20|2\nno bar\n");
    CHECK(dec.getCount() == 2 && dec.getPairAtIndex(0) == std::make_pair(10.0f, 1.0f));

    Curve bad = Curve::parseFile("x|1\n2|3\n", &err);
    CHECK(bad.getCount() == 1 && !err.empty());

    Curve unsorted;
    unsorted.addValue(2.0f, 20.0f);
    unsorted.addValue(1.0f, 10.0f);
    CHECK(unsorted.getPairAtIndex(0).first == 2.0f); // no sorting

    Curve scaled = file;
    scaled.scale(2.0f);
    CHECK(scaled.getValue(1000.0f) == 200.0f);

    // Natural cubic spline: passes through every knot; on collinear points it
    // is the line itself.
    Curve line;
    for (int i = 0; i < 5; ++i) line.addValue(static_cast<float>(i), 3.0f * static_cast<float>(i) + 1.0f);
    CHECK(std::fabs(line.getCubicSplineValue(2.5f) - 8.5f) < 1e-5f);
    Curve bump;
    bump.addValue(0.0f, 0.0f);
    bump.addValue(1.0f, 1.0f);
    bump.addValue(2.0f, 0.0f);
    for (float x : {0.0f, 1.0f}) CHECK(std::fabs(bump.getCubicSplineValue(x) - (x == 1.0f ? 1.0f : 0.0f)) < 1e-6f);
    // Natural spline through (0,0),(1,1),(2,0): c1 = -1.5, so at 0.5 the value
    // is 0.5*b0 + 0.125*d0 with b0 = 1.5, d0 = -0.5 → 0.6875.
    CHECK(std::fabs(bump.getCubicSplineValue(0.5f) - 0.6875f) < 1e-6f);

    CubicSpline tooFew;
    CHECK(!tooFew.computeCoefficients({0.0f, 1.0f}, {0.0f, 1.0f}));
    CHECK(tooFew.valueAt(0.5f) == 0.0f);

    Curve empty;
    CHECK(empty.getValue(1.0f) == 0.0f);
    return CHECK_RESULT();
}
