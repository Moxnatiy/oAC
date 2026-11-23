#include "physics/track_ai.h"

#include <cstdint>
#include <cstdio>
#include <string>

namespace oac::physics {

void initStartingBounds(TrackAI& ai, const config::Ini* ini) {
    ai.startingBounds.clear();
    if (!ini) return;
    const std::uint32_t count = ai.bestLapSpline.spline.pointsCount();
    std::printf("Loading bounds, pcount: %d\n", static_cast<int>(count));
    const float n = static_cast<float>(static_cast<int>(count));
    for (int k = 0;; ++k) {
        const std::string section = "BOUND_" + std::to_string(k);
        if (!ini->hasSection(section)) break;
        const float lo = ini->getFloat(section, "MIN").value_or(0.0f);
        const float hi = ini->getFloat(section, "MAX").value_or(0.0f);
        ai.startingBounds.push_back({static_cast<std::uint32_t>(static_cast<std::int64_t>(lo * n)),
                                     static_cast<std::uint32_t>(static_cast<std::int64_t>(hi * n))});
    }
}

} // namespace oac::physics
