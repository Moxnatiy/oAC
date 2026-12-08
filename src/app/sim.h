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

#include "app_options.h"
#include "benchmark.h"
#include "camera_car_manager.h"
#include "camera_drivable_manager.h"
#include "camera_fade.h"
#include "camera_mode_start.h"
#include "camera_mouse_control.h"
#include "camera_on_board.h"
#include "car_animations.h"
#include "car_audio_fmod.h"
#include "car_avatar.h"
#include "json_output_file.h"
#include "car_brake_lights.h"
#include "car_fake_shadow.h"
#include "car_mirror_manager.h"
#include "mirror_texture_renderer.h"
#include "virtual_mirror_renderer.h"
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
#include "esc_menu.h"
#include "gfx/debug_view.h"
#include "ksgame/game.h"
#include "ksgame/keyboard_manager.h"
#include "kscommon/trigger.h"
#include "ui/gui.h"
#include "gfx/device.h"
#include "gfx/screen2d.h"
#include "race_control_state.h"
#include "splash_screen.h"
#include "ui/gui.h"
#include "video_settings.h"
#include "virtual_keys.h"
#include "weather_manager.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <set>
#include <string>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace oac::app {

// What Sim::Sim reaches outside the Sim: the Game's window, screen and GUI,
// the splash screen, wWinMain's settings (race.ini, video, the DLC keys),
// the main thread's rand, and our instruments (options, the debug view).
struct SimContext {
    const Options& opt;
    const std::string& track;
    const std::string& layout;
    const std::string& car;
    const std::string& skin;
    const std::filesystem::path& documents;
    const std::optional<BenchmarkView>& bench;
    const std::optional<ks::INIReader>& raceIniData;
    const std::set<std::int32_t>& dlcKeys;
    const std::vector<Session>& raceSessions;
    const VideoSettings& video;
    bool fixedSetup;
    float overTimeMult;
    float escMenuFadeMS;
    float disableShowMode;
    bool haveKeyScript;
    gfx::Device& device;
    gfx::Screen2D& screen;
    ui::GUI& gui;
    ui::TextureStore& guiTextures;
    SplashScreen& splash;
    std::function<void(float)> presentSplash;
    core::CrtRandom& mainRng;
    AsyncKeyState& asyncKeys;
    double& gameNow;
    RaceControlState& raceControl;
    bool& isClosing;
    EscMenu*& escMenu;
    // Ours: the debug view (the benchmark's) and its free camera.
    gfx::DebugView& view;
    core::vec3f& eye;
    core::vec3f& lo;
    core::vec3f& hi;
    float& yaw;
    int& recordedFrames;
    double& initDoneMs;
    std::string& error;
};

// One frame's inputs to the Sim's updates (Game::onIdle's): dt, the ESC
// menu's visibility, F6 / F1 held (the key script's or the window's), and
// what the updates reach outside the Sim.
struct SimFrame {
    float dt = 0.0f;
    bool menuOpen = false;
    render::GraphicsManager* graphics = nullptr;
    core::CrtRandom* mainRng = nullptr;
    double* gameNow = nullptr;
    RaceControlState* raceControl = nullptr;
    // The render walk's: SIM_SCREEN's render (SimScreen::render 0x140188610
    // → Sim::renderScene) as main draws the frame's scene (its camera
    // options and the screen are main's).
    std::function<void(float)> renderSimScreen;
    // The renderHUD walk's: a node's 2D draws onto the screen, in walk order.
    std::function<void(const ui::DrawList&)> drawHUD;
    float screenWidth = 0.0f; // video.ini WIDTH (StartingLights::renderHUD)
};

class Sim : public ksgame::IKeyEventListener {
public:
    // Sim::Sim (0x140192070) with RaceManager::initOffline's share, built
    // after the splash's first frame (SplashScreen::postRender 0x1401a0e50);
    // false after printing the error.
    bool load(SimContext& c);
    // The Sim's game objects in the GameObject tree, under `sim` (the Sim's
    // own node), in the order the original adds them (docs/functions/
    // ksGame.md, "What the tree holds"): each a GameObjectProxy whose update
    // is one of the update* below. Game::update walks them once per frame
    // with deltaT > 0, `frame` pointing at the frame's inputs.
    // `carName`: car 0's folder; `documents`: Documents/Assetto Corsa
    // (CarAudioFMOD's audio.ini).
    void addGameObjects(ksgame::Game& game, ksgame::GameObject& sim, const std::string& trackName,
                        const std::string& carName, const std::filesystem::path& documents);
    // CarAvatar::initCommonPostPhysics' CarAudioFMOD (the CAR_AVATAR node's
    // child "CARAUDIO"); null without an audio engine or the car's bank.
    CarAudioFMOD* carAudio = nullptr;
    // The game's AudioEngine (Game +0x148, which the cameras reach through
    // their game field for setListener); null without one. Set by
    // addGameObjects.
    audio::AudioEngine* audioEngine = nullptr;
    // Sim::onKeyDown (0x14019a940), a KeyboardManager listener (Sim::Sim's
    // addGodListener, 0x1401944df): each WM_KEYDOWN before Game::onIdle,
    // auto-repeats included. Ported: F6 and F1. Sim::onKeyChar is
    // GameObject's empty body (0x140017870).
    void onKeyDown(const ksgame::OnKeyEvent& e) override;
    void onKeyChar(unsigned int) override {}
    // After the walk: the ESC menu's lock (GUI::render's ESCMenu::render)
    // and the race control screen's copy (ours).
    void afterUpdate(const SimFrame& f);
    const SimFrame* frame = nullptr;
    // Sim::renderScene: the scene camera from ACCameraManager's mode
    // (eDrivable, eCockpit, eCar, eStart; ours: --camera's fixed one, and
    // the free camera at `eye` looking along `fwd` otherwise or with
    // `freeCamera`), CarLodManager::updateLodVisibility against it, then the
    // pass handed to the screen: the world matrices, the shadow maps, the
    // static cube map's one draw, the cube map, the main pass.
    void renderScene(gfx::Screen2D& screen, float aspect, bool freeCamera, const FixedCamera* fixedCamera,
                     const core::vec3f& eye, const core::vec3f& fwd);

    // Each game object's update as ported (the proxies' bodies).
    void updatePhysicsAvatar(float dt);
    void updateRaceManager(float dt);
    void updateSunAnimator(float dt);
    void updateTrackAvatar(float dt);
    void updateCarAvatar(float dt);
    void updateSuspensionAvatar();
    void updateCarMirrorManager();
    void updateCarAnimations(float dt);
    void updateCarBrakeLights(float dt);
    void updateCameraManager(float dt);
    void updatePitStop(float dt);
    void updateDrivingAssists();
    void updateVirtualMirror();
    // STARTING_LIGHTS' renderHUD through frame->drawHUD.
    void renderStartingLightsHUD();
    // RACE_MANAGER's renderHUD through frame->drawHUD.
    void renderRaceManagerHUD();
    const EscMenu* simEscMenu = nullptr; // sim->escMenu (the context's, kept for renderHUD)

    // Sim::executeOnMainThread (0x140199240): into chFunctions, from any
    // thread (the physics thread's PhysicsAvatar lambdas).
    void executeOnMainThread(std::function<void()> f) { chFunctions.push(std::move(f)); }
    // Sim::update (0x14019ef90), the ACS_SIM node's update, in its order
    // (docs/functions/acs.md, "Sim::update"): the benchmark's GUI off, the
    // connected cars counted, the main-thread functions, CarNodeSorter::sort,
    // the console's keyboard switch, stepPhysicsEvent, the
    // FormRenderStats figures and the CPU warning, the cars' audio
    // listeners, the change-camera action, the replay's play state (not
    // ported).
    void update(float dt);
    // Sim::shutdown (0x14019e9e0; the ACS_SIM node's, last in the shutdown
    // walk): GameScreen::shutdown and ESCMenu::onShutdown (not ported),
    // writeOutputJson, the user FF gain into cfg/user_ff.ini (not ported).
    void shutdown();
    // writeOutputJson (0x14019f950): the Sim's first JsonOutputFile child →
    // writeOutputFile.
    void writeOutputJson();
    // setMode(eCockpit, false, false) (ACCameraManager::setMode 0x1400340d0)
    // as F1 and Sim::update's change-camera action call it.
    void setModeCockpit();
    // The tail of ACCameraManager::setMode (0x1400341ad's switch on the new
    // mode): eCockpit → currentGlobalCameraIndex 0; eDrivable → the
    // drivable camera's currentMode + 1 (eChase2); eTrack / eOnBoardFree
    // (CameraTrack: not ported) → the track set + 6 / the track camera
    // count + 6; eCar, eFree leave it.
    void setModeGlobalCameraIndex();
    // FormRenderStats' figures (acs.pdb ksgui::FormRenderStats +0x1b8..
    // +0x1c8): the form itself is not ported, Sim::update writes them.
    struct RenderStats {
        float cpuTime = 0.0f;             // +0x1b8
        float simulationOccupancy = 0.0f; // +0x1bc
        float renderAudioTime = 0.0f;     // +0x1c0
        float physicsLate = 0.0f;         // +0x1c4
        float fmodUpdateUsage = 0.0f;     // +0x1c8
    };
    RenderStats renderStats;
    int connectedCarsCount = 0;           // +0x1fc
    ks::Trigger changingCameraTrigger;    // +0x270
    bool audioPerformanceSpew = false;    // +0x202: who sets it is not read
    // Sim::Sim's benchmarkMode (the global 0x141559c12): ours, bench.
    bool benchmarkMode = false;
    ksgame::Game* game_ = nullptr;        // GameObject::game
    ui::GUI* gui_ = nullptr;              // game->gui (+0x180)
    // SystemMessage::addMessage(title, text, eDefault) (0x1401b61c0, not
    // ported): stdout.
    void systemMessage(const std::string& title, const std::string& text);
    // Sim::update (0x14019ef90), its drain of chFunctions: after the
    // connected-cars count and before CarNodeSorter::sort, every queued
    // function until the channel is empty.
    void runMainThreadFunctions() { chFunctions.drain(); }
    // Sim::stepPhysicsEvent (0x14019ebd0), Sim::update's call at 0x14019f1db
    // (after the drain, CarNodeSorter::sort and the console's keyboard
    // switch): every event popped from PhysicsEngine::eventQueue; type
    // 0 → the evOnCollisionEvent handlers, then, for a car index in range,
    // its CarAudioFMOD's onCarHit; out of range prints "ERROR: Trying to
    // send a collision to car out of bounds: %d cars: %u".
    void stepPhysicsEvent();
    // Sim::update's audio block (0x14019f39d–0x14019f64c), after the
    // FormRenderStats lines that follow stepPhysicsEvent: with the game's
    // AudioEngine (game +0x148) present, every connected car's distance to
    // the listener (AudioEngine::listenerDistance of bodyMatrix's
    // translation, CarAvatar +0x254..+0x25c) into a Sim::CarItemCmp
    // {car, dist}; std::sort by dist ascending (the lambda: a.dist < b.dist,
    // read in _Insertion_sort 0x14032b240); then in that order each car's
    // CarAudioFMOD gets listenerPriority = the count of earlier cars not in
    // the pit (+0x4a8, 0x14019f5ea) and listenerDistance = its dist minus
    // the previous car's (+0x4ac, 0x14019f604; 0 before the first: XMM6).
    // AudioEngine::getPerformanceStats (0x14019f638) feeds FormRenderStats
    // only (not ported).
    void updateCarAudioListeners();
    // acs.pdb CollisionEvent (0x2c), Sim::evOnCollisionEvent's argument.
    struct CollisionEvent {
        int carIndex = 0;                    // 0x0: (uint)param1
        float normalForce = 0.0f;            // 0x4: param2 (the contact depth)
        core::vec3f pos;                     // 0x8: vParam1
        core::vec3f normal;                  // 0x14: vParam2
        float impactAngle = 0.0f;            // 0x20: param3
        float relativeSpeed = 0.0f;          // 0x24: param4
        std::uint32_t colliderCategory = 0;  // 0x28: ulParam0
    };
    // Sim::evOnCollisionEvent (+0xa8, Event<CollisionEvent>): who subscribes
    // is not read (docs/not-ported.md); empty here.
    std::vector<std::function<void(const CollisionEvent&)>> evOnCollisionEvent;

    ConcurrentFunctionQueue chFunctions; // 0x288 (BufferedChannel<std::function<void()>>)

    // Sim::Sim's ACCameraManager (its fade), the RaceManager, the start
    // lights.
    std::optional<CameraFade> cameraFade;
    std::optional<RaceManager> raceManager;
    std::optional<JsonOutputFile> jsonOutputFile; // the Sim's "JSON_OUTPUT_FILE" child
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
    // ACCameraManager::currentGlobalCameraIndex (+0xdc): 0 from the ctor
    // (0x140031270); setMode's tail writes it. CarNodeSorter::sort compares
    // it with each car's guid.
    int currentGlobalCameraIndex = 0;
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
    std::optional<CameraOnBoard> onBoardCamera;
    std::optional<CameraDrivableManager> drivableCamera; // eDrivable
    render::Camera drivableCam;           // the scene camera eDrivable writes
    DrivableCameraOut drivableOut;        // and its fov, planes, splits
    CameraMode lastDrivingMode = CameraMode::Cockpit; // ACCameraManager::lastDrivingMode
    render::Camera onBoardCam;
    core::mat44f sceneCameraMatrix; // the scene camera's matrix of the last frame drawn
    // The original has one scene camera every mode writes; eFree moves it
    // from where the last mode left it. Ours: the camera of the last frame
    // drawn (renderScene), which CameraMouseControl moves in eFree.
    render::Camera sceneCamera;
    // Sim::allowFreeCamera (+0x200): Sim::Sim's system/cfg/assetto_corsa.ini
    // [CAMERA] ALLOW_FREE_CAMERA > 0 — F7's eFree.
    bool allowFreeCamera = false;
    // ACCameraManager::mouseControl: its eFree object (the CAMERA_MANAGER
    // node's child "MOUSE"), active while eFree and the window has focus.
    CameraMouseControl* mouseControl = nullptr;
    bool cinematicCameras = false;       // video_editing.ini's choice (CinematicFreeCamera instead)
    gfx::Device* device = nullptr;       // the window (RenderWindow::hasFocus, GetCursorPos)
    std::filesystem::path installRoot;   // the install (the original's working directory)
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
    // The mirrors (acs.md "The mirrors"): Sim::mirrorTextureRenderer
    // (+0x180), Sim::virtualMirrorRenderer (+0x280), car 0's
    // CarMirrorManager (CarAvatar::initMirrorMaterials).
    std::unique_ptr<MirrorTextureRenderer> mirrorTextureRenderer;
    std::unique_ptr<VirtualMirrorRenderer> virtualMirrorRenderer;
    std::optional<CarMirrorManager> carMirrorManager;
    // The main thread's GetAsyncKeyState (VirtualMirrorRenderer::update's F11).
    AsyncKeyState* asyncKeys = nullptr;
};

} // namespace oac::app
