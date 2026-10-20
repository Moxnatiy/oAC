#include "config/curve.h"

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace oac::config {

std::optional<float> stof(std::string_view s) {
    const std::string copy(s);
    const char* begin = copy.c_str();
    char* end = nullptr;
    errno = 0;
    const double d = std::strtod(begin, &end);
    if (end == begin) return std::nullopt;
    // std::stof also throws when the double does not fit a float.
    if (errno == ERANGE || (std::isfinite(d) && std::fabs(d) > 3.4028234663852886e38)) return std::nullopt;
    return static_cast<float>(d);
}

// computeCoefficients (0x140205c20): the order of every operation follows the
// decompilation; 2.0f, 3.0f and 0.33333334f are the binary's constants.
bool CubicSpline::computeCoefficients(const std::vector<float>& x, const std::vector<float>& y) {
    elements_.clear();
    if (x.size() != y.size()) return false;
    const std::size_t n = x.size();
    if (n < 3) {
        std::printf("CubicSpline :: [ERROR] Must have at least three points for interpolation\n");
        return false;
    }
    std::vector<float> h(n), l(n), mu(n), z(n), alpha(n), c(n), b(n), d(n);
    l[0] = 1.0f;
    mu[0] = 0.0f;
    z[0] = 0.0f;
    h[0] = x[1] - x[0];
    for (std::size_t i = 1; i < n - 1; ++i) {
        h[i] = x[i + 1] - x[i];
        l[i] = (x[i + 1] - x[i - 1]) * 2.0f - h[i - 1] * mu[i - 1];
        mu[i] = h[i] / l[i];
        alpha[i] = (y[i + 1] - y[i]) * (3.0f / h[i]) - (y[i] - y[i - 1]) * (3.0f / h[i - 1]);
        z[i] = (alpha[i] - h[i - 1] * z[i - 1]) / l[i];
    }
    l[n - 1] = 1.0f;
    c[n - 1] = 0.0f;
    z[n - 1] = 0.0f;
    for (std::size_t k = n - 1; k-- > 0;) {
        c[k] = z[k] - mu[k] * c[k + 1];
        b[k] = (y[k + 1] - y[k]) / h[k] - (c[k] * 2.0f + c[k + 1]) * h[k] * 0.33333334f;
        d[k] = (c[k + 1] - c[k]) / (h[k] * 3.0f);
    }
    elements_.reserve(n - 1);
    for (std::size_t i = 0; i + 1 < n; ++i) {
        elements_.push_back({x[i], y[i], b[i], c[i], d[i]});
    }
    return true;
}

// valueAt (0x140207410): lower_bound on x, one element back unless first.
float CubicSpline::valueAt(float x) const {
    if (elements_.empty()) return 0.0f;
    std::size_t first = 0, count = elements_.size();
    while (count > 0) {
        const std::size_t step = count / 2;
        if (elements_[first + step].x <= x && x != elements_[first + step].x) {
            first += step + 1;
            count -= step + 1;
        } else {
            count = step;
        }
    }
    const Element& e = elements_[first != 0 ? first - 1 : 0];
    const float t = x - e.x;
    return t * e.b + e.a + t * t * e.c + t * t * t * e.d;
}

namespace {

bool splitPipe(std::string_view line, std::string_view& left, std::string_view& right) {
    const auto bar = line.find('|');
    if (bar == std::string_view::npos) return false;
    left = line.substr(0, bar);
    right = line.substr(bar + 1);
    return true;
}

} // namespace

Curve Curve::parseFile(std::string_view text, std::string* errors) {
    Curve curve;
    std::size_t start = 0;
    while (start < text.size()) {
        auto end = text.find('\n', start);
        if (end == std::string_view::npos) end = text.size();
        const std::string_view line = text.substr(start, end - start);
        start = end + 1;
        // getline(…, L'|') into parts: exactly two parts means exactly one '|'
        // (a trailing '|' makes no third part with getline, so "a|b|" is two).
        std::string_view left, right;
        if (!splitPipe(line, left, right)) continue;
        const auto second = right.find('|');
        if (second != std::string_view::npos && second + 1 != right.size()) continue;
        if (second != std::string_view::npos) right = right.substr(0, second);
        const auto r = stof(left);
        const auto v = stof(right);
        if (!r || !v) {
            if (errors && errors->empty()) *errors = "invalid stof argument: " + std::string(line);
            continue;
        }
        curve.addValue(*r, *v);
    }
    return curve;
}

Curve Curve::parseDecrypted(std::string_view text, std::string* errors) {
    Curve curve;
    std::size_t start = 0;
    while (start < text.size()) {
        auto end = text.find('\n', start);
        if (end == std::string_view::npos) end = text.size();
        const std::string_view line = text.substr(start, end - start);
        start = end + 1;
        // Only a line containing '|' is used (wcsstr). wcstok_s(…, L"|") skips
        // leading separators, so "|x|y" gives "x" first; the value is the rest
        // of the line after that token's '|'.
        if (line.find('|') == std::string_view::npos) continue;
        std::string_view rest = line;
        while (!rest.empty() && rest.front() == '|') rest.remove_prefix(1);
        std::string_view left, right;
        if (!splitPipe(rest, left, right)) continue;
        const auto r = stof(left);
        const auto v = stof(right);
        if (!r || !v) {
            if (errors && errors->empty()) *errors = "invalid stof argument: " + std::string(line);
            continue;
        }
        curve.addValue(*r, *v);
    }
    return curve;
}

void Curve::addValue(float reference, float value) {
    cubicSplineReady_ = false;
    references_.push_back(reference);
    values_.push_back(value);
}

float Curve::getValue(float x) const {
    if (references_.empty()) {
        std::printf("EMPTY CURVE, RETURNING ZERO\n");
        return 0.0f;
    }
    if (x < references_[0] || x == references_[0]) return values_[0];
    std::size_t i = 1;
    for (; i < references_.size(); ++i) {
        if (x < references_[i] || x == references_[i]) break;
    }
    if (i == references_.size()) return values_.back();
    return ((values_[i] - values_[i - 1]) * (x - references_[i - 1])) / (references_[i] - references_[i - 1]) + values_[i - 1];
}

float Curve::getCubicSplineValue(float x) const {
    if (!cubicSplineReady_) {
        spline_.computeCoefficients(references_, values_);
        cubicSplineReady_ = true;
    }
    return spline_.valueAt(x);
}

float Curve::getMaxReference() const { return references_.empty() ? 0.0f : references_.back(); }

std::pair<float, float> Curve::getPairAtIndex(int i) const {
    if (i < 0 || static_cast<std::size_t>(i) >= values_.size() || static_cast<std::size_t>(i) >= references_.size()) return {0.0f, 0.0f};
    return {references_[static_cast<std::size_t>(i)], values_[static_cast<std::size_t>(i)]};
}

int Curve::getCount() const { return static_cast<int>(values_.size()); }

void Curve::scale(float k) {
    for (auto& v : values_) v = k * v;
}

} // namespace oac::config
