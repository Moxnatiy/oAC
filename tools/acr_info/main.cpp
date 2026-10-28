// acr_info: one replay file read to its end with the engine's reader
// (replay/acr.h) — the header, every car, and on request one car's pose at a
// frame.
//
//   acr_info <file.acr> [--car i --frame k]

#include "replay/acr.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

using namespace oac;

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: acr_info <file.acr> [--car i --frame k]\n");
        return 2;
    }
    int car = -1, frame = -1;
    bool gearRatios = false;
    for (int i = 2; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--gear-ratios")) gearRatios = true;
        if (i + 1 >= argc) break;
        if (!std::strcmp(argv[i], "--car")) car = std::atoi(argv[i + 1]);
        if (!std::strcmp(argv[i], "--frame")) frame = std::atoi(argv[i + 1]);
    }
    std::ifstream in(argv[1], std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    const auto r = replay::parseAcr(bytes);
    if (!r.replay) {
        std::printf("ERROR: %s\n", r.error.c_str());
        return 1;
    }
    const auto& rp = *r.replay;
    std::printf("version %d, interval %.3f ms, weather '%s', track '%s', layout '%s'\n", rp.version, rp.recordIntervalMS,
                rp.weather.c_str(), rp.track.c_str(), rp.trackLayout.c_str());
    std::printf("frame information: %zu frames, %zu track objects each; leaderboard entries %zu\n", rp.frameInfo.size(),
                rp.frameInfo.empty() ? 0 : rp.frameInfo[0].trackObjects.size(), rp.leaderboard.size());
    for (std::size_t i = 0; i < rp.cars.size(); ++i) {
        const auto& c = rp.cars[i];
        std::printf("car %2zu %-20s %-26s %-3s skin %-28s frames %zu wings %u laps %zu\n", i, c.model.c_str(),
                    c.driverName.c_str(), c.nationCode.c_str(), c.skin.c_str(), c.frames.size(), c.numberOfWings,
                    c.laps.size());
    }
    // --gear-ratios with --car i: per recorded gear, the median of engine
    // rad/s over the rear wheels' mean rad/s (rpm / 60 · 2π / ω) over the
    // frames with gas and no brake — the drivetrain's ratio (gear · final) the
    // recording implies, a measurement of the recorded car's setup.
    if (gearRatios && car >= 0 && static_cast<std::size_t>(car) < rp.cars.size()) {
        std::vector<std::vector<double>> per(16);
        for (const auto& f : rp.cars[static_cast<std::size_t>(car)].frames) {
            const double w = (replay::halfToFloat(f.wheelAngularSpeed[2]) + replay::halfToFloat(f.wheelAngularSpeed[3])) * 0.5;
            if (f.gear < 2 || f.gear >= per.size() || w < 10.0 || f.gas < 200 || f.brake != 0) continue;
            per[f.gear].push_back(replay::halfToFloat(f.engineRPM) / 60.0 * 6.283185307179586 / w);
        }
        for (std::size_t g = 2; g < per.size(); ++g) {
            if (per[g].empty()) continue;
            std::sort(per[g].begin(), per[g].end());
            std::printf("gear %zu (index %zu): %zu frames, ratio median %.4f (p10 %.4f, p90 %.4f)\n", g - 1, g, per[g].size(),
                        per[g][per[g].size() / 2], per[g][per[g].size() / 10], per[g][per[g].size() * 9 / 10]);
        }
    }
    if (car >= 0 && frame >= 0 && static_cast<std::size_t>(car) < rp.cars.size() &&
        static_cast<std::size_t>(frame) < rp.cars[static_cast<std::size_t>(car)].frames.size()) {
        const auto& f = rp.cars[static_cast<std::size_t>(car)].frames[static_cast<std::size_t>(frame)];
        const core::vec3f e{replay::halfToFloat(f.worldOrientation[0]), replay::halfToFloat(f.worldOrientation[1]),
                            replay::halfToFloat(f.worldOrientation[2])};
        const core::mat44f m = replay::fromEuler(e, f.worldTranslation);
        std::printf("car %d frame %d: world %.4f %.4f %.4f euler %.5f %.5f %.5f gear %u rpm %.0f lapTime %u\n", car, frame,
                    f.worldTranslation.x, f.worldTranslation.y, f.worldTranslation.z, e.x, e.y, e.z, f.gear,
                    replay::halfToFloat(f.engineRPM), f.lapTime);
        std::printf("  rows %.4f %.4f %.4f | %.4f %.4f %.4f | %.4f %.4f %.4f\n", m.M11, m.M12, m.M13, m.M21, m.M22, m.M23,
                    m.M31, m.M32, m.M33);
    }
    return 0;
}
