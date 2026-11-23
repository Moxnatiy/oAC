#pragma once

// WeatherManager (acs.pdb 0x80: sim 0x58, lastCustomWeatherName 0x60) and
// Sim::applyCustomWeather (docs/functions/acs.md, "The weather").

#include <string>

#include "core/random.h"

namespace oac::render {
class GraphicsManager;
class SkyBox;
} // namespace oac::render

namespace oac::app {

class WeatherManager {
public:
    // applyCustomWeather(name) (0x1401d8110): "Loading custom weather: %S";
    // mult = 1, or — when ppHDREnabled is off (GraphicsManager +0x48) and
    // `content/weather/<name>/colorCurves.ini` opens — its [HEADER]
    // HDR_OFF_MULT; `content/weather/<name>/weather.ini` exists →
    // WeatherGenerator::loadPreset(it, graphics, mult), else "ERROR: Could
    // not find: %S"; the colorCurves.ini exists → GraphicsManager::
    // loadLightingSettings(it), else the same error; the name kept.
    void applyCustomWeather(const std::string& name, render::GraphicsManager& graphics);

    std::string lastCustomWeatherName; // 0x60
};

// Sim::applyCustomWeather(name) (0x140198010): the scene camera's
// SkyBox::updateCloudsGeneration(name) (with the main thread's rand); the
// game's WeatherManager (found among the game objects by RTTI)
// applyCustomWeather(name); then weather.ini's [CAR_LIGHTS] FORCE_ON
// (getInt) → CarAvatar::setHeadlights on every car when the section exists
// (not ported: the headlights). Called by RaceManager::initOffline with
// race.ini [WEATHER] NAME.
void simApplyCustomWeather(WeatherManager& weather, const std::string& name, render::GraphicsManager& graphics,
                           render::SkyBox* skyBox, core::CrtRandom& rng);

} // namespace oac::app
