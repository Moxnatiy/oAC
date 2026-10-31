#pragma once

// SplashScreen (acs.exe; layout acs.pdb 0x1c8 bytes): the loading screen.
// The behaviour is in docs/functions/acs.md, "The program's entry". This
// class is the state and renderHUD's arithmetic; it hands the frame a list
// of quads and strings in the original's screen space (the video settings'
// width × height), which the gfx side draws.

#include "car_hints.h"

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace oac::app {

struct SplashImage {
    std::filesystem::path file; // the PNG
    int width = 0, height = 0;  // its size in pixels, filled by the gfx side
    int id = -1;                // the gfx side's handle; -1 = no texture
};

enum class TextAlign { Left, Center, Right };

struct SplashDraw {
    enum class Kind { Quad, Text } kind = Kind::Quad;
    float r = 1, g = 1, b = 1, a = 1;
    // Quad: x, y, w, h; image -1 = untextured.
    float x = 0, y = 0, w = 0, h = 0;
    int image = -1;
    // Text: x, y, the string, the font's pixel size (14 · scale), alignment.
    std::string text;
    float size = 0;
    TextAlign align = TextAlign::Left;
};

class SplashScreen {
public:
    struct Init {
        int screenWidth = 0, screenHeight = 0; // VideoSettings width, height
        int aaSamples = 1;
        std::optional<std::string> changelogFirstLine; // nullopt: no changelog.txt
        float fadeOutLoadingMS = 0.0f;                 // fades.ini [FADE_OUT_LOADING] MS
        bool haveFades = false;                        // fades.ini opened
        std::optional<SplashImage> splash;             // content/gui/splash.png
        std::optional<SplashImage> carLogo;            // content/cars/<car>/logo.png
        std::optional<CarHints> hints;                 // initHints: loadHints ran
        std::string car;                               // [RACE] MODEL
    };
    explicit SplashScreen(const Init& init);

    // renderHUD(dt) (0x1401a0f90): this frame's drawing, and its bookkeeping
    // (the texture cycle, the fade, the frame count).
    std::vector<SplashDraw> renderHUD(float dt);

    // setCurrentMessage (0x1401a1730): the first message goes to `messages`,
    // later ones replace `currentMessage`. The caller then draws one frame
    // (renderHUD(1.0f) and the present), as the original does.
    void setCurrentMessage(const std::string& message);

    // postRender's condition (0x1401a0e50): a frame was drawn and the Sim
    // is not built yet.
    bool wantsLoad() const { return 0 < screenCount_ && !loadedSim_; }
    // postRender after `new Sim`: loaded, the messages cleared.
    void onLoaded();

    bool isActive() const { return isActive_; }
    bool loadedSim() const { return loadedSim_; }
    // The audio volume factor renderHUD sets once loaded: 1 − clamp(fade, 0, 1).
    float volumeFactor() const { return volumeFactor_; }

    const std::vector<std::string>& messages() const { return messages_; }
    const std::string& currentMessage() const { return currentMessage_; }
    const std::vector<std::string>& hints() const { return hints_; }
    const std::string& car0name() const { return car0name_; }
    float fadeOutCounter() const { return fadeOutCounter_; }
    float fadeOutMaxCounter() const { return fadeOutMaxCounter_; }

private:
    int screenWidth_ = 0, screenHeight_ = 0;
    std::vector<SplashImage> textures_; // 0x58
    int currentTexture_ = 0;            // 0x70
    bool loadedSim_ = false;            // 0x74
    float fadeOutCounter_ = 0.0f;       // 0x78
    float fadeOutMaxCounter_ = 0.0f;    // 0x7c
    int screenCount_ = 0;               // 0x90
    std::optional<SplashImage> txLogo_; // 0xa8
    std::optional<SplashImage> txTrackLogo_; // 0xd0 — not set on the paths read
    std::vector<std::string> messages_; // 0x120
    std::string currentMessage_;        // 0x138
    std::vector<std::string> hints_;    // 0x158
    std::vector<std::string> serverHints_; // 0x170 — online only, not ported
    std::string car0name_;              // 0x188
    std::mutex messagesMutex_;          // 0x1b8
    bool isActive_ = true;              // GameObject +0x30
    float volumeFactor_ = 0.0f;
};

// The version line SplashScreen's ctor puts into `messages` (0x14019faf0).
std::string splashVersionLine(const std::optional<std::string>& changelogFirstLine, int width, int height, int aaSamples);

} // namespace oac::app
