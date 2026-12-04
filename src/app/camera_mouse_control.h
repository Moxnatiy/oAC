#pragma once

// CameraMouseControl (ksGame.lib; acs.pdb 0xb0, a GameObject): ACCameraManager's
// eFree object — CameraMouseControlBase on the scene camera, and the audio
// listener moved with it (docs/functions/ksGame.md, "CameraMouseControl").

#include "core/math.h"
#include "ksgame/game_object.h"
#include "render/camera_mouse_control_base.h"

#include <filesystem>

namespace oac::app {

class CameraMouseControl : public ksgame::GameObject {
public:
    // CameraMouseControl::CameraMouseControl (0x14023fda0): name, camera,
    // game. `root`: the install, where the original's relative
    // `system/cfg/camera_track.ini` resolves.
    CameraMouseControl(ks::wstring name, render::Camera* camera, ksgame::Game* game, const std::filesystem::path& root);

    // update (0x140240040).
    void update(float dt) override;
    // setAudioDistanceScale (0x140240020): the game's
    // AudioEngine::setDistanceScale(distanceScale). Its caller,
    // ACCameraManager::setMode(eFree)'s tail, is not ported.
    void setAudioDistanceScale();

    render::CameraMouseControlBase base; // +0x58
    bool initialized = false;            // +0x98
    core::vec3f prevPosition{};          // +0x9c
    // +0xa8: 1 / [CAMERA_SETTINGS] DISTANCE_SCALE when the file is read;
    // otherwise left uninitialised by the original (here 0).
    float distanceScale = 0.0f;
    // What update hands AudioEngine::setListener: the velocity of the
    // last update.
    core::vec3f listenerVelocity{};
};

} // namespace oac::app
