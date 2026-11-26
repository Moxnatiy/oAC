#pragma once

// RaceManager::initLighting (0x14013a3d0) and SunAnimator (acs.pdb 0x88;
// docs/functions/KunosSim.md "The lighting").
//
// initLighting(race.ini): with a [LIGHTING] section — SUN_ANGLE, TIME_MULT
// (used when ≥ 1, else 1), CLOUD_SPEED; a SunAnimator(sim, SUN_ANGLE,
// timeMult, CLOUD_SPEED) added to the Sim's game objects;
// graphics->lightingSettings.angle = SUN_ANGLE; updateLightingSetttings.

#include "kscommon/ini_reader.h"
#include "render/graphics_manager.h"

namespace oac::render {
class SkyBox;
}

#include <optional>

namespace oac::app {

class SunAnimator {
public:
    // SunAnimator(sim, baseAngle, velocityMultiplier, cloudSpeed)
    // (0x1401ad890): timeMult 1, timePassed 0. Not ported: startTime
    // (ksGetTime), gameTime = (float)(the game's two clocks' difference) —
    // which two is not read —, the replay-status handler, the sky box.
    SunAnimator(float baseAngle, float velocityMultiplier, float cloudSpeed)
        : baseAngle_(baseAngle), cloudSpeed_(cloudSpeed), velocityMultiplier_(velocityMultiplier) {}

    // update(dt) (0x1401adc10), outside a replay; nothing while the pause
    // menu shows: timePassed += dt; cloudOffset = timePassed · 0.0044
    // (0x3b902de0) · velocity · cloudSpeed; angle = clamp(timePassed · 0.0044
    // · velocity + baseAngle, −80, 80) (as the binary's compares: above 80
    // → 80, below −80 or a NaN → −80, else itself); gameTime += dt ·
    // timeMult · 1000; updateLightingSetttings. First of all (0x1401add01)
    // `skybox->updateCloudsAnimation((dt · velocity) · timeMult)` — the
    // ctor's skybox is the scene camera's (null: none). Not ported: the
    // replay branch.
    void update(render::GraphicsManager& graphics, float dt, bool paused, render::SkyBox* skybox = nullptr);

    float timePassed() const { return timePassed_; }

private:
    float baseAngle_;          // 0x58
    float cloudSpeed_;         // 0x5c
    float timeMult_ = 1.0f;    // 0x60
    float timePassed_ = 0.0f;  // 0x64
    float velocityMultiplier_; // 0x68: [LIGHTING] TIME_MULT
};

// initLighting: the SunAnimator when [LIGHTING] exists, the angle set and
// the lighting updated.
std::optional<SunAnimator> initLighting(const ks::INIReader& race, render::GraphicsManager& graphics);

// TrackAvatar::TrackAvatar's lighting (0x1401c5250): <data folder>/data/
// lighting.ini, when it opens: [LIGHTING] SUN_PITCH_ANGLE → pitchAngle,
// SUN_HEADING_ANGLE → headingAngle, updateLightingSetttings. `dataFolder`:
// TrackAvatar::getDataFolder, relative to the install
// ("content/tracks/<track>" without a layout).
void loadTrackLighting(const std::string& dataFolder, render::GraphicsManager& graphics);

} // namespace oac::app
