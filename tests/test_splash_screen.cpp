// SplashScreen (renderHUD 0x1401a0f90, setCurrentMessage 0x1401a1730, the
// ctor's version line 0x14019faf0) and loadVideoSettings (0x1400c18d0): the
// draw list's positions, the fade, the message rule, the video keys.

#include "check.h"
#include "splash_screen.h"
#include "video_settings.h"

using namespace oac::app;

int main() {
    // The version line: no space after "(64bit)"; AA OFF below 2 samples.
    CHECK(splashVersionLine(std::string("1.16.4"), 1512, 982, 2) == "Assetto Corsa Steam (64bit)1.16.4 - 1512x982 AA: 2X");
    CHECK(splashVersionLine(std::string("1.16.4"), 1920, 1080, 1) == "Assetto Corsa Steam (64bit)1.16.4 - 1920x1080 AA: OFF");
    CHECK(splashVersionLine(std::nullopt, 1, 1, 1) == "Steam Early Access 0.2");

    SplashScreen::Init init;
    init.screenWidth = 1512;
    init.screenHeight = 982;
    init.aaSamples = 2;
    init.changelogFirstLine = "1.16.4";
    init.haveFades = true;
    init.fadeOutLoadingMS = 1000.0f;
    init.splash = SplashImage{"content/gui/splash.png", 101, 75, 0};
    init.carLogo = SplashImage{"logo.png", 128, 128, 1};
    init.car = "lotus_elise_sc";
    init.hints = CarHints{"Lotus Elise SC", {"Tyre Model Version 10"}};
    SplashScreen s(init);
    CHECK(s.car0name() == "Lotus Elise SC");
    CHECK(s.fadeOutMaxCounter() == 1000.0f * 0.00100000005f);

    // `messages` already holds the version line, so a message becomes the
    // current one.
    s.setCurrentMessage("loading track magione");
    CHECK(s.messages().size() == 1 && s.currentMessage() == "loading track magione");

    auto d = s.renderHUD(1.0f);
    CHECK(s.wantsLoad());
    // [0] the background, [1] the splash image, [2] the current message.
    CHECK(d[0].kind == SplashDraw::Kind::Quad && d[0].w == 1512.0f && d[0].h == 982.0f && d[0].r == 0.1f && d[0].a == 1.0f);
    CHECK(d[1].x == static_cast<float>((1512u - 101u) >> 1) && d[1].y == static_cast<float>(491 - 37) && d[1].image == 0);
    CHECK(d[2].kind == SplashDraw::Kind::Text && d[2].x == 756.0f && d[2].y == 962.0f && d[2].size == 14.0f &&
          d[2].align == TextAlign::Center);
    // [3] the car logo at (W − w − 500, H − 200).
    CHECK(d[3].image == 1 && d[3].x == static_cast<float>(1512 - 128) - 500.0f && d[3].y == 782.0f);
    // [4] the version line at (0, H − 14), 0.7 · 14.
    CHECK(d[4].text == "Assetto Corsa Steam (64bit)1.16.4 - 1512x982 AA: 2X" && d[4].x == 0.0f && d[4].y == 968.0f &&
          d[4].size == 0.699999988f * 14.0f);
    // [5] the car name at (W − 20, H − 200), scale 2, right; [6] the hint 40 below, grey.
    CHECK(d[5].text == "Lotus Elise SC" && d[5].x == 1492.0f && d[5].y == 782.0f && d[5].size == 28.0f &&
          d[5].align == TextAlign::Right);
    CHECK(d[6].text == "Tyre Model Version 10" && d[6].y == 822.0f && d[6].r == 0.699999988f);

    // Loaded: the messages go, the fade runs by min(dt, 0.1) and ends the splash.
    s.onLoaded();
    CHECK(!s.wantsLoad() && s.messages().empty());
    int frames = 0;
    while (s.isActive() && frames < 100) {
        s.renderHUD(0.5f);
        ++frames;
    }
    CHECK(frames == 10);
    CHECK(s.volumeFactor() == 1.0f);

    // Video settings: a missing WIDTH/HEIGHT is 0; the AASAMPLES fix-up;
    // SHADOW_MAP_SIZE 0 → 2048; sections read only when present.
    const VideoSettings v = parseVideoSettings("[VIDEO]\nFULLSCREEN=1\nAASAMPLES=0\nSHADOW_MAP_SIZE=0\nFPS_CAP_MS=16.5\n"
                                               "[POST_PROCESS]\nENABLED=1\nQUALITY=3\n");
    CHECK(v.width == 0 && v.height == 0 && v.isFullscreen && v.aaSamples == 1 && v.shadowMapSize == 2048);
    CHECK(v.fpsCapMS == 16.5 && v.ppHDREnabled && v.ppQuality == 3 && v.ppGlare == 0 && v.refresh == 0.0f && !v.tripleBuffer);
    return CHECK_RESULT();
}
