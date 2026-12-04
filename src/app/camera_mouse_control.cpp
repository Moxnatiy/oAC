#include "camera_mouse_control.h"

#include "audio/audio_engine.h"
#include "kscommon/ini_reader.h"
#include "ksgame/game.h"

namespace oac::app {

CameraMouseControl::CameraMouseControl(ks::wstring name, render::Camera* camera, ksgame::Game* game,
                                       const std::filesystem::path& root)
    : GameObject(std::move(name), game), base(camera) {
    // CameraMouseControl::CameraMouseControl (0x14023fda0): the base on the
    // camera, base.moveSpeed = 25 (an immediate), initialized false; an
    // INIReader on system/cfg/camera_track.ini: when ready,
    // distanceScale = 1.0f (0x3f800000) / [CAMERA_SETTINGS] DISTANCE_SCALE.
    base.moveSpeed = 25.0f;
    initialized = false;
    if (const auto ini = ks::INIReader::open((root / "system" / "cfg" / "camera_track.ini").string()))
        distanceScale = 1.0f / ini->getFloat(u"CAMERA_SETTINGS", u"DISTANCE_SCALE");
}

void CameraMouseControl::setAudioDistanceScale() {
    // setAudioDistanceScale (0x140240020).
    if (game != nullptr && game->audioEngine != nullptr) game->audioEngine->setDistanceScale(distanceScale);
}

void CameraMouseControl::update(float dt) {
    // CameraMouseControl::update (0x140240040): the base's update, then the
    // camera's position (M41..M43); the velocity (1.0f / dt) · (pos −
    // prevPosition) per component (DIVSS of 1.0 at 0x1414196f0, then
    // MULSS), (0, 0, 0) before the first update; then the game's
    // AudioEngine::setListener(camera vtable +0x20 getFinalWorldMatrix,
    // velocity) (0x1402400ff); then prevPosition = pos, initialized = true.
    // getFinalWorldMatrix (0x14020eed0) is not read: ours hands the
    // camera's matrix (docs/not-ported.md).
    base.update(dt);
    const render::Camera* cam = base.getCamera();
    const core::vec3f pos{cam->matrix.M41, cam->matrix.M42, cam->matrix.M43};
    if (initialized) {
        const float k = 1.0f / dt;
        listenerVelocity = {k * (pos.x - prevPosition.x), k * (pos.y - prevPosition.y), k * (pos.z - prevPosition.z)};
    } else {
        listenerVelocity = {0.0f, 0.0f, 0.0f};
    }
    if (game != nullptr && game->audioEngine != nullptr) game->audioEngine->setListener(cam->matrix, listenerVelocity);
    prevPosition = pos;
    initialized = true;
}

} // namespace oac::app
