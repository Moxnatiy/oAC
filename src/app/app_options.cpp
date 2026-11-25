#include "app_options.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <vector>

namespace oac::app {

void loadMeasuredClouds(const std::filesystem::path& file, render::SkyBox& sky, const config::Ini* race) {
    std::ifstream in(file);
    std::vector<render::SkyBox::CloudBillboard> clouds;
    float angle = 0.0f;
    bool haveAngle = false;
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream s(line);
        std::string hash, key;
        s >> hash >> key;
        if (key == "cloud") {
            render::SkyBox::CloudBillboard c;
            std::string tex;
            s >> c.theta_rad >> c.phi_rad >> c.radius_mt >> c.speedMult >> tex;
            c.texture = sky.graphics.resourceStore->getTexture(tex, false);
            clouds.push_back(c);
        } else if (key == "lightingSettings") {
            float v = 0.0f;
            for (int i = 0; i <= 24 && (s >> v); ++i) {
                if (i == 24) {
                    angle = v; // LightingSettings::angle (+0x60, the 25th float)
                    haveAngle = true;
                }
            }
        }
    }
    const float base = race ? race->getFloat("LIGHTING", "SUN_ANGLE").value_or(0.0f) : 0.0f;
    const float t = haveAngle ? (angle - base) / 0.00439999998f : 0.0f;
    for (auto& c : clouds) c.phi_rad = c.phi_rad - c.speedMult * t;
    std::printf("clouds: %zu from %s (animation time %.3f s taken back)\n", clouds.size(), file.string().c_str(),
                static_cast<double>(t));
    if (!clouds.empty()) sky.clouds = std::move(clouds);
}

std::optional<FixedCamera> loadFixedCamera(const std::filesystem::path& file) {
    std::ifstream in(file);
    if (!in) return std::nullopt;
    FixedCamera c;
    int seen = 0;
    std::string key;
    while (in >> key) {
        if (key[0] == '#') {
            std::getline(in, key);
        } else if (key == "fov") {
            in >> c.fov, seen |= 1;
        } else if (key == "near") {
            in >> c.nearPlane, seen |= 2;
        } else if (key == "far") {
            in >> c.farPlane, seen |= 4;
        } else if (key == "matrix") {
            float m[16];
            for (float& v : m) in >> v;
            static_assert(sizeof(core::mat44f) == sizeof m);
            std::memcpy(&c.matrix, m, sizeof m);
            seen |= 8;
        } else if (key == "splits") {
            for (float& s : c.splits) in >> s;
            seen |= 16;
        } else {
            std::getline(in, key); // aspect and anything else: not used
        }
    }
    if (!in.eof() || seen != 31) return std::nullopt;
    return c;
}

double nowMS() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

} // namespace oac::app
