#include "sun_animator.h"

#include "render/resource_store.h"
#include "render/sky_box.h"

namespace oac::app {

void SunAnimator::update(render::GraphicsManager& g, float dt, bool paused, render::SkyBox* skybox) {
    if (paused) return;
    const float scaledDt = dt * timeMult_;
    if (skybox) skybox->updateCloudsAnimation((dt * velocityMultiplier_) * timeMult_); // MULSS [+0x68], [+0x60]
    constexpr float k = 0.00439999998f; // 0x3b902de0
    timePassed_ = dt + timePassed_;
    render::LightingSettings& l = g.lightingSettings;
    l.cloudOffset = timePassed_ * k * velocityMultiplier_ * cloudSpeed_;
    const float a = timePassed_ * k * velocityMultiplier_ + baseAngle_;
    // COMISS/JA against 80 (0x42a00000), then COMISS/JC against −80
    // (0x1401add65..75): a NaN falls through to −80.
    float angle;
    if (a > 80.0f) angle = 80.0f;
    else if (!(a >= -80.0f)) angle = -80.0f;
    else angle = a;
    l.angle = angle;
    l.gameTime = scaledDt * 1000.0f + l.gameTime; // 0x447a0000
    g.updateLightingSetttings();
}

std::optional<SunAnimator> initLighting(const ks::INIReader& race, render::GraphicsManager& g) {
    if (!race.hasSection("LIGHTING")) return std::nullopt;
    const float sunAngle = race.getFloat("LIGHTING", "SUN_ANGLE");
    float timeMult = 1.0f;
    const float t = race.getFloat("LIGHTING", "TIME_MULT");
    if (1.0f <= t) timeMult = t;
    const float cloudSpeed = race.getFloat("LIGHTING", "CLOUD_SPEED");
    SunAnimator sun(sunAngle, timeMult, cloudSpeed);
    g.lightingSettings.angle = sunAngle;
    g.updateLightingSetttings();
    return sun;
}

void loadTrackLighting(const std::string& dataFolder, render::GraphicsManager& g) {
    const auto ini = ks::INIReader::open((g.resourceStore->root() / (dataFolder + "/data/lighting.ini")).string());
    if (!ini) return;
    g.lightingSettings.pitchAngle = ini->getFloat("LIGHTING", "SUN_PITCH_ANGLE");
    g.lightingSettings.headingAngle = ini->getFloat("LIGHTING", "SUN_HEADING_ANGLE");
    g.updateLightingSetttings();
}

} // namespace oac::app
