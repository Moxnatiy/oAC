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

// acs.pdb CarPhysicsInfo (0x140): what CarAvatar::initPhysics (0x1400d7660)
// copies once out of the physics car. Filled so far: steerLock, maxGear,
// minHeightM, powerClassIndex; the rest is written by initPhysics' part
// not ported yet (left at these values).
struct CarPhysicsInfo {
    float steerLock = 0.0f;                  // 0x0: Car::steerLock
    int maxGear = 0;                         // 0x4: drivetrain.gears.size() − 2
    float caster = 0.0f;                     // 0x8: not filled yet
    float tyreRadius[4] = {};                // 0xc: not filled yet
    float tyreWidth[4] = {};                 // 0x1c: not filled yet
    float totalMass = 0.0f;                  // 0x2c: not filled yet
    float bodyMass = 0.0f;                   // 0x30: not filled yet
    float unsprungWeights[4] = {};           // 0x34: not filled yet
    std::vector<physics::WingData> wingData; // 0x48: not filled yet
    float maxTorqueNM = 0.0f;                // 0x60: not filled yet
    float maxPowerW = 0.0f;                  // 0x64: not filled yet
    float bumpStopsUp[4] = {};               // 0x68: not filled yet
    float bumpStopsDn[4] = {};               // 0x78: not filled yet
    double maxFuel = 0.0;                    // 0x88: not filled yet
    core::vec3f ridePickupPoint[2]{};        // 0x90: not filled yet
    core::vec3f susBasePos[4]{};             // 0xa8: not filled yet
    std::vector<std::string> tyreCompounds;  // 0xd8: not filled yet
    float minHeightM = 0.0f;                 // 0xf0: setupManager.minimumHeight_m
    float wheelAngularInertia[4] = {};       // 0xf4: not filled yet
    float kpi[2] = {};                       // 0x104 (KPI): not filled yet
    float maxTurboBoost = 0.0f;              // 0x10c: not filled yet
    int turboCount = 0;                      // 0x110: not filled yet
    float kersMaxJ = 0.0f, ersMaxJ = 0.0f;   // 0x114, 0x118: not filled yet
    float powerClassIndex = 0.0f;            // 0x11c: Car::powerClassIndex
    bool hasKERS = false, hasERS = false, hasCockpitERSRecovery = false, hasCockpitERSDeliveryProfile = false;
    bool hasCockpitEngineBrake = false, hasCockpitERSMguHMode = false, hasDRS = false; // 0x120..0x126: not filled yet
    int engineBrakeSettingsCount = 0, ersPowerControllerCount = 0, engineDamageRPM = 0; // 0x128..0x130: not filled yet
    bool hasAdjustableTurbo = false;         // 0x134: not filled yet
};

class CarAvatar {
public:
    // CarAvatar::initPhysics' physicsInfo, the filled part (main thread,
    // before the physics thread starts).
    void initPhysicsInfo(physics::Car& car);
    // setNewPhysicsState (0x1400da420): for guid ≠ 0 the new steer, gas and
    // brake are filtered towards the old by k = clamp(dt · 10.0f, 0, 1)
    // ((new − old) · k + old); then the whole state is copied in.
    void setNewPhysicsState(physics::CarPhysicsState s, float dt);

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
    // physics (the Car): set in initPhysics; after the physics thread
    // starts, only code queued onto that thread may touch it.
    physics::Car* physics = nullptr;
    physics::CarPhysicsState physicsState;    // 0x268: PhysicsAvatar::update, once per frame
    CarPhysicsInfo physicsInfo;               // 0xe40
    std::vector<physics::WingState> wingsStatus; // 0xfa0
    int guid = 0;                             // 0x1158: the car's index (car 0: the player)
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
