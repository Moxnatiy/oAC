#pragma once

// ACCameraManager's fade (acs.pdb: ACCameraManager +0x128 fadeMode, +0x140
// fadeTexture, +0x168 fadeColor, +0x178 evOnFadeInFinished): a full-screen
// quad that darkens to the fade colour over fadeTotalTime, fires
// evOnFadeInFinished at the dark point, then clears over the same time —
// what a session restart or skip shows. docs/functions/acs.md, "The race
// control screen's clicks". The rest of ACCameraManager (the cameras) is
// not ported.

#include "ui/draw_list.h"

#include <functional>
#include <utility>
#include <vector>

namespace oac::app {

// FadeMode (acs.pdb).
enum class FadeMode { Color = 0, Texture = 1 };

// FadeModeDef (acs.pdb, 0x18 bytes).
struct FadeModeDef {
    FadeMode mode = FadeMode::Color; // 0x0 — not used yet (the fade lambda draws the colour either way)
    float fadeTime = 0.0f;           // 0x4
    float fadeTotalTime = 0.0f;      // 0x8
    const void* sender = nullptr;    // 0x10
};

class CameraFade {
public:
    // ACCameraManager::ACCameraManager (0x140031270): mode colour, colour
    // (0, 0, 0), and at its end fadeTime = fadeTotalTime = 4 — the session
    // opens clearing from black over 4 s.
    CameraFade();

    // fadeIn (0x140033690): prints ACCameraManager::fadeIn, takes the def.
    void fadeIn(const FadeModeDef& def);
    // registerToFadeInEvent (0x140033ce0): pending handlers fired (true) and
    // the current sender's removed, then the handler added for `sender`.
    void registerToFadeInEvent(std::function<void(bool)> handler, const void* sender);
    // Ours: the fade has run out (t ≥ 2T: the lambda draws nothing more).
    bool finished() const { return fadeMode.fadeTime >= 2.0f * fadeMode.fadeTotalTime; }
    // onFadeInFinishedListenersCount (0x1400870b0).
    std::size_t onFadeInFinishedListenersCount() const { return evOnFadeInFinished_.size(); }

    // Lambda 9999b7b5 (0x140032770) on game.evOnPostGui: with t = fadeTime,
    // T = fadeTotalTime — t ≥ 2T: the pending handlers fired and removed,
    // nothing drawn; T ≤ t: fired and removed, alpha 2 − t/T; else alpha
    // t/T; a quad (0, 0, width, height) in the fade colour at that alpha
    // (unless VR), then t += dt.
    void onPostGui(float dt, float screenWidth, float screenHeight, ui::DrawList& out);

    FadeModeDef fadeMode;                // 0x128
    float fadeColor[3] = {0.0f, 0.0f, 0.0f}; // 0x168
    bool vrConnected = false;            // sim->isVrConnected (no VR here)

private:
    void fireAndRemove();
    std::vector<std::pair<const void*, std::function<void(bool)>>> evOnFadeInFinished_; // 0x178
};

} // namespace oac::app
