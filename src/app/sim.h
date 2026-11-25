#pragma once

// Sim (acs.exe 1.16.4, sim.obj; acs.pdb Sim): the session's root object —
// the track, the cars, the physics, the cameras, the game objects of the
// session. docs/acs-port.md ("sim.obj"): its code is moving here out of
// main.cpp step by step; this first step holds its state (the fields main()
// used to keep as locals, under the names main.cpp still uses) and its
// main-thread channel.
//
// The fields' order is their destruction's reverse: the PhysicsAvatar (its
// thread joined in its destructor) is declared after everything that thread
// touches — the physics session, the --drive inputs, the CarAvatar (its
// compound channel), chFunctions.

#include "camera_car_manager.h"
#include "camera_drivable_manager.h"
#include "camera_fade.h"
#include "camera_mode_start.h"
#include "camera_on_board.h"
#include "car_animations.h"
#include "car_avatar.h"
#include "car_brake_lights.h"
#include "car_fake_shadow.h"
#include "concurrent_queue.h"
#include "physics_avatar.h"
#include "physics_race_cars.h"
#include "physics_session.h"
#include "pit_stop.h"
#include "race_manager.h"
#include "render/scene_kn5.h"
#include "render/shadow_maps.h"
#include "render/sky_box.h"
#include "session_view.h"
#include "sim_cubemaps.h"
#include "starting_lights.h"
#include "sun_animator.h"
#include "suspension_avatar.h"
#include "telemetry/recorded_driver.h"
#include "telemetry/shm_log.h"
#include "track_avatar.h"
#include "weather_manager.h"

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace oac::app {

class Sim {
public:
    // Sim::executeOnMainThread (0x140199240): into chFunctions, from any
    // thread (the physics thread's PhysicsAvatar lambdas).
    void executeOnMainThread(std::function<void()> f) { chFunctions.push(std::move(f)); }
    // Sim::update (0x14019ef90), its drain of chFunctions: after the
    // connected-cars count and before CarNodeSorter::sort, every queued
    // function until the channel is empty.
    void runMainThreadFunctions() { chFunctions.drain(); }

    ConcurrentFunctionQueue chFunctions; // 0x288 (BufferedChannel<std::function<void()>>)

    // Sim::Sim's ACCameraManager (its fade), the RaceManager, the start
    // lights.
    std::optional<CameraFade> cameraFade;
    std::optional<RaceManager> raceManager;
    std::optional<StartingLights> startingLights;
    std::optional<SessionView> session;
    std::optional<SunAnimator> sunAnimator;
    WeatherManager weatherManager;          // Sim::Sim's WEATHER_MANAGER game object
    std::optional<TrackAvatar> trackAvatar; // Sim::track (Sim::loadTrack)
    std::unique_ptr<PhysicsSession> physicsSession;
    std::optional<PhysicsRaceCars> raceCars; // what RaceManager reads of car 0
    std::optional<telemetry::ShmLog> driveLog; // --drive (ours)
    std::optional<telemetry::RecordedControls> driveInputs;
    std::optional<telemetry::RecordedDriver> driveDriver;
    double driveStart = 0.0;
    // Car 0's CarAvatar (Sim::cars[0]).
    CarAvatar carAvatar;
    // Sim::physicsAvatar: after everything its thread touches.
    std::unique_ptr<PhysicsAvatar> physicsAvatar;
    // ACCameraManager's mode, its eStart / eCar / eCockpit / eDrivable
    // objects for car 0 and the scene cameras they write.
    std::optional<CameraModeStart> startCamera;
    std::optional<StartCameraOut> startCameraOut;
    CameraMode cameraMode = CameraMode::Start;
    std::vector<CameraCarDefinition> carCameras; // CarAvatar::initCameraCar
    CameraCarManager cameraCar;
    std::optional<CarCameraOut> carCameraOut;
    // Sim::initHDRLevels: system/cfg/lighting.ini [HDR] MIN_EXPOSURE,
    // MAX_EXPOSURE (the ctor's 0 and 10000 when the file is not opened).
    float hdrMinExposure = 0.0f, hdrMaxExposure = 10000.0f;
    // Sim::cameraFadeTime (+0x224): system/cfg/fades.ini
    // [CHANGE_CAMERA_FADE] MS · 0.001f (0x3a83126f); 0 when not opened.
    float cameraFadeTime = 0.0f;
    // The scene camera's nearPlane as setMode leaves it (eCar: 0.05f).
    float sceneNearPlane = 0.1f;
    bool f6WasDown = false; // ours: F6's edge (WM_KEYDOWN repeats are not)
    std::optional<CameraOnBoard> onBoardCamera;
    std::optional<CameraDrivableManager> drivableCamera; // eDrivable
    render::Camera drivableCam;           // the scene camera eDrivable writes
    DrivableCameraOut drivableOut;        // and its fov, planes, splits
    CameraMode lastDrivingMode = CameraMode::Cockpit; // ACCameraManager::lastDrivingMode
    render::Camera onBoardCam;
    bool f1WasDown = false;
    core::mat44f sceneCameraMatrix; // the scene camera's matrix of the last frame drawn
    std::optional<CarAnimations> carAnimations;
    std::optional<CarBrakeLights> brakeLights;
    std::optional<PitStop> pitStop;                     // Sim::pitStop
    std::optional<SuspensionAvatar> suspensionAvatar;   // CarAvatar::suspensionAvatar
    std::optional<CarFakeShadow> fakeShadow;            // the car's CarFakeShadow
    render::Node* idealLine = nullptr; // TrackAvatar::idealLine (owned by the track node)
    bool assistIdealLine = false;      // DrivingAssistManager::idealLine (+0x60)
    // CarAvatar::updateInPitlaneState's input: each tyre's copied
    // SurfaceDef isPitlane (physicsState.tyreSurfaceDef).
    std::array<bool, 4> tyrePitlane{};
    std::unique_ptr<render::ShadowMaps> shadowMaps; // the scene camera's (CameraForward ← CameraShadowMapped)
    std::unique_ptr<render::SkyBox> skyBox;
    // CameraForward's cube map (Sim::initCubemaps), and the static cube
    // map's model (Sim::initStaticCubemap) until its draw.
    std::unique_ptr<SceneCubeMap> sceneCube;
    std::optional<render::Kn5Scene> staticCubemapModel;
    std::optional<render::LightingSettings> postLoadLighting; // the lighting at Sim::onPostLoad
};

} // namespace oac::app
