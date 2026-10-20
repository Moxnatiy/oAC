#pragma once

// Curve: the engine's .lut table (KunosSim Curve, acs.exe 1.16.4) and the
// natural cubic spline it builds on demand (kml CubicSpline<float,float>).
// Rules and addresses: docs/functions/KunosSim.md.

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oac::config {

// CubicSpline<float,float>: computeCoefficients 0x140205c20, valueAt 0x140207410.
class CubicSpline {
public:
    struct Element {
        float x, a, b, c, d;
    };
    // Returns false (and keeps no elements) where the original prints an error.
    bool computeCoefficients(const std::vector<float>& xs, const std::vector<float>& ys);
    float valueAt(float x) const;
    const std::vector<Element>& elements() const { return elements_; }

private:
    std::vector<Element> elements_;
};

class Curve {
public:
    // Curve::load (0x140206a50) on a plain .lut: lines split on '|', only a
    // line with exactly two parts is used. `errors` gets the first part that
    // is not a number (the original throws std::invalid_argument there).
    static Curve parseFile(std::string_view text, std::string* errors = nullptr);
    // Curve::loadEncrypted (0x140206f50): the text decoded from data.acd.
    static Curve parseDecrypted(std::string_view text, std::string* errors = nullptr);

    void addValue(float reference, float value);  // 0x140205ae0
    float getValue(float x) const;                 // 0x140206990 — linear, clamped
    float getCubicSplineValue(float x) const;      // 0x1402068f0
    float getMaxReference() const;                 // 0x140206930
    std::pair<float, float> getPairAtIndex(int i) const; // 0x140206940
    int getCount() const;                          // 0x1402068e0
    void scale(float k);                           // 0x1402073e0

    const std::vector<float>& references() const { return references_; }
    const std::vector<float>& values() const { return values_; }

private:
    std::vector<float> references_;
    std::vector<float> values_;
    // `fastStep` (0x38) is in the original's layout; its use is not established.
    mutable bool cubicSplineReady_ = false;
    mutable CubicSpline spline_;
};

// std::stof as the original calls it: wcstod, then narrowed to float; nullopt
// where it throws (no number at the start, or out of range).
std::optional<float> stof(std::string_view s);

} // namespace oac::config
