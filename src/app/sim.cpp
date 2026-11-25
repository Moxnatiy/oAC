#include "sim.h"

#include "camera_mode_start.h"
#include "ideal_line.h"
#include "model_boundaries.h"
#include "physics/session.h"
#include "skin_choice.h"
#include "start_game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

namespace oac::app {

bool Sim::load(SimContext& c) {
    // The context under the names this code had in main().
    const Options& opt = c.opt;
    const std::string& track = c.track;
    const std::string& layout = c.layout;
    const std::string& car = c.car;
    const std::string& skin = c.skin;
    const std::filesystem::path& documents = c.documents;
    const std::optional<BenchmarkView>& bench = c.bench;
    const std::optional<config::Ini>& raceIniData = c.raceIniData;
    const std::set<std::int32_t>& dlcKeys = c.dlcKeys;
    const std::vector<Session>& raceSessions = c.raceSessions;
    const VideoSettings& video = c.video;
    const bool fixedSetup = c.fixedSetup;
    const float overTimeMult = c.overTimeMult;
    const float escMenuFadeMS = c.escMenuFadeMS;
    const float disableShowMode = c.disableShowMode;
    gfx::Device* device = &c.device;
    gfx::Screen2D& screen = c.screen;
    ui::GUI& gui = c.gui;
    ui::TextureStore& guiTextures = c.guiTextures;
    SplashScreen& splash = c.splash;
    const std::function<void(float)>& presentSplash = c.presentSplash;
    core::CrtRandom& mainRng = c.mainRng;
    AsyncKeyState& asyncKeys = c.asyncKeys;
    double& gameNow = c.gameNow;
    RaceControlState& raceControl = c.raceControl;
    bool& isClosing = c.isClosing;
    EscMenu*& escMenu = c.escMenu;
    gfx::DebugView& view = c.view;
    core::vec3f& eye = c.eye;
    core::vec3f& lo = c.lo;
    core::vec3f& hi = c.hi;
    float& yaw = c.yaw;
    int& recordedFrames = c.recordedFrames;
    double& initDoneMs = c.initDoneMs;
    std::string& error = c.error;

    const double t0 = nowMS();
    app::SessionRequest request;
    request.root = opt.root;
    request.track = track;
    request.layout = layout;
    request.car = car;
    request.skin = skin;
    request.documents = documents;
    request.bench = bench ? &*bench : nullptr;
    // KunosSim's scene for the race session (the benchmark keeps the
    // debug view: its replay cars are drawn by parts there).
    if (!bench) request.graphics = screen.graphics();
    request.dlcKeys = dlcKeys;
    request.splashMessage = [&](const std::string& m) {
        splash.setCurrentMessage(m);
        presentSplash(1.0f);
    };
    // Sim::Sim (0x140192070): srand(ksGetSystemTime()) before
    // everything that draws — ksGetSystemTime is not read; the clock
    // here (the original's seed is the clock too: not reproducible).
    mainRng.srand(static_cast<std::uint32_t>(nowMS()));
    // Sim::Sim (0x140194529..): the SkyBox — its clouds draw on the main
    // thread's rand — before the scene graph and the RaceManager.
    if (!bench && screen.graphics()) skyBox = std::make_unique<render::SkyBox>(*screen.graphics(), raceIniData ? &*raceIniData : nullptr, mainRng);
    // RaceManager::initOffline: initLighting first, then Sim::loadTrack
    // (TrackAvatar's data/lighting.ini), then the cars.
    if (!bench && raceIniData) {
        sunAnimator = app::initLighting(*raceIniData, *screen.graphics());
        // Sim::loadTrack's TrackAvatar: its dynamic objects draw on the
        // main thread's rand here (initDynamicObjects, after init3D and
        // initPhysics — neither draws), before initOffline's wind and
        // skin draws; the models load with the scene below.
        trackAvatar.emplace(opt.root, track, layout);
        trackAvatar->drawDynamicObjects(mainRng);
        app::loadTrackLighting(trackAvatar->getDataFolder(), *screen.graphics());
    }
    // The physics of car 0 and the track (initOffline's physics side,
    // with the skin's draw in its place; in the original the track's
    // and the car's graphics load interleaved with it — here the
    // physics first, then the graphics, so log.txt's order differs).
    if (!bench && raceIniData && !car.empty()) {
        std::map<std::string, int> skinCounters; // initOffline's map<model, int>
        // The keyboard provider's GetAsyncKeyState: SDL's key state
        // (app/virtual_keys.h). --drive feeds the capture's inputs
        // instead: no provider.
        // The provider runs on the physics thread: it reads asyncKeys,
        // which the main loop fills each frame from the key script or SDL.
        physics::KeyboardCarControl::KeyDown keyDown;
        if (c.haveKeyScript || (opt.driveCapture.empty() && opt.screenshot.empty()))
            keyDown = [&asyncKeys](int vk) { return asyncKeys.isDown(vk); };
        physicsSession = app::PhysicsSession::create(opt.root, track, car, *raceIniData, documents / "cfg", mainRng,
                                                     [&] {
                                                         request.skin = app::chooseSkin(opt.root, car, skin, skinCounters, mainRng);
                                                         // Sim::addCar → CarAvatar's ctor: checkACD first.
                                                         app::CarAvatar::checkACD(opt.root, car, dlcKeys);
                                                     },
                                                     std::move(keyDown));
        if (!physicsSession) return false;
        // Sim::Sim's PhysicsAvatar (built before the RaceManager in the
        // original — here after the physics it wraps, so its log lines
        // come later).
        physicsAvatar = std::make_unique<app::PhysicsAvatar>(
            *physicsSession, opt.root, documents / "cfg", [] { return nowMS(); },
            [this](std::function<void()> f) { executeOnMainThread(std::move(f)); });
        physicsSession->setAvatar(physicsAvatar.get());
        // --controls-log: every 100th step, on the physics thread.
        if (opt.controlsLog) {
            app::PhysicsSession* ps = physicsSession.get();
            physicsAvatar->evOnStepCompleted.push_back([ps](const app::OnPhysicsStepCompleted&) {
                if (ps->stepCounter() % 100 != 0) return;
                const physics::Car& c = ps->car();
                std::printf("CONTROLS step %u: gas %.3f brake %.3f steer %.3f clutch %.3f gear %d locked %d speed %.2f km/h\n",
                            ps->stepCounter(), c.controls.gas, c.controls.brake, c.controls.steer, c.controls.clutch,
                            ps->car().drivetrain().currentGear - 1, c.isControlsLocked() ? 1 : 0, c.getSpeed() * 3.6f);
            });
        }
    }
    request.trackAvatar = trackAvatar ? &*trackAvatar : nullptr;
    session = app::loadSessionView(request);
    // TrackAvatar's ctor ends with the best-lap spline's length.
    if (trackAvatar && physicsSession)
        trackAvatar->setTrackLength(physicsSession->engine().trackAI.bestLapSpline.spline.length());
    if (!session) return false;
    if (!session->carNode) {
        physicsAvatar.reset();
        physicsSession.reset();
    }
    // CarAvatar's ctor: car.ini [GRAPHICS] USE_ANIMATED_SUSPENSIONS
    // (getInt) 0 → "USING PHYSICS DRIVEN SUSPENSIONS" and a
    // SuspensionAvatar; else SuspensionAnimator (not ported). Then
    // CarLodManager::loadLod's addModel(the car's model) — here after
    // the model is built, so the log lines come later than the original's.
    if (physicsSession && session->carRootNode) {
        const auto carIni = physicsSession->carDataIni("car.ini");
        if ((carIni ? carIni->getInt("GRAPHICS", "USE_ANIMATED_SUSPENSIONS").value_or(0) : 0) == 0) {
            std::printf("USING PHYSICS DRIVEN SUSPENSIONS\n");
            suspensionAvatar.emplace(*session->carRootNode);
            const auto susIni = physicsSession->carDataIni("suspensions.ini");
            // loadLod's suspensionAvatar->addModel(model), every LOD in turn.
            if (session->carLods)
                for (const app::CarLodDef& d : session->carLods->lods)
                    if (!d.nodes.empty()) suspensionAvatar->addModel(*d.nodes.front(), susIni ? &*susIni : nullptr);
        } else {
            std::printf("USING ANIMATED SUSPENSIONS\n");
            std::printf("WARNING: SuspensionAnimator is not ported\n");
        }
        // CarAvatar's CarFakeShadow on the Sim's CAR_SHADOWS node.
        const auto ambientIni = physicsSession->carDataIni("ambient_shadows.ini");
        fakeShadow.emplace(opt.root, car, *screen.graphics(), *session->carFakeShadowsNode, *session->carRootNode,
                           *session->carNode, carAvatar.physicsState, ambientIni ? &*ambientIni : nullptr);
    }
    // ACCameraManager::setMode(eStart) (DISABLE_SHOW_MODE 0): the start
    // camera around car 0.
    if (physicsSession) startCamera.emplace(opt.root, track, layout);
    // CarAvatar::initCameraCar (car 0's data/cameras.ini), Sim::
    // initHDRLevels, Sim's cameraFadeTime (its ctor).
    if (physicsSession) carCameras = app::initCameraCar(physicsSession->carDataIni("cameras.ini"));
    if (physicsSession) {
        // ACCameraManager's ctor: CameraOnBoard (0x1400c84e0) for car 0.
        const auto onboardIni = config::Ini::load((documents / "cfg" / "camera_onboard.ini").string());
        const auto managerIni = config::Ini::load((documents / "cfg" / "camera_manager.ini").string());
        const auto carIniData = physicsSession->carDataIni("car.ini");
        const auto viewIni = config::Ini::load((documents / "cfg" / "cars" / car / "view.ini").string());
        // CarAvatar::modelBoundaries (initPhysics: computeAAModelBoundaries
        // over collider.kn5's root).
        app::ModelBoundariesCoordinates bounds;
        if (const auto col = physics::loadKn5File(opt.root / "content" / "cars" / car / "collider.kn5"))
            bounds = app::computeModelBoundaries(*col);
        onBoardCamera.emplace(onboardIni ? &*onboardIni : nullptr, managerIni ? &*managerIni : nullptr,
                              carIniData ? &*carIniData : nullptr, viewIni ? &*viewIni : nullptr, bounds);
        // ACCameraManager's ctor: CameraDrivableManager (0x1400c4a80).
        const auto drivableIni = config::Ini::load((opt.root / "system" / "cfg" / "camera_drivable.ini").string());
        const auto chaseIni = config::Ini::load((opt.root / "system" / "cfg" / "chase_cam.ini").string());
        const auto dashIni = physicsSession->carDataIni("dash_cam.ini");
        drivableCamera.emplace(drivableIni ? &*drivableIni : nullptr, managerIni ? &*managerIni : nullptr,
                               onboardIni ? &*onboardIni : nullptr, carIniData ? &*carIniData : nullptr,
                               dashIni ? &*dashIni : nullptr, chaseIni ? &*chaseIni : nullptr, bounds);
        // Car 0's CarAvatar: its physics, nodes and drivers; initPhysics'
        // graphicSteerLockDegrees; initCommonPostPhysics' video.ini keys.
        carAvatar.physics = &physicsSession->car();
        carAvatar.physicsAvatar = physicsAvatar.get();
        carAvatar.physicsSession = physicsSession.get();
        carAvatar.initPhysicsInfo(physicsSession->car());
        carAvatar.attachTyreCompoundChannel();
        // The setup screen's compound was applied in PhysicsSession::
        // create, before this handler existed (the original queues it to
        // the physics thread, after the CarAvatar is built): taken here.
        for (int i = 0; i < 4; ++i) carAvatar.currentTyreCompoundIndex[i] = physicsSession->car().tyre(i).compound();
        if (carIniData) carAvatar.readGraphicsOffset(*carIniData);
        carAvatar.suspensionAvatar = suspensionAvatar ? &*suspensionAvatar : nullptr;
        // Sim::addCar: the car's PIT and START spawn indices = its index (0).
        carAvatar.spawnPositionIndices["PIT"] = 0;
        carAvatar.spawnPositionIndices["START"] = 0;
        carAvatar.bodyTransform = session->carNode;
        carAvatar.steerTransformHR = session->steerTransform;
        carAvatar.orgSteerMatrix = session->orgSteerMatrix;
        carAvatar.driverModel_HR = session->driverHR.get();
        carAvatar.driverModel_LR = session->driverLR.get();
        const auto gameplayIni = config::Ini::load((documents / "cfg" / "gameplay.ini").string());
        carAvatar.initGraphicSteerLock(gameplayIni ? &*gameplayIni : nullptr);
        const auto videoIni = config::Ini::load((documents / "cfg" / "video.ini").string());
        carAvatar.readVideoIni(videoIni ? &*videoIni : nullptr);
    }
    if (const auto li = config::Ini::load((opt.root / "system" / "cfg" / "lighting.ini").string())) {
        hdrMinExposure = li->getFloat("HDR", "MIN_EXPOSURE").value_or(0.0f);
        hdrMaxExposure = li->getFloat("HDR", "MAX_EXPOSURE").value_or(0.0f);
    }
    if (const auto fi = config::Ini::load((opt.root / "system" / "cfg" / "fades.ini").string()))
        cameraFadeTime = fi->getFloat("CHANGE_CAMERA_FADE", "MS").value_or(0.0f) * 0.00100000005f;
    // Sim::Sim: the scene camera (CameraForward: its CubeMapRenderer and
    // a 512 cube), then Sim::initCubemaps (0x14019451d).
    if (session->scene && screen.graphics()) {
        sceneCube = std::make_unique<app::SceneCubeMap>(*screen.graphics());
        app::initCubemaps(*sceneCube, documents / "cfg" / "video.ini");
    }
    // TrackAvatar::TrackAvatar's ideal line (0x1401c58de) under the
    // track node, laid on the track by Track::rayCast; the data folder
    // as loadTrackLighting takes it.
    if (physicsSession && screen.graphics())
        idealLine = app::addIdealLine(opt.root, physics::trackDataFolder(track, layout), *screen.graphics(),
                                      physicsSession->trackSurfaces(), *session->trackNode);
    // DrivingAssistManager (0x1400fbd90): Documents' cfg/assists.ini
    // [ASSISTS] IDEAL_LINE ≠ 0 (getInt: a missing key is 0).
    if (const auto assists = config::Ini::load((documents / "cfg" / "assists.ini").string()))
        assistIdealLine = assists->getInt("ASSISTS", "IDEAL_LINE").value_or(0) != 0;
    // CarAvatar::initCommonPostPhysics: CarAnimations on the car's body
    // node.
    if (physicsSession) {
        const auto wingIni = physicsSession->carDataIni("wing_animations.ini");
        carAnimations.emplace(opt.root, car, physicsSession->driverEyesPosition(), session->carNode,
                              wingIni ? &*wingIni : nullptr);
        // Then CarBrakeLights (0x1400d674e) on data/lights.ini.
        const auto lightsIni = physicsSession->carDataIni("lights.ini");
        brakeLights.emplace(lightsIni ? &*lightsIni : nullptr, session->carNode, *screen.graphics(), mainRng);
        // initOffline after the cars (their CarAvatars, the brake lights'
        // ksRand included) and RaceTimingServices: [WEATHER] NAME (when
        // the section exists) → Sim::applyCustomWeather — the clouds'
        // second generation draws on the main thread's rand here, as the
        // original's ("Update Clouds Generation" twice in log.txt).
        if (raceIniData && raceIniData->hasSection("WEATHER"))
            app::simApplyCustomWeather(weatherManager, raceIniData->getString("WEATHER", "NAME"), *screen.graphics(),
                                       skyBox.get(), mainRng);
        if (!opt.cloudsFile.empty() && skyBox) loadMeasuredClouds(opt.cloudsFile, *skyBox, raceIniData ? &*raceIniData : nullptr);
        // Sim::Sim's PitStop (0x140194818): the pit indicator at car
        // 0's PIT spawn (getSpawnPositionIndex: the map's default 0 →
        // AC_PIT_0) under the track node.
        const auto gameplayIni = config::Ini::load((documents / "cfg" / "gameplay.ini").string());
        pitStop.emplace(opt.root, *screen.graphics(), *session->trackNode, physicsSession->pitPosition(),
                        gameplayIni ? &*gameplayIni : nullptr);
        carAvatar.pitStop = &*pitStop; // sim->pitStop
    }
    if (!session->scene && !view.init(*device, session->geometry, &error)) {
        std::printf("ERROR: %s\n", error.c_str());
        return false;
    }
    // Camera: behind the car, along its +Z (the third row of its matrix).
    const core::mat44f& spawn = session->spawn;
    const core::vec3f carPos{spawn.M41, spawn.M42, spawn.M43};
    const core::vec3f carFwd{spawn.M31, spawn.M32, spawn.M33};
    eye = {carPos.x - carFwd.x * 7.0f, carPos.y + 2.5f, carPos.z - carFwd.z * 7.0f};
    yaw = std::atan2(carFwd.x, carFwd.z);
    // Bounds for the top view.
    lo = {1e30f, 1e30f, 1e30f};
    hi = {-1e30f, -1e30f, -1e30f};
    for (const auto& v : session->geometry.vertices) {
        lo = {std::fmin(lo.x, v.pos.x), std::fmin(lo.y, v.pos.y), std::fmin(lo.z, v.pos.z)};
        hi = {std::fmax(hi.x, v.pos.x), std::fmax(hi.y, v.pos.y), std::fmax(hi.z, v.pos.z)};
    }
    if (bench) {
        // ReplayManager::recordedFrames: taken as the cars' common frame count.
        recordedFrames = static_cast<int>(bench->replay.cars[0].frames.size());
        for (const auto& rc : bench->replay.cars) recordedFrames = std::min(recordedFrames, static_cast<int>(rc.frames.size()));
        if (opt.replayFrame < 0 || opt.replayFrame >= recordedFrames) {
            std::printf("ERROR: --replay-frame outside 0..%d\n", recordedFrames - 1);
            return false;
        }
    }
    // Sim::Sim: the camera manager (its fade from black), the race
    // manager (initOffline's sessions, setCurrentSession(0) on the
    // engine's clock, ksGetTime in ms).
    // (srand: at the top of loadSim.)
    cameraFade.emplace();
    raceManager.emplace(raceSessions, [] { return nowMS(); }, [&gameNow] { return gameNow; }, &*cameraFade, &mainRng);
    raceManager->overTimeMult = overTimeMult;
    if (physicsSession) {
        // The physics' share (setCurrentSession's penalty mode, the
        // race start's lambdas) and the cars: initOffline's timing
        // services and loadSessions' per-car lists. The car's guiName
        // (ui_car.json) is not read: the car's folder name.
        // Both reach the engine on the physics thread (PhysicsAvatar's
        // queued lambdas: the session info, lambda 910a5785).
        raceManager->setPhysicsPenaltyMode = [this](int m) {
            physicsSession->executeOnPhysicsThread([this, m] { physicsSession->engine().penaltyMode = m; });
        };
        raceManager->setPhysicsSessionStartTime = [this](double t) {
            physicsSession->executeOnPhysicsThread([this, t] { physicsSession->engine().setCurrentSessionStartTime(t); });
        };
        raceCars.emplace(*physicsSession, carAvatar, car);
        raceManager->attachCars(&*raceCars,
                                static_cast<int>(physicsSession->engine().trackTiming.sectorsNormalizedPositions.size()),
                                nowMS());
    }
    raceManager->setCurrentSession(0);
    // --drive: a capture's inputs from its respawn on (Options).
    if (physicsSession && !opt.driveCapture.empty()) {
        std::string err;
        driveLog = telemetry::ShmLog::load(opt.driveCapture, &err);
        if (!driveLog) {
            std::printf("ERROR: --drive: %s\n", err.c_str());
            return false;
        }
        driveInputs.emplace(*driveLog);
        driveDriver.emplace(*driveInputs);
        const std::uint32_t pre = static_cast<std::uint32_t>(opt.driveRespawnPacket + 300);
        // The original's start on our clock (rest_probe --race-start):
        // physicsTime of step n is the clock's start + 3 ms · n
        // (PhysicsDriveThread::run), the start known at step 1.
        if (opt.driveRaceStart)
            driveStart = opt.driveStartTimeMS - opt.drivePhysicsTime + 3.0 * static_cast<double>(opt.driveStartStep);
        std::printf("--drive: %s, respawn at step %u, inputs from packet %ld\n", opt.driveCapture.c_str(), pre + 1,
                    opt.driveRespawnPacket);
        // On the physics thread, before each step.
        const bool raceStart = opt.driveRaceStart;
        const long respawnPacket = opt.driveRespawnPacket;
        physicsAvatar->driveThread.beforeStep = [this, pre, raceStart, respawnPacket](std::uint32_t step, double physicsTime) {
            if (step == 1 && raceStart) {
                // The clock's origin is known once the first step runs.
                physicsSession->engine().setCurrentSessionStartTime(driveStart + (physicsTime - 3.0));
            }
            if (step <= pre) return;
            if (step == pre + 1) {
                std::printf("--drive: respawn at step %u\n", step);
                // On the physics thread already: the lambda's body.
                physics::goToSpawnPosition(physicsSession->car(), "PIT", physicsSession->spawnSet("PIT").at(0));
            }
            driveDriver->apply(physicsSession->car(), static_cast<std::int32_t>(respawnPacket + (step - pre - 1)));
        };
    }
    startingLights.emplace(guiTextures, mainRng);
    raceControl.restartCurrentSession = [this] { raceManager->restartCurrentSession(); };
    raceControl.skipCurrentSession = [this] { raceManager->skipCurrentSession(); };
    raceControl.shutdown = [&isClosing] { isClosing = true; };
    // Sim::Sim builds the ESC menu and adds it to the GUI; at its end
    // (0x140194b03) the menu is shown when no replay is loaded and
    // DISABLE_SHOW_MODE is 0 (the start camera, eStart, is not ported).
    app::EscMenu::Inputs menuIn;
    menuIn.screenWidth = video.width;
    menuIn.screenHeight = video.height;
    menuIn.fixedSetup = fixedSetup;
    menuIn.raceControl = &raceControl;
    menuIn.shutdown = raceControl.shutdown;
    const std::filesystem::path docs = documents;
    menuIn.startGame = [this, docs, &escMenu] {
        app::StartGameCalls calls;
        calls.unlockCar0 = [this] {
            if (physicsSession) carAvatar.setControlsLock(false);
        };
        // ACCameraManager::loadPreviousSessionUserCamera (0x1400337e0):
        // mode = persistanceCameraMode.lastCameraMode — the ctor's
        // eCockpit, then Documents' cfg/camera_manager.ini [LAST_CAMERA]
        // MODE (and DRIVABLE_MODE for the chase cameras). eCar sets the
        // scene camera's nearPlane 0.05f (0x3d4ccccd). Only eCar is
        // ported: another mode is reported and eCar stands in for it.
        calls.loadPreviousSessionUserCamera = [this, docs] {
            int mode = 0, drivableMode = 0; // the ctor's {eCockpit, eChase}
            if (const auto cm = config::Ini::load((docs / "cfg" / "camera_manager.ini").string())) {
                mode = cm->getInt("LAST_CAMERA", "MODE").value_or(0);
                drivableMode = cm->getInt("LAST_CAMERA", "DRIVABLE_MODE").value_or(0);
            }
            // CameraDrivableManager::setCurrentCamera(lastDrivableCameraMode),
            // then the mode with setMode's per-mode work. eCockpit,
            // eDrivable and eCar are ported; another mode is reported
            // and eCar stands in for it.
            if (drivableCamera) drivableCamera->setCurrentCamera(drivableMode);
            if (mode == static_cast<int>(app::CameraMode::Cockpit) && onBoardCamera) {
                cameraMode = app::CameraMode::Cockpit;
                lastDrivingMode = app::CameraMode::Cockpit;
                return;
            }
            if (mode == static_cast<int>(app::CameraMode::Drivable) && drivableCamera) {
                cameraMode = app::CameraMode::Drivable;
                lastDrivingMode = app::CameraMode::Drivable;
                return;
            }
            if (mode != static_cast<int>(app::CameraMode::Car))
                std::printf("WARNING: camera mode %d (camera_manager.ini LAST_CAMERA) is not ported; the car cameras (F6) stand in\n",
                            mode);
            cameraMode = app::CameraMode::Car;
            sceneNearPlane = 0.0500000007f;
        };
        app::startGame(escMenu->setupState, *cameraFade, *raceManager, *escMenu, &*raceManager, calls);
    };
    menuIn.escMenuFadeMS = escMenuFadeMS;
    escMenu = new app::EscMenu(&gui, menuIn);
    gui.addControl(escMenu);
    escMenu->setVisible(!bench && disableShowMode == 0.0f);
    // Sim::Sim's end (the call at 0x140195213): PhysicsAvatar::
    // startPhysics — the physics thread runs from here.
    if (physicsAvatar) physicsAvatar->startPhysics();
    // Sim::onPostLoad (0x14019e020): unless the game is closing,
    // initStaticCubemap — its model is loaded here (log.txt's LOADING
    // MODEL before TIME TO INIT); its six faces are drawn at the first
    // scene frame (ours draws only inside a frame), from what the
    // original has at this point: the scene camera's matrix is still
    // Camera's ctor identity — measured (tools/ac_camera_probe
    // --watch, captures/camwatch: the identity from the camera's
    // creation until the first update after loading) — and the lighting
    // before any frame's update (kept here).
    if (sceneCube && !isClosing) {
        if (auto m = app::loadStaticCubemapModel(opt.root, track, *screen.graphics())) staticCubemapModel.emplace(std::move(*m));
        postLoadLighting = screen.graphics()->lightingSettings;
    }
    splash.onLoaded();
    initDoneMs = nowMS();
    std::printf("TIME TO INIT: %f\n", initDoneMs - t0);
    return true;
}

} // namespace oac::app
