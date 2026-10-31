#include "splash_screen.h"

#include <algorithm>

namespace oac::app {
namespace {

// Font(eFontProportional, 14.0f) (SplashScreen ctor, 0x14019faf0; 0x41600000):
// blitString's size is scale · 14.
constexpr float kFontSize = 14.0f;

SplashDraw quad(float x, float y, float w, float h, int image, float r, float g, float b, float a) {
    SplashDraw d;
    d.kind = SplashDraw::Kind::Quad;
    d.x = x, d.y = y, d.w = w, d.h = h;
    d.image = image;
    d.r = r, d.g = g, d.b = b, d.a = a;
    return d;
}

SplashDraw text(float x, float y, const std::string& s, float scale, TextAlign align, float c, float a) {
    SplashDraw d;
    d.kind = SplashDraw::Kind::Text;
    d.x = x, d.y = y;
    d.text = s;
    d.size = scale * kFontSize;
    d.align = align;
    d.r = c, d.g = c, d.b = c, d.a = a;
    return d;
}

} // namespace

std::string splashVersionLine(const std::optional<std::string>& changelogFirstLine, int width, int height, int aaSamples) {
    if (!changelogFirstLine) return "Steam Early Access 0.2";
    std::string video = " - " + std::to_string(width) + "x" + std::to_string(height);
    video += aaSamples < 2 ? std::string(" AA: OFF") : " AA: " + std::to_string(aaSamples) + "X";
    return "Assetto Corsa Steam (64bit)" + *changelogFirstLine + video;
}

SplashScreen::SplashScreen(const Init& init) : screenWidth_(init.screenWidth), screenHeight_(init.screenHeight) {
    // fades.ini [FADE_OUT_LOADING] MS · 0.001f (0x3a83126f), counter = max —
    // both only when the file opened.
    if (init.haveFades) {
        fadeOutMaxCounter_ = init.fadeOutLoadingMS * 0.00100000005f;
        fadeOutCounter_ = fadeOutMaxCounter_;
    }
    if (init.splash) textures_.push_back(*init.splash);
    messages_.push_back(splashVersionLine(init.changelogFirstLine, init.screenWidth, init.screenHeight, init.aaSamples));
    // initHints → loadHints(car): car0name = car, the logo, then the loader's
    // hints and name (an empty SCREEN_NAME replaces the car's folder name too).
    if (init.hints) {
        car0name_ = init.car;
        txLogo_ = init.carLogo;
        hints_ = init.hints->hints;
        car0name_ = init.hints->carName;
    }
}

void SplashScreen::setCurrentMessage(const std::string& message) {
    if (messages_.empty()) messages_.push_back(message);
    else currentMessage_ = message;
}

void SplashScreen::onLoaded() {
    loadedSim_ = true;
    messages_.clear();
}

std::vector<SplashDraw> SplashScreen::renderHUD(float dt) {
    std::vector<SplashDraw> out;
    const float W = static_cast<float>(screenWidth_);
    const float H = static_cast<float>(screenHeight_);

    // The texture of this frame, then the cycle (only while loading). With
    // no splash.png the original indexes an empty vector; here: no image.
    const SplashImage* tex = textures_.empty() ? nullptr : &textures_[static_cast<std::size_t>(currentTexture_)];
    if (!loadedSim_ && !textures_.empty()) {
        currentTexture_ = static_cast<int>(static_cast<std::size_t>(currentTexture_ + 1) % textures_.size());
    }

    // The background: 0.1 grey (0x3dcccccd), alpha the fade clamped below at 0.
    const float fade = fadeOutCounter_ / fadeOutMaxCounter_;
    out.push_back(quad(0.0f, 0.0f, W, H, -1, 0.1f, 0.1f, 0.1f, fade <= 0.0f ? 0.0f : fade));

    // The splash image centred, integer halves: ((uint)(W − w) >> 1, H/2 − (h >> 1)).
    const unsigned texW = tex ? static_cast<unsigned>(tex->width) : 0u;
    const unsigned texH = tex ? static_cast<unsigned>(tex->height) : 0u;
    out.push_back(quad(static_cast<float>((static_cast<unsigned>(screenWidth_) - texW) >> 1),
                       static_cast<float>(screenHeight_ / 2 - static_cast<int>(texH >> 1)), static_cast<float>(texW),
                       static_cast<float>(texH), tex ? tex->id : -1, 1.0f, 1.0f, 1.0f, fade));

    // The current message at (W/2, H − 20) (0x41a00000), centred.
    out.push_back(text(static_cast<float>(screenWidth_ / 2), H - 20.0f, currentMessage_, 1.0f, TextAlign::Center, 1.0f, 1.0f));

    // The track logo's row: H · 0.33333334f (0x3eaaaaab) · 2.0f.
    const float trackLogoY = H * 0.333333343f * 2.0f;
    if (loadedSim_) {
        fadeOutCounter_ -= std::min(dt, 0.100000001f);
    }
    if (fadeOutCounter_ <= 0.0f && fadeOutCounter_ != 0.0f) isActive_ = false; // +0x30 (0x1401a12ba)

    if (txTrackLogo_ && txTrackLogo_->id >= 0) {
        // W/2 + 200 (0x43480000) − (w >> 1).
        out.push_back(quad((static_cast<float>(screenWidth_ / 2) + 200.0f) -
                               static_cast<float>(static_cast<unsigned>(txTrackLogo_->width) >> 1),
                           trackLogoY, static_cast<float>(txTrackLogo_->width), static_cast<float>(txTrackLogo_->height),
                           txTrackLogo_->id, 1.0f, 1.0f, 1.0f, 1.0f));
    }

    // The car logo's row: videoSettings.height − 200.
    const float logoY = H - 200.0f;
    if (txLogo_ && txLogo_->id >= 0) {
        // W − w − 500 (0x43fa0000).
        out.push_back(quad(static_cast<float>(static_cast<unsigned>(screenWidth_) - static_cast<unsigned>(txLogo_->width)) - 500.0f,
                           logoY, static_cast<float>(txLogo_->width), static_cast<float>(txLogo_->height), txLogo_->id,
                           1.0f, 1.0f, 1.0f, 1.0f));
    }

    // The messages from (0, H − 14) down by 20, scale 0.7 (0x3f333333), white.
    {
        const std::lock_guard<std::mutex> lock(messagesMutex_);
        float y = static_cast<float>(screenHeight_ + -14);
        for (const auto& m : messages_) {
            out.push_back(text(0.0f, y, m, 0.699999988f, TextAlign::Left, 1.0f, 1.0f));
            y += 20.0f;
        }
    }

    // The car's name at (W − 20, logoY), scale 2, right; the hints under it
    // from logoY + 40 (0x42200000), 0.7 grey.
    const float right = W - 20.0f;
    out.push_back(text(right, logoY, car0name_, 2.0f, TextAlign::Right, 1.0f, 1.0f));
    float y = logoY + 40.0f;
    for (const auto& h : hints_) {
        out.push_back(text(right, y, h, 1.0f, TextAlign::Right, 0.699999988f, 1.0f));
        y += 20.0f;
    }
    // The server hints from (20, H − 250) (0x437a0000).
    y = H - 250.0f;
    for (const auto& h : serverHints_) {
        out.push_back(text(20.0f, y, h, 1.0f, TextAlign::Left, 0.699999988f, 1.0f));
        y += 20.0f;
    }

    ++screenCount_;
    if (loadedSim_) {
        const float f = fadeOutCounter_ / fadeOutMaxCounter_;
        // The clamp as compiled: 1 unless f <= 1; then 0 unless 0 <= f.
        float c = 1.0f;
        if (f <= 1.0f) {
            c = 0.0f;
            if (0.0f <= f) c = f;
        }
        volumeFactor_ = 1.0f - c;
    }
    return out;
}

} // namespace oac::app
