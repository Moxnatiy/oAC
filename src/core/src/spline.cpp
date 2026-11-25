#include "core/spline.h"

#include <cmath>

namespace oac::core {

namespace {

// √d² unless d² is 0 (UCOMISS JZ: a NaN too → 0), as each distance in kml.
float distOrZero(float d2) { return d2 == 0.0f || std::isnan(d2) ? 0.0f : std::sqrt(d2); }

// The Catmull-Rom point of (p0, p1, p2, p3) at u, as calculateCatmullRom
// (0x1401eff0f..0x1401f01b2) and computeSplineLength's loops compute it:
// p3u = u·(u·u), p2u = u·u; w3 = p3u − p2u, w2 = (p2u·4 − p3u·3) + u,
// w1 = (p3u·3 − p2u·5) + 2, w0 = (p2u·2 − p3u) − u; each term (P·0.5)·w
// (0.5 0x1414196ec, 4 0x1404a6868, 3 0x1414196f8, 5 0x141419708, 2
// 0x1404a6864); the sum t3 + ((t0 + t1) + t2).
vec3f catmullRom(const vec3f& p0, const vec3f& p1, const vec3f& p2, const vec3f& p3, float u) {
    const float p3u = u * (u * u);
    const float p2u = u * u;
    const float w3 = p3u - p2u;
    const float w2 = (p2u * 4.0f - p3u * 3.0f) + u;
    const float w1 = (p3u * 3.0f - p2u * 5.0f) + 2.0f;
    const float w0 = (p2u * 2.0f - p3u) - u;
    auto c = [&](float a0, float a1, float a2, float a3) {
        const float t0 = (a0 * 0.5f) * w0, t1 = (a1 * 0.5f) * w1, t2 = (a2 * 0.5f) * w2, t3 = (a3 * 0.5f) * w3;
        return t3 + ((t0 + t1) + t2);
    };
    return {c(p0.x, p1.x, p2.x, p3.x), c(p0.y, p1.y, p2.y, p3.y), c(p0.z, p1.z, p2.z, p3.z)};
}

// (float)(int64)n as CVTSI2SS of a size − 1 (+ 2⁶⁴ 0x1404af070 when it is
// negative: the vector is empty).
float lastIndexAsFloat(std::size_t count) {
    const auto n = static_cast<std::int64_t>(count) - 1;
    float f = static_cast<float>(n);
    if (n < 0) f = f + 1.8446744e19f;
    return f;
}

} // namespace

void Spline::addPoint(const vec3f& p, int tag) {
    if (points.empty()) {
        m_length = 0.0f;
    } else {
        const vec3f& l = points.back().point;
        const float dy = p.y - l.y, dx = p.x - l.x, dz = p.z - l.z;
        m_length = distOrZero((dy * dy + dx * dx) + dz * dz) + m_length;
    }
    points.push_back({p, m_length, tag});
}

bool Spline::isClosed() const {
    if (points.size() < 2) return false;
    const vec3f& f = points.front().point;
    const vec3f& l = points.back().point;
    const float dy = l.y - f.y, dz = l.z - f.z, dx = l.x - f.x;
    const float d2 = (dy * dy + dx * dx) + dz * dz;
    if (d2 == 0.0f) return true;
    // COMISS d, 75; JA → false (a NaN falls through: true).
    return !(std::sqrt(d2) > 75.0f);
}

float Spline::boundInsideSpline(float x) const {
    if (!(x >= 0.0f)) return 0.0f; // COMISS x, 0; JC
    const float n = lastIndexAsFloat(points.size());
    if (x > n) return n;
    return x;
}

vec3f Spline::getSplineDirection(const vec3f& p) const {
    if (points.size() < 2) return {};
    std::uint32_t i = Spline::closestPointIndex(p, nullptr);
    const std::uint32_t j = static_cast<std::uint32_t>(wrapIndex(static_cast<int>(i + 1)));
    if (j == i) i = i - 1;
    const vec3f& a = points[i].point;
    const vec3f& b = points[j].point;
    float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
    const float len = std::sqrt((dy * dy + dx * dx) + dz * dz);
    if (len != 0.0f) {
        const float inv = 1.0f / len;
        dx = dx * inv;
        dy = dy * inv;
        dz = dz * inv;
    }
    return {dx, dy, dz};
}

int Spline::wrapIndex(int i) const {
    if (!isClosed()) return static_cast<int>(boundInsideSpline(static_cast<float>(i)));
    const int n = static_cast<int>(points.size());
    if (i < 0) return n + i;
    if (i >= n) return i - n;
    return i;
}

namespace {

// vec3f::isFinite (0x1400663f0): _fdtest(c) < 1 for x, y, z — neither an
// infinity nor a NaN.
bool isFinite(const vec3f& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }

constexpr float kFarSq = 9999999.0f; // 0x1404e7b68, the search's first best

} // namespace

std::uint32_t Spline::closestPointIndex(const vec3f& p, float* dist) const {
    if (points.empty() || !isFinite(p)) return 0;
    float best = kFarSq;
    std::uint32_t found = 0;
    for (std::uint32_t i = 0; i < points.size(); ++i) {
        const vec3f& q = points[i].point;
        const float dy = p.y - q.y, dx = p.x - q.x, dz = p.z - q.z;
        const float d = (dy * dy + dx * dx) + dz * dz;
        if (!(d >= best)) { // COMISS d, best; JNC (0x1401ed9b3): a NaN is taken
            best = d;
            found = i;
        }
    }
    if (dist) *dist = std::sqrt(best);
    return found;
}

std::uint32_t Spline::closestPointIndexWithBounds(const vec3f& p, const std::vector<SplineIndexBound>& bounds,
                                                  float* dist) const {
    if (points.empty() || !isFinite(p)) return 0;
    float best = kFarSq;
    std::uint32_t found = 0;
    for (std::uint32_t c = 0; c < points.size(); ++c) {
        bool in = false;
        for (const SplineIndexBound& b : bounds)
            if (b.minIndex <= c && c <= b.maxIndex) in = true;
        if (in) {
            const vec3f& q = points[c].point;
            const float dx = p.x - q.x, dy = p.y - q.y, dz = p.z - q.z;
            const float d = (dx * dx + dy * dy) + dz * dz; // the lambda's order (0x1401ec5e0)
            if (!(d >= best)) { // JNC at 0x1401ec674
                best = d;
                found = c;
            }
        }
    }
    if (dist) *dist = std::sqrt(best);
    return found;
}

std::uint32_t InterpolatingSpline::closestPointIndex(const vec3f& p, float* dist) const {
    if (points.empty()) return 0;
    if (gridData) return closestPointIndexGrid(p, dist);
    return Spline::closestPointIndex(p, dist);
}

std::uint32_t InterpolatingSpline::closestPointIndexGrid(const vec3f& p, float* dist) const {
    const GridData& g = *gridData;
    const float inv = 1.0f / g.samplingDensity; // 1.0f at 0x1414196f0
    // CVTTSS2SI to 64 bits, the low 32 bits taken as unsigned: a cell left
    // of the grid wraps to a huge index and falls outside.
    const auto ix = static_cast<std::uint32_t>(static_cast<std::int64_t>((p.x - g.minExtreme.x) * inv));
    if (ix >= grid.size()) return Spline::closestPointIndex(p, dist);
    const auto iz = static_cast<std::uint32_t>(static_cast<std::int64_t>((p.z - g.minExtreme.z) * inv));
    if (iz >= grid[ix].size()) return Spline::closestPointIndex(p, dist);
    const auto& cell = grid[ix][iz];
    float best = kFarSq;
    std::uint32_t found = 0;
    const auto top = static_cast<std::uint32_t>(points.size()) - 1;
    for (const std::uint32_t raw : cell) {
        const std::uint32_t i = raw > top ? top : raw;
        const vec3f& q = points[i].point;
        const float dy = p.y - q.y, dx = p.x - q.x, dz = p.z - q.z;
        const float d = (dy * dy + dx * dx) + dz * dz;
        if (!(d >= best)) { // JNC at 0x1401f0f32
            best = d;
            found = i;
        }
    }
    if (dist) *dist = std::sqrt(best);
    return found;
}

float InterpolatingSpline::wrapPosition(float t) const {
    if (!isClosed()) return boundInsideSpline(t);
    if (!(t >= 0.0f)) t = t + 1.0f;
    if (t > 1.0f) t = t + -1.0f; // 0x1404abb9c
    return t;
}

// worldToSpline (0x1401f3bf0), the grouping from its disassembly.
float InterpolatingSpline::worldToSpline(const vec3f& p, int index) const {
    if (index == -1) {
        if (points.empty()) index = 0;
        else if (gridData) index = static_cast<int>(closestPointIndexGrid(p, nullptr));
        else index = static_cast<int>(Spline::closestPointIndex(p, nullptr));
    }
    const float a = getNormalizedPosition(static_cast<std::uint32_t>(wrapIndex(index - 1)));
    const float m = getNormalizedPosition(static_cast<std::uint32_t>(wrapIndex(index)));
    const float b = getNormalizedPosition(static_cast<std::uint32_t>(wrapIndex(index + 1)));
    auto distTo = [&](float t) {
        const vec3f w = splineToWorld(t);
        const float dy = w.y - p.y, dx = w.x - p.x, dz = w.z - p.z;
        return distOrZero((dy * dy + dx * dx) + dz * dz);
    };
    const float da = distTo(a);
    const float db = distTo(b);
    float u = 0.5f;     // 0x1414196ec
    float step = 0.25f; // 0x1404ada50
    float span;
    if (!(da < db)) {
        // COMISS da, db; JNC (da ≥ db, or unordered): towards b.
        span = b - m;
        if (!(span >= 0.0f)) span = span + 1.0f;
        for (int k = 0; k < 10; ++k) {
            const float lo = u - step;
            const float d1 = distTo(wrapPosition(lo * span + m));
            const float d2 = distTo(wrapPosition((step + u) * span + m));
            u = step + u;
            if (!(d1 >= d2)) u = lo; // COMISS d1, d2; JNC: a NaN takes lo (0x1401f4120)
            step = step * 0.5f;
        }
    } else {
        // Towards a: span = a − m, mirrored to −(1 − span) when positive.
        span = a - m;
        if (span > 0.0f) span = -(1.0f - span);
        for (int k = 0; k < 10; ++k) {
            const float hi = step + u;
            const float d1 = distTo(wrapPosition(hi * span + m));
            const float d2 = distTo(wrapPosition((u - step) * span + m));
            u = u - step;
            if (!(d1 >= d2)) u = hi; // COMISS d1, d2; JNC keeps u − step; a NaN takes hi
            step = step * 0.5f;
        }
    }
    return wrapPosition(span * u + m);
}

// getSignedDistanceFromSpline (0x1401f2df0), the grouping from its disassembly.
float InterpolatingSpline::getSignedDistanceFromSpline(const vec3f& p, float t) const {
    const vec3f a = splineToWorld(t);
    const float t2 = wrapPosition(0.5f / length() + t);
    const vec3f b = splineToWorld(t2);
    float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
    const float dl = std::sqrt((dy * dy + dx * dx) + dz * dz);
    if (dl < 0.0f || dl > 0.0f) { // UCOMISS + JZ: 0 and NaN skip
        const float inv = 1.0f / dl;
        dx = dx * inv;
        dy = dy * inv;
        dz = dz * inv;
    }
    const float qx = p.x - a.x, qy = p.y - a.y, qz = p.z - a.z;
    const float ql = std::sqrt((qy * qy + qx * qx) + qz * qz);
    float nx = qx, ny = qy, nz = qz;
    if (ql < 0.0f || ql > 0.0f) {
        const float inv = 1.0f / ql;
        nx = qx * inv;
        ny = qy * inv;
        nz = qz * inv;
    }
    // The cross product's y with the x and z terms kept times 0.
    const float cross = (((nz * dy - ny * dz) * 0.0f) + (nx * dz - nz * dx)) + ((ny * dx - nx * dy) * 0.0f);
    const float q2 = (qy * qy + qx * qx) + qz * qz;
    if (!(q2 < 0.0f || q2 > 0.0f)) return 0.0f;
    return std::sqrt(q2) * cross;
}

float InterpolatingSpline::getNormalizedPosition(std::uint32_t i) const {
    if (points.empty()) return 0.0f;
    const float len = length();
    if (len == 0.0f || std::isnan(len)) return 0.0f;
    return points[i].pointLength / length();
}

std::uint32_t InterpolatingSpline::getLastIndexFromNorm(float t, float* frac) const {
    if (points.empty()) return 0;
    const float L = length() * t;
    // CVTTSS2SI to 64 bits, the low 32 kept.
    std::uint32_t idx = static_cast<std::uint32_t>(static_cast<std::int64_t>(lastIndexAsFloat(points.size()) * t));
    std::uint32_t j = idx + 1;
    const std::uint64_t last = points.size() - 1;
    for (;;) {
        if (idx >= last) {
            if (!isClosed()) return idx;
            const vec3f& f = points.front().point;
            const vec3f& l = points.back().point;
            const float dx = f.x - l.x, dy = f.y - l.y, dz = f.z - l.z;
            const float d = distOrZero((dx * dx + dy * dy) + dz * dz);
            if (frac) *frac = (L - points.back().pointLength) / d;
            return idx;
        }
        const float pl = points[idx].pointLength;
        if (pl > L) {
            --idx;
            --j;
            continue;
        }
        if (!(L >= points[j].pointLength)) { // COMISS L, pl_j; JC (below or unordered)
            if (frac) *frac = (L - pl) / (points[idx + 1].pointLength - pl);
            return idx;
        }
        if (pl >= L) {
            --idx;
            --j;
        } else {
            ++idx;
            ++j;
        }
    }
}

vec3f InterpolatingSpline::splineToWorld(float t) const {
    if (t > 1.0f) {
        t = 1.0f;
    } else if (!(t >= 0.0f) || t == 0.0f) {
        // t < 0 or NaN → 0; then the first point when there is one.
        t = 0.0f;
        if (!points.empty()) return points.front().point;
    }
    switch (interpolationMode) {
    case SplineInterpolation::CatmulRom: return calculateCatmullRom(t);
    default: return {}; // the other modes: not ported
    }
}

vec3f InterpolatingSpline::calculateCatmullRom(float t) const {
    if (points.size() < 4) return {};
    float frac = 0.0f;
    const std::uint32_t i = getLastIndexFromNorm(t, &frac);
    const int ii = static_cast<int>(i);
    const int i0 = wrapIndex(ii - 1), i2 = wrapIndex(ii + 1), i3 = wrapIndex(ii + 2);
    const float n1 = getNormalizedPosition(i);
    const float n2 = getNormalizedPosition(static_cast<std::uint32_t>(i2));
    float d = n2 - n1;
    if (!(d >= 0.0f)) d = (n2 + 1.0f) - n1;
    if (!(d > 0.0f)) return points.back().point; // JBE: ≤ 0 or unordered
    const float u = (t - n1) / d;
    return catmullRom(points[static_cast<std::size_t>(i0)].point, points[i].point,
                      points[static_cast<std::size_t>(i2)].point, points[static_cast<std::size_t>(i3)].point, u);
}

void InterpolatingSpline::computeSplineLength() {
    if (points.empty()) return;
    float total = 0.0f;
    // 0.001 (0x1404abae0) as a float, the t step of every segment.
    constexpr float kStep = 0.00100000005f;
    if (points.size() != 1) {
        for (std::size_t k = 1; k < points.size(); ++k) {
            const int i = static_cast<int>(k);
            const vec3f p0 = points[static_cast<std::size_t>(wrapIndex(i - 2))].point;
            const int b = wrapIndex(i);
            const vec3f p2 = points[static_cast<std::size_t>(b)].point;
            const vec3f p3 = points[static_cast<std::size_t>(wrapIndex(i + 1))].point;
            const vec3f p1 = points[k - 1].point;
            vec3f prev = p1;
            float seg = 0.0f;
            for (float t = 0.0f; t <= 1.0f; t += kStep) {
                const vec3f p = catmullRom(p0, p1, p2, p3, t);
                const float dy = p.y - prev.y, dx = p.x - prev.x, dz = p.z - prev.z;
                seg += distOrZero((dy * dy + dx * dx) + dz * dz);
                prev = p;
            }
            total = seg + total;
            points[static_cast<std::size_t>(b)].pointLength = total;
        }
    }
    m_closed = isClosed();
    if (m_closed) {
        const int i = static_cast<int>(points.size()) - 1;
        const vec3f p0 = points[static_cast<std::size_t>(wrapIndex(i - 1))].point;
        const vec3f p1 = points[static_cast<std::size_t>(i)].point;
        const vec3f p2 = points[static_cast<std::size_t>(wrapIndex(i + 1))].point;
        const vec3f p3 = points[static_cast<std::size_t>(wrapIndex(i + 2))].point;
        vec3f prev = p1;
        for (float t = 0.0f; t <= 1.0f; t += kStep) {
            const vec3f p = catmullRom(p0, p1, p2, p3, t);
            const float dy = p.y - prev.y, dx = p.x - prev.x, dz = p.z - prev.z;
            total = total + distOrZero((dy * dy + dx * dx) + dz * dz);
            prev = p;
        }
    }
    m_length = total;
}

} // namespace oac::core
