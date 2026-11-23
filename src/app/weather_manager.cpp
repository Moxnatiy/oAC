#include "weather_manager.h"

#include "config/ini.h"
#include "render/graphics_manager.h"
#include "render/sky_box.h"
#include "render/weather_generator.h"

#include <cstdio>
#include <system_error>

namespace oac::app {

void WeatherManager::applyCustomWeather(const std::string& name, render::GraphicsManager& g) {
    std::printf("Loading custom weather: %s\n", name.c_str());
    const std::string preset = "content/weather/" + name + "/weather.ini";
    const std::string curves = "content/weather/" + name + "/colorCurves.ini";
    const std::filesystem::path root = g.resourceStore->root();
    float mult = 1.0f; // 0x3f800000
    if (!g.videoSettings.ppHDREnabled) {
        if (const auto ini = config::Ini::load((root / curves).string()))
            mult = ini->getFloat("HEADER", "HDR_OFF_MULT").value_or(0.0f);
    }
    std::error_code ec;
    if (std::filesystem::is_regular_file(root / preset, ec)) render::loadWeatherPreset(preset, g, mult);
    else std::printf("ERROR: Could not find: %s\n", preset.c_str());
    if (std::filesystem::is_regular_file(root / curves, ec)) g.loadLightingSettings(curves);
    else std::printf("ERROR: Could not find: %s\n", curves.c_str());
    lastCustomWeatherName = name;
}

void simApplyCustomWeather(WeatherManager& weather, const std::string& name, render::GraphicsManager& g,
                           render::SkyBox* skyBox, core::CrtRandom& rng) {
    if (skyBox) skyBox->updateCloudsGeneration(name, rng);
    weather.applyCustomWeather(name, g);
    // [CAR_LIGHTS] FORCE_ON → CarAvatar::setHeadlights: not ported (the
    // headlights; the fog and heavy-cloud presets have the section).
}

} // namespace oac::app
