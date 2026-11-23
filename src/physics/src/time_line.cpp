#include "physics/time_line.h"

#include <cmath>

namespace oac::physics {

// TimeLine::TimeLine (0x1402cadb0). The grouping is the disassembly's.
TimeLine::TimeLine(const core::vec3f& p0, const core::vec3f& p1, int id_, TimeLineType type_) : type(type_), id(id_) {
    // Both points copied whole, then their y cleared (0x1402cae0d, 0x1402cae15).
    points[0] = {p0.x, 0.0f, p0.z};
    points[1] = {p1.x, 0.0f, p1.z};
    {
        const float dx = points[0].x - points[1].x;
        const float dy = points[0].y - points[1].y;
        const float dz = points[0].z - points[1].z;
        length = (dy * dy + dx * dx) + dz * dz; // +0x28, no square root
    }
    float dx = points[0].x - points[1].x;
    float dy = points[0].y - points[1].y;
    float dz = points[0].z - points[1].z;
    const float len = std::sqrt((dy * dy + dx * dx) + dz * dz);
    // UCOMISS + JZ: an unordered length skips the normalisation too.
    if (len < 0.0f || len > 0.0f) {
        const float inv = 1.0f / len; // 1.0f at 0x1414196f0
        dx = dx * inv;
        dy = dy * inv;
        dz = dz * inv;
    }
    // (dx, dy, dz) × (0, 1, 0), the zero products kept (0x1402caea1..).
    planeNormal.x = dy * 0.0f - dz;
    planeNormal.y = dz * 0.0f - dx * 0.0f;
    planeNormal.z = dx - dy * 0.0f;
}

// TimeLine::check (0x1402caef0): only the point's x and z are read; it is in
// range when within the line's length of both ends (COMISS + JA: an
// unordered distance counts as in range); then the side of the plane.
TimeLineCheck TimeLine::check(const core::vec3f& p) const {
    const float y0 = -points[0].y;
    const float x0 = p.x - points[0].x;
    const float z0 = p.z - points[0].z;
    const float d0 = (y0 * y0 + x0 * x0) + z0 * z0;
    if (d0 > length) return TimeLineCheck::OutOfRange;
    const float y1 = -points[1].y;
    const float x1 = p.x - points[1].x;
    const float z1 = p.z - points[1].z;
    const float d1 = (y1 * y1 + x1 * x1) + z1 * z1;
    if (d1 > length) return TimeLineCheck::OutOfRange;
    const float side = ((-points[0].y) * planeNormal.y + (p.x - points[0].x) * planeNormal.x) + (p.z - points[0].z) * planeNormal.z;
    return side > 0.0f ? TimeLineCheck::PositiveSide : TimeLineCheck::NegativeSide;
}

// Track::addTimeLine (0x140278040).
void TrackTiming::addTimeLine(const core::vec3f& p0, const core::vec3f& p1, TimeLineType type,
                              const AISpline& bestLapSpline) {
    timeLines.emplace_back(p0, p1, static_cast<int>(timeLines.size()), type);
    // `type − ABStart < 2` (unsigned): ABStart and ABFinish.
    if (type == TimeLineType::ABStart || type == TimeLineType::ABFinish) {
        isOpen = true;
        return;
    }
    // (p1 + p0) · 0.5f (0x1414196ec) per axis (0x1402780d5..0x140278115).
    const core::vec3f mid{(p1.x + p0.x) * 0.5f, (p1.y + p0.y) * 0.5f, (p1.z + p0.z) * 0.5f};
    sectorsNormalizedPositions.push_back(bestLapSpline.spline.worldToSpline(mid, -1));
}

// Track::getSector (0x140278220): with more than one position, the first k
// ≥ 1 with s[k−1] < npos < s[k] gives k − 1; otherwise the last index.
int TrackTiming::getSector(float npos) const {
    const auto n = sectorsNormalizedPositions.size();
    if (n > 1) {
        for (std::size_t k = 1; k < n; ++k) {
            const float lo = sectorsNormalizedPositions[k - 1];
            if (lo <= npos && npos != lo && npos < sectorsNormalizedPositions[k]) return static_cast<int>(k) - 1;
        }
    }
    return static_cast<int>(n) - 1;
}

} // namespace oac::physics
