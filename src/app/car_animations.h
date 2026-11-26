#pragma once

// CarAnimations (acs.pdb 0xa8; docs/functions/acs.md, "CarAnimations"): a
// car's own animations — the shifter (car_shift_dw / car_shift_up /
// car_shift), car_steer_extra, the wings (data/wing_animations.ini) and the
// door (car_door_L, or car_door_R when driverEyesPosition.x < 0), each an
// Animation with an AnimationPlayer on the car's bodyTransform
// (eOnlyAnimated). Ported: the loading whole, car_steer_extra's and the
// door's update, setDoorOpen. Loaded but not updated: the shifter's players
// (they follow DriverModel's shiftPlayer — not ported), the wings
// (CarAvatar's wingsStatus — not ported).

#include "kscommon/ini_reader.h"
#include "render/animation.h"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace oac::app {

// CarAnimation (0x30): active 0x0, animation 0x8, time 0x20, direction
// 0x24, player 0x28.
struct CarAnimation {
    bool active = false;
    render::Animation animation;
    float time = 0.0f;
    float direction = 0.0f;
    std::unique_ptr<render::AnimationPlayer> player;
};

// WingAnimation (0x48): the [ANIMATION_i] section's values.
struct WingAnimation {
    render::Animation animation;
    std::unique_ptr<render::AnimationPlayer> player;
    float zero = 0.0f;   // MIN
    float one = 1.0f;    // MAX
    int wingIndex = 0;   // WING
    bool inverted = false; // INVERTED (when the key exists, ≠ 0)
    float speed = 0.0f;  // SPEED ([HEADER] VERSION > 1 only)
};

class CarAnimations {
public:
    // The ctor (0x140060ba0). `bodyTransform`: the car's node the players
    // search; `carData`: the car's data.acd / data folder reader for
    // wing_animations.ini (CarAvatar::openINI), null when there is none.
    CarAnimations(const std::filesystem::path& root, const std::string& unixName, const core::vec3f& driverEyesPosition,
                  render::Node* bodyTransform, const ks::INIReader* wingAnimationsIni);

    // setDoorOpen (0x140062140): the door's target 1 or 0.
    void setDoorOpen(bool open) { doorAnimationTarget = open ? 1.0f : 0.0f; }
    // update(dt) (0x140062160): car_steer_extra's player at 0.5 −
    // (steer / steerLock)·0.5 (CarAvatar's physicsState.steer +0x4c4,
    // physicsInfo.steerLock +0xe40); then the door: d = target − position;
    // when dt ≤ |d| the position moves by sign(d)·dt, else it takes the
    // target.
    void update(float dt, float steer, float steerLock);

    std::unique_ptr<CarAnimation> shiftUp, shiftDown, shift, carSteerExtra; // 0x60..0x78
    std::vector<std::unique_ptr<WingAnimation>> wings;                      // 0x80
    std::unique_ptr<CarAnimation> door;                                     // 0x98
    float doorAnimationTarget = 0.0f;                                       // 0xa0
};

} // namespace oac::app
