#pragma once

// CameraDrivableManager (acs.pdb 0x130): ACCameraManager's eDrivable object
// — the two chase cameras, the bonnet, the bumper and the dash camera
// (docs/functions/ksACCamera.md, "CameraDrivableManager").

#include "kscommon/ini_reader.h"
#include "core/math.h"
#include "model_boundaries.h"
#include "render/camera.h"

namespace oac::app {

// acs.pdb DrivableCamera.
enum class DrivableCamera { Chase = 0, Chase2 = 1, Bonnet = 2, Bumper = 3, Dash = 4 };

// acs.pdb ChaseCamData (0xc).
struct ChaseCamData {
    float distance = 4.5f; // 0x0
    float height = 1.9f;   // 0x4
    float pitchRAD = 0.0f; // 0x8
};

// acs.pdb DrivableCameraDef (0x38), one per car.
struct DrivableCameraDef {
    core::vec3f bumperCameraPos;      // 0x0: car.ini [GRAPHICS] BUMPER_CAMERA_POS
    float bumperCameraPitch = 0.0f;   // 0xc: BUMPER_CAMERA_PITCH · 0.017453f
    core::vec3f bonnetCameraPos;      // 0x10: BONNET_CAMERA_POS
    float bonnetCameraPitch = 0.0f;   // 0x1c: BONNET_CAMERA_PITCH · 0.017453f
    float chaseCameraPitch = 0.0f;    // 0x20: 0 (nothing in the ctor writes it)
    core::vec3f dashCameraPos;        // 0x24: data/dash_cam.ini [DASH_CAM] POS
    float rotationOffset = 0.0f;      // 0x30: 0 (likewise)
    bool bumperExternalSound = false; // 0x34: camera_manager.ini [AUDIO] BUMPER_EXTERNAL (CarAudioFMOD)
    bool bonnetExternalSound = false; // 0x35: [AUDIO] BONNET_EXTERNAL (CarAudioFMOD)
};

// What update reads of the focused car.
struct DrivableCar {
    core::mat44f world;          // physicsState.worldMatrix
    core::mat44f bodyMatrix;     // CarAvatar::bodyMatrix (= bodyTransform's matrix)
    core::mat44f rearSuspension[2]; // physicsState.suspensionMatrix[2], [3]
    core::vec3f accG;
    float speed = 0.0f;          // m/s
    bool lookingLeft = false, lookingRight = false, lookingBack = false; // actionsState bits 0, 1, 9
};

// What update leaves in the scene camera besides its matrix.
struct DrivableCameraOut {
    float fov = 60.0f;
    float nearPlane = 0.1f;
    float farPlane = 15000.0f;
    float splits[4] = {10.0f, 50.0f, 150.0f, 500.0f};
    // The camera's matrix as the mode's own function leaves it: each of
    // updateChase / updateBonnet / updateBumper / updateDash ends with
    // AudioEngine::setListener(camera +0xc, the focused car's
    // physicsState.velocity) (tail jumps 0x1400c7b46, 0x1400c6de4,
    // 0x1400c7118, 0x1400c7dd4), before update's updateLook turns the
    // camera for a glance. The caller hands it to setListener.
    core::mat44f listenerMatrix;
};

class CameraDrivableManager {
public:
    // The ctor (0x1400c4a80) for car 0: system/cfg/camera_drivable.ini,
    // Documents' cfg/camera_manager.ini and cfg/camera_onboard.ini, the
    // car's data/car.ini and data/dash_cam.ini (null: not opened), its
    // modelBoundaries; then initChaseCamFromINI on system/cfg/chase_cam.ini.
    CameraDrivableManager(const ks::INIReader* drivableIni, const ks::INIReader* managerIni, const ks::INIReader* onboardIni,
                          const ks::INIReader* carIni, const ks::INIReader* dashCamIni, const ks::INIReader* chaseCamIni,
                          const ModelBoundariesCoordinates& bounds);
    // nextMode (0x1400c6790): + 1; past eDash back to eChase, true.
    bool nextMode();
    // setCurrentCamera (0x1400c6960): only 0..4.
    void setCurrentCamera(int mode) {
        if (static_cast<unsigned>(mode) < 5u) currentMode = static_cast<DrivableCamera>(mode);
    }
    // update (0x1400c6a30). `onboardFov`, `onboardFar`: CameraOnBoard's (the dash).
    DrivableCameraOut update(float dt, const DrivableCar& car, render::Camera& camera, float onboardFov, float onboardFar);

    DrivableCamera currentMode = DrivableCamera::Chase; // 0x58
    ChaseCamData chaseCamData[2];   // 0x5c
    DrivableCameraDef def;          // drivableCameraPositions[car] (0x88)
    core::mat44f cameraMatrix;      // 0xa0
    core::vec3f currentOffset;      // 0xe0
    core::vec3f lookBackPoint;      // lookBackPoints[car] (0xf0)
    bool isWorldAligned = false;    // 0x108: read, not used by update
    float rotationChase = 0.0f;     // 0x10c
    float rotationDegrees = 60.0f;  // 0x110
    float rotationSpeed = 1.0f;     // 0x114
    float rotationAnimation = 0.0f; // 0x118
    float accGXMul = 0.4f;          // 0x11c
    float accGZMul = -0.2f;         // 0x120
    float chaseCamFilter = 3.0f;    // 0x124
    int chaseIndex = 0;             // 0x128

private:
    void updateChase(float dt, const DrivableCar& car, render::Camera& camera, DrivableCameraOut& out);
    void updateBonnet(const DrivableCar& car, render::Camera& camera, DrivableCameraOut& out);
    void updateBumper(const DrivableCar& car, render::Camera& camera, DrivableCameraOut& out);
    void updateDash(const DrivableCar& car, render::Camera& camera, DrivableCameraOut& out, float fov, float far);
    void updateLook(float dt, const DrivableCar& car, render::Camera& camera);
    void lookBack(const DrivableCar& car, render::Camera& camera);
};

} // namespace oac::app
