#pragma once

// WeatherGenerator (KunosSim; docs/functions/KunosSim.md "Weather").

#include <string>

namespace oac::render {

class GraphicsManager;

// WeatherGenerator::loadPreset(path, graphics, mult) (0x140227260): the
// weather's weather.ini (INIReader). Not opened → "ERROR: Could not open:
// %S", fogLinear = 1, false. Else, into graphics->lightingSettings:
// cloudColor = [CLOUDS] COLOR · mult; cloudCover = [CLOUDS] COVER;
// cloudCutoff = [CLOUDS] CUTOFF; fogColor = [FOG] COLOR (getFloat3) · mult
// per channel; fogBlend = [FOG] BLEND; fogLinear = [FOG] DISTANCE, 0 → 1;
// updateLightingSetttings; true. `path` is relative to the install.
bool loadWeatherPreset(const std::string& path, GraphicsManager& graphics, float mult);

} // namespace oac::render
