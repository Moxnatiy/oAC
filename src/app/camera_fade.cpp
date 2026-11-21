#include "camera_fade.h"

#include <algorithm>
#include <cstdio>

namespace oac::app {

CameraFade::CameraFade() {
    fadeMode.fadeTime = 4.0f;
    fadeMode.fadeTotalTime = 4.0f;
}

void CameraFade::fadeIn(const FadeModeDef& def) {
    std::printf("ACCameraManager::fadeIn\n");
    fadeMode = def;
}

void CameraFade::fireAndRemove() {
    // Event<bool>'s handlers with `true`, then Event::removeHandler of the
    // fade's sender.
    const auto handlers = evOnFadeInFinished_;
    for (const auto& h : handlers) h.second(true);
    const void* sender = fadeMode.sender;
    evOnFadeInFinished_.erase(std::remove_if(evOnFadeInFinished_.begin(), evOnFadeInFinished_.end(),
                                             [sender](const auto& h) { return h.first == sender; }),
                              evOnFadeInFinished_.end());
}

void CameraFade::registerToFadeInEvent(std::function<void(bool)> handler, const void* sender) {
    if (!evOnFadeInFinished_.empty()) fireAndRemove();
    evOnFadeInFinished_.emplace_back(sender, std::move(handler));
}

void CameraFade::onPostGui(float dt, float screenWidth, float screenHeight, ui::DrawList& out) {
    // 2 (0x40000000, 0x1404a6864).
    const float total = fadeMode.fadeTotalTime;
    const float t = fadeMode.fadeTime;
    if (total * 2.0f <= t) {
        if (!evOnFadeInFinished_.empty()) fireAndRemove();
        return;
    }
    float alpha;
    if (total <= t) {
        if (!evOnFadeInFinished_.empty()) fireAndRemove();
        // Read again after the handlers.
        alpha = 2.0f - fadeMode.fadeTime / fadeMode.fadeTotalTime;
    } else {
        alpha = t / total;
    }
    if (!vrConnected) out.push_back(ui::quadCmd(0.0f, 0.0f, screenWidth, screenHeight, ui::Color{fadeColor[0], fadeColor[1], fadeColor[2], alpha}));
    fadeMode.fadeTime = dt + fadeMode.fadeTime;
}

} // namespace oac::app
