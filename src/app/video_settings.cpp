#include "video_settings.h"

#include "config/ini.h"

#include <cstdio>
#include <fstream>
#include <iterator>

namespace oac::app {

VideoSettings parseVideoSettings(std::string_view text) {
    // INIReader::printCode (0x140238250): printf("%S\n", code).
    std::printf("-----------PRINTING VIDEO INI-----------\n");
    std::printf("%.*s\n", static_cast<int>(text.size()), text.data());
    std::printf("-----------END VIDEO INI-----------\n");

    const config::Ini ini = config::Ini::parse(text, "cfg/video.ini");
    // INIReader::getInt / getFloat: an empty value (a missing key) is 0.
    auto i = [&](const char* s, const char* k) { return ini.getInt(s, k).value_or(0); };
    auto f = [&](const char* s, const char* k) { return ini.getFloat(s, k).value_or(0.0f); };

    VideoSettings v;
    // The order of the getters is the original's (0x1400c18d0).
    v.width = i("VIDEO", "WIDTH");
    v.height = i("VIDEO", "HEIGHT");
    v.aaSamples = i("VIDEO", "AASAMPLES");
    v.anisotropic = i("VIDEO", "ANISOTROPIC");
    if (ini.hasSection("REFRESH")) v.refresh = f("REFRESH", "VALUE");
    v.isFullscreen = i("VIDEO", "FULLSCREEN") != 0;
    v.vSync = i("VIDEO", "VSYNC") != 0;
    v.shadowMapSize = i("VIDEO", "SHADOW_MAP_SIZE");
    v.fpsCapMS = static_cast<double>(f("VIDEO", "FPS_CAP_MS"));
    v.dxgiModeIndex = i("VIDEO", "INDEX");
    v.worldDetail = i("ASSETTOCORSA", "WORLD_DETAIL");
    v.ppHDREnabled = i("POST_PROCESS", "ENABLED") != 0;
    v.ppHeatShimmer = i("POST_PROCESS", "HEAT_SHIMMER") != 0;
    v.ppFXAA = i("POST_PROCESS", "FXAA") != 0;
    v.ppRaysOfGod = i("POST_PROCESS", "RAYS_OF_GOD") != 0;
    v.ppQuality = i("POST_PROCESS", "QUALITY");
    v.ppGlare = i("POST_PROCESS", "GLARE");
    v.ppDof = i("POST_PROCESS", "DOF");
    if (v.shadowMapSize == 0) v.shadowMapSize = 0x800;
    if (ini.hasSection("TRIPLE_BUFFER")) v.tripleBuffer = i("TRIPLE_BUFFER", "ENABLED") != 0;
    if (v.aaSamples < 1) {
        // The original's format string has no conversion after the '%'.
        std::printf("WARNING: AASAMPLES was %% but set to 1 to avoid crashes\n");
        v.aaSamples = 1;
    }
    return v;
}

VideoSettings loadVideoSettings(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    const std::string text = in ? std::string{std::istreambuf_iterator<char>(in), {}} : std::string();
    return parseVideoSettings(text);
}

} // namespace oac::app
