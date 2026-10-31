#pragma once

// VideoSettings (acs.pdb, 0x50 bytes) and loadVideoSettings (acs.exe
// 0x1400c18d0): cfg/video.ini from the documents folder, printed whole, then
// read key by key over the ctor's defaults. Every field, in acs.pdb's order
// (docs/functions/acs.md, "The program's entry").

#include <string>
#include <string_view>

namespace oac::app {

struct VideoSettings {
    int aaSamples = 1;          // 0x0  [VIDEO] AASAMPLES (< 1 → 1)
    int width = 1680;           // 0x4  [VIDEO] WIDTH (default 0x690)
    int height = 1050;          // 0x8  [VIDEO] HEIGHT (default 0x41a)
    bool isFullscreen = true;   // 0x18 [VIDEO] FULLSCREEN
    bool vSync = false;         // 0x19 [VIDEO] VSYNC
    int anisotropic = 4;        // 0x1c [VIDEO] ANISOTROPIC — not used yet
    int aaQuality = 0;          // 0x20 not read by loadVideoSettings — not used yet
    int shadowMapSize = 2048;   // 0x24 [VIDEO] SHADOW_MAP_SIZE (0 → 0x800) — not used yet
    double fpsCapMS = 0.0;      // 0x28 [VIDEO] FPS_CAP_MS — not used yet
    int dxgiModeIndex = 0;      // 0x30 [VIDEO] INDEX — not used yet
    int worldDetail = 5;        // 0x34 [ASSETTOCORSA] WORLD_DETAIL — not used yet
    bool ppHDREnabled = false;  // 0x38 [POST_PROCESS] ENABLED — not used yet
    bool ppHeatShimmer = false; // 0x39 [POST_PROCESS] HEAT_SHIMMER — not used yet
    bool ppFXAA = false;        // 0x3a [POST_PROCESS] FXAA — not used yet
    bool ppRaysOfGod = false;   // 0x3b [POST_PROCESS] RAYS_OF_GOD — not used yet
    int ppQuality = 5;          // 0x3c [POST_PROCESS] QUALITY — not used yet
    int ppGlare = 5;            // 0x40 [POST_PROCESS] GLARE — not used yet
    int ppDof = 5;              // 0x44 [POST_PROCESS] DOF — not used yet
    bool tripleBuffer = false;  // 0x48 [TRIPLE_BUFFER] ENABLED — not used yet
    float refresh = 0.0f;       // 0x4c [REFRESH] VALUE — not used yet
};

// The settings from video.ini's text, printing what loadVideoSettings prints
// (the PRINTING VIDEO INI block, the AASAMPLES warning). `text` empty = no file.
VideoSettings parseVideoSettings(std::string_view text);

// Reads `path` and parses it; a missing file gives the empty text.
VideoSettings loadVideoSettings(const std::string& path);

} // namespace oac::app
