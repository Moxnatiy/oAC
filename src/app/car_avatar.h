#pragma once

// CarAvatar (acs.pdb, CarAvatar.obj): one car in the session — its nodes,
// its physics, its drivers. docs/functions/acs.md ("The car's 3D…",
// "CarAvatar"), docs/acs-port.md (this object is the first to move here:
// the rest of CarAvatar still lives in physics_session, session_view and
// camera_car_manager until its batch moves it).

#include "camera_car_manager.h"
#include "config/ini.h"
#include "core/math.h"
#include "driver_model.h"
#include "physics/car.h"
#include "render/scene.h"

#include <filesystem>

namespace oac::app {

// What CarAvatar::update reads of the Sim and its camera manager this frame.
struct CarAvatarFrame {
    float dt = 0.0f;
    CameraMode cameraMode = CameraMode::Start; // ACCameraManager::mode
    bool onBoard = false;                      // ACCameraManager::isCameraOnBoard(this)
    bool dash = false;                         // eDrivable's eDash on the focused car (this)
    core::mat44f worldMatrix;                  // physicsState.worldMatrix
    core::mat44f sceneCamera;                  // Sim::getSceneCamera()->matrix (DriverModel's cull)
};

class CarAvatar {
public:
    // CarAvatar::initCommonPostPhysics (0x1400d6190), the part read so far:
    // Documents' cfg/video.ini [ASSETTOCORSA] LOCK_STEER, HIDE_ARMS,
    // HIDE_STEER, all three when the section exists.
    void readVideoIni(const config::Ini* videoIni);
    // CarAvatar::initPhysics (0x1400d7660), its graphicSteerLockDegrees:
    // physics->steerLock, replaced by Documents' cfg/gameplay.ini
    // [STEER_ANIMATION] MAX_DEGREES when that is non-zero and smaller.
    void initGraphicSteerLock(const config::Ini* gameplayIni);
    // getGraphicSteerDeg (0x1400d34b0): (physicsState.steer /
    // physics->steerLock) · graphicSteerLockDegrees.
    float getGraphicSteerDeg() const;
    // update (0x1400db830), the 3D part after bodyTransform's matrix: the
    // steering wheel, the drivers' HR/LR and visibility; then the drivers'
    // own update (DriverModel is a game object of the CarAvatar). Not here
    // yet: updateInPitlaneState, the backfire, updateFromChannels (the
    // caller drains the queues), the event triggers, getAIState, ERS, skid
    // marks, the filtered speed.
    void update(const CarAvatarFrame& f);

    // acs.pdb fields (the ones these methods use).
    physics::Car* physics = nullptr;          // physics
    render::Node* bodyTransform = nullptr;    // bodyTransform ("BODYTR")
    render::Node* steerTransformHR = nullptr; // steerTransformHR ("STEER_TRANSFORM")
    core::mat44f orgSteerMatrix;              // orgSteerMatrix (CarLodManager::loadLod)
    float graphicSteerLockDegrees = 0.0f;     // graphicSteerLockDegrees
    bool lockVirtualSteer = false;            // lockVirtualSteer
    bool hideArmsInCockpit = false;           // hideArmsInCockpit
    bool hideSteer = false;                   // hideSteer
    bool isDriverHR = true;                   // isDriverHR (CarLodManager::updateLodVisibility)
    DriverModel* driverModel_HR = nullptr;    // driverModel_HR
    DriverModel* driverModel_LR = nullptr;    // driverModel_LR
};

} // namespace oac::app
