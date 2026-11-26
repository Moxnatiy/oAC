#include "render/weather_generator.h"

#include "kscommon/ini_reader.h"
#include "render/graphics_manager.h"

#include <cstdio>

namespace oac::render {

bool loadWeatherPreset(const std::string& path, GraphicsManager& g, float mult) {
    LightingSettings& l = g.lightingSettings;
    const ks::INIReader ini((g.resourceStore->root() / path).string());
    if (!ini.ready) {
        std::printf("ERROR: Could not open: %s\n", path.c_str());
        l.fogLinear = 1.0f;
        return false;
    }
    l.cloudColor = ini.getFloat("CLOUDS", "COLOR") * mult;
    l.cloudCover = ini.getFloat("CLOUDS", "COVER");
    l.cloudCutoff = ini.getFloat("CLOUDS", "CUTOFF");
    const core::vec3f fog = ini.getFloat3("FOG", "COLOR");
    l.fogColor = {mult * fog.x, mult * fog.y, mult * fog.z};
    l.fogBlend = ini.getFloat("FOG", "BLEND");
    l.fogLinear = ini.getFloat("FOG", "DISTANCE");
    if (l.fogLinear == 0.0f) l.fogLinear = 1.0f;
    g.updateLightingSetttings();
    return true;
}

} // namespace oac::render
