#include "car_animations.h"

#include <cmath>
#include <system_error>

namespace oac::app {

namespace {

std::unique_ptr<CarAnimation> loadIfExists(const std::filesystem::path& root, const std::string& path,
                                           render::Node* bodyTransform) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(root / path, ec)) return nullptr; // Path::fileExists
    auto a = std::make_unique<CarAnimation>();
    a->animation.load(root, path);
    a->player = std::make_unique<render::AnimationPlayer>(a->animation, bodyTransform,
                                                          render::AnimationAddingMode::eOnlyAnimated);
    return a;
}

} // namespace

CarAnimations::CarAnimations(const std::filesystem::path& root, const std::string& unixName,
                             const core::vec3f& driverEyesPosition, render::Node* bodyTransform,
                             const config::Ini* wingIni) {
    const std::string dir = "content/cars/" + unixName + "/animations/";
    shiftDown = loadIfExists(root, dir + "car_shift_dw.ksanim", bodyTransform);
    shiftUp = loadIfExists(root, dir + "car_shift_up.ksanim", bodyTransform);
    shift = loadIfExists(root, dir + "car_shift.ksanim", bodyTransform);
    carSteerExtra = loadIfExists(root, dir + "car_steer_extra.ksanim", bodyTransform);
    if (wingIni) {
        const int version = wingIni->hasSection("HEADER") ? wingIni->getInt("HEADER", "VERSION").value_or(0) : 1;
        for (int i = 0;; ++i) {
            const std::string section = "ANIMATION_" + std::to_string(i);
            if (!wingIni->hasSection(section)) break;
            auto w = std::make_unique<WingAnimation>();
            w->animation.load(root, dir + wingIni->getString(section, "FILE"));
            w->player = std::make_unique<render::AnimationPlayer>(w->animation, bodyTransform,
                                                                  render::AnimationAddingMode::eOnlyAnimated);
            w->zero = wingIni->getFloat(section, "MIN").value_or(0.0f);
            w->one = wingIni->getFloat(section, "MAX").value_or(0.0f);
            w->wingIndex = wingIni->getInt(section, "WING").value_or(0);
            if (wingIni->hasKey(section, "INVERTED")) w->inverted = wingIni->getInt(section, "INVERTED").value_or(0) != 0;
            if (1 < version) w->speed = wingIni->getFloat(section, "SPEED").value_or(0.0f);
            wings.push_back(std::move(w));
        }
    }
    // COMISS 0, driverEyesPosition.x (0x140061a84): R when 0 > x.
    const std::string doorFile = 0.0f > driverEyesPosition.x ? "car_door_R.ksanim" : "car_door_L.ksanim";
    door = loadIfExists(root, dir + doorFile, bodyTransform);
}

void CarAnimations::update(float dt, float steer, float steerLock) {
    // car_steer_extra first (0x14006219b): 0.5 − (steer / steerLock) · 0.5,
    // DIVSS then MULSS by 0.5 (0x1414196ec) then SUBSS from 0.5; not forced.
    if (carSteerExtra) carSteerExtra->player->setCurrentPos(0.5f - steer / steerLock * 0.5f, false);
    // (The wings and the shifter: not ported — see the header.)
    if (!door) return;
    const float pos = door->player->getCurrentPos();
    float next = doorAnimationTarget;
    const float d = doorAnimationTarget - pos;
    if (dt <= std::fabs(d)) {
        // sign: 1, then −1 when d ≤ 0 and not 0 ≤ d, 0 when both.
        float sign = 1.0f;
        if (d <= 0.0f) sign = 0.0f <= d ? 0.0f : -1.0f;
        next = sign * dt + pos;
    }
    door->player->setCurrentPos(next, false);
}

} // namespace oac::app
