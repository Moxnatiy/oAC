#include "render/weather_generator.h"

#include "config/ini.h"
#include "render/graphics_manager.h"

#include <cstdio>

namespace oac::render {

bool loadWeatherPreset(const std::string& path, GraphicsManager& g, float mult) {
    LightingSettings& l = g.lightingSettings;
    const auto ini = config::Ini::load((g.resourceStore->root() / path).string());
    if (!ini) {
        std::printf("ERROR: Could not open: %s\n", path.c_str());
        l.fogLinear = 1.0f;
        return false;
    }
    // getFloat: a missing key is 0 (stof of "" is the original's exception
    // path — not reached by the install's presets).
    l.cloudColor = ini->getFloat("CLOUDS", "COLOR").value_or(0.0f) * mult;
    l.cloudCover = ini->getFloat("CLOUDS", "COVER").value_or(0.0f);
    l.cloudCutoff = ini->getFloat("CLOUDS", "CUTOFF").value_or(0.0f);
    // getFloat3 (0x1402357a0): zeros, then getVector3 into them.
    const core::vec3f fog = ini->getVector3("FOG", "COLOR").value_or(core::vec3f{0, 0, 0});
    l.fogColor = {mult * fog.x, mult * fog.y, mult * fog.z};
    l.fogBlend = ini->getFloat("FOG", "BLEND").value_or(0.0f);
    l.fogLinear = ini->getFloat("FOG", "DISTANCE").value_or(0.0f);
    if (l.fogLinear == 0.0f) l.fogLinear = 1.0f;
    g.updateLightingSetttings();
    return true;
}

} // namespace oac::render
