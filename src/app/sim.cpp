#include "sim.h"

#include "camera_mode_start.h"
#include "game_object_proxy.h"
#include "gfx/camera.h"
#include "ideal_line.h"
#include "kgl/kgl.h"
#include "render/camera_pass.h"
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
    const std::optional<ks::INIReader>& raceIniData = c.raceIniData;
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
    gui_ = &gui;
    benchmarkMode = bench.has_value();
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

    // Sim::Sim's INIReader::clearCache (0x14019233f), right after the
    // fields' initialisation: every file read again from here.
    ks::INIReader::clearCache();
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
    this->asyncKeys = &asyncKeys;
    this->device = device;
    installRoot = opt.root;
    // Sim::Sim's system/cfg/assetto_corsa.ini (its INIReader at 0x140192070's
    // local_308): [CAMERA] ALLOW_FREE_CAMERA > 0 → allowFreeCamera (+0x200,
    // false before the read).
    if (const auto acIni = ks::INIReader::open((opt.root / "system" / "cfg" / "assetto_corsa.ini").string()))
        allowFreeCamera = acIni->getInt("CAMERA", "ALLOW_FREE_CAMERA") > 0;
    // ACCameraManager::ACCameraManager (0x140031270): Documents'
    // cfg/video_editing.ini (INIReaderDocuments) ready, with a
    // [CINEMATIC_CAMERAS] section and ACTIVE ≠ 0 → a CinematicFreeCamera
    // (not ported), else the CameraMouseControl.
    if (const auto ve = ks::INIReader::open((c.documents / "cfg" / "video_editing.ini").string()))
        cinematicCameras = ve->hasSection(u"CINEMATIC_CAMERAS") && ve->getInt("CINEMATIC_CAMERAS", "ACTIVE") != 0;
    // Sim::Sim (0x140192c7e), after the SkyBox, initSceneGraph and the
    // WarningReporter: with Documents' cfg/video.ini ready and [MIRROR]
    // SIZE ≠ 0, the MirrorTextureRenderer (its camera takes the scene
    // camera's SkyBox).
    if (!bench && screen.graphics()) {
        const auto videoIni = ks::INIReader::open((documents / "cfg" / "video.ini").string());
        if (videoIni && videoIni->getInt("MIRROR", "SIZE") != 0) {
            const auto acIni = ks::INIReader::open((opt.root / "system" / "cfg" / "assetto_corsa.ini").string());
            std::function<void(const render::RenderContext&)> sky;
            if (skyBox) sky = [this](const render::RenderContext& ctx) { skyBox->render(ctx); };
            mirrorTextureRenderer = std::make_unique<MirrorTextureRenderer>(*screen.graphics(), &*videoIni,
                                                                            acIni ? &*acIni : nullptr, std::move(sky));
        }
    }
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
    request.carAvatar = &carAvatar;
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
        if ((carIni ? carIni->getInt("GRAPHICS", "USE_ANIMATED_SUSPENSIONS") : 0) == 0) {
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
        const auto onboardIni = ks::INIReader::open((documents / "cfg" / "camera_onboard.ini").string());
        const auto managerIni = ks::INIReader::open((documents / "cfg" / "camera_manager.ini").string());
        const auto carIniData = physicsSession->carDataIni("car.ini");
        const auto viewIni = ks::INIReader::open((documents / "cfg" / "cars" / car / "view.ini").string());
        // CarAvatar::modelBoundaries (initPhysics: computeAAModelBoundaries
        // over collider.kn5's root).
        app::ModelBoundariesCoordinates bounds;
        if (const auto col = physics::loadKn5File(opt.root / "content" / "cars" / car / "collider.kn5"))
            bounds = app::computeModelBoundaries(*col);
        onBoardCamera.emplace(onboardIni ? &*onboardIni : nullptr, managerIni ? &*managerIni : nullptr,
                              carIniData ? &*carIniData : nullptr, viewIni ? &*viewIni : nullptr, bounds);
        // ACCameraManager's ctor: CameraDrivableManager (0x1400c4a80).
        const auto drivableIni = ks::INIReader::open((opt.root / "system" / "cfg" / "camera_drivable.ini").string());
        const auto chaseIni = ks::INIReader::open((opt.root / "system" / "cfg" / "chase_cam.ini").string());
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
        // CarAvatar's ctor: unixName (+0x138) and currentSkin (the model
        // and the skin initOffline hands Sim::addCar); initOffline's
        // setDriverInfo (0x1400da0b0) for car 0: race.ini [CAR_0]
        // DRIVER_NAME, NATION_CODE when the key exists, team and
        // nationality "".
        carAvatar.unixName = ks::widen(car);
        carAvatar.currentSkin = ks::widen(request.skin);
        carAvatar.driverInfo.name = raceIniData->getString(u"CAR_0", u"DRIVER_NAME");
        if (raceIniData->hasKey(u"CAR_0", u"NATION_CODE"))
            carAvatar.driverInfo.nationCode = raceIniData->getString(u"CAR_0", u"NATION_CODE");
        // initCommonPostPhysics' end (0x1400d6190), car 0 (guid 0) only:
        // INIReaderDocuments("cfg/user_ff.ini", false) ready and with a
        // section named unixName → setUserFFGain([unixName] VALUE) and
        // "User FF gain loaded and set to %f".
        if (const auto userFF = ks::INIReader::open((documents / "cfg" / "user_ff.ini").string());
            userFF && userFF->hasSection(carAvatar.unixName)) {
            const float gain = userFF->getFloat(carAvatar.unixName, u"VALUE");
            carAvatar.setUserFFGain(gain);
            std::printf("User FF gain loaded and set to %f\n", static_cast<double>(gain));
        }
        carAvatar.bodyTransform = session->carNode;
        carAvatar.steerTransformHR = session->steerTransform;
        carAvatar.orgSteerMatrix = session->orgSteerMatrix;
        carAvatar.driverModel_HR = session->driverHR.get();
        carAvatar.driverModel_LR = session->driverLR.get();
        const auto gameplayIni = ks::INIReader::open((documents / "cfg" / "gameplay.ini").string());
        carAvatar.initGraphicSteerLock(gameplayIni ? &*gameplayIni : nullptr);
        const auto videoIni = ks::INIReader::open((documents / "cfg" / "video.ini").string());
        carAvatar.readVideoIni(videoIni ? &*videoIni : nullptr);
        if (carIniData) carAvatar.initMirrorPosition(*carIniData);
        // CarAvatar::init3D → initMirrorMaterials (0x1400d75f0): with the
        // Sim's MirrorTextureRenderer, a CarMirrorManager on data/mirrors.ini.
        if (mirrorTextureRenderer && session->carNode) {
            const auto mirrorsIni = physicsSession->carDataIni("mirrors.ini");
            carMirrorManager.emplace(mirrorsIni ? &*mirrorsIni : nullptr, *session->carNode, *screen.graphics(),
                                     mirrorTextureRenderer->texture);
        }
    }
    if (const auto li = ks::INIReader::open((opt.root / "system" / "cfg" / "lighting.ini").string())) {
        hdrMinExposure = li->getFloat("HDR", "MIN_EXPOSURE");
        hdrMaxExposure = li->getFloat("HDR", "MAX_EXPOSURE");
    }
    if (const auto fi = ks::INIReader::open((opt.root / "system" / "cfg" / "fades.ini").string()))
        cameraFadeTime = fi->getFloat("CHANGE_CAMERA_FADE", "MS") * 0.00100000005f;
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
    if (const auto assists = ks::INIReader::open((documents / "cfg" / "assists.ini").string()))
        assistIdealLine = assists->getInt("ASSISTS", "IDEAL_LINE") != 0;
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
        const auto gameplayIni = ks::INIReader::open((documents / "cfg" / "gameplay.ini").string());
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
            if (const auto cm = ks::INIReader::open((docs / "cfg" / "camera_manager.ini").string())) {
                mode = cm->getInt("LAST_CAMERA", "MODE");
                drivableMode = cm->getInt("LAST_CAMERA", "DRIVABLE_MODE");
            }
            // CameraDrivableManager::setCurrentCamera(lastDrivableCameraMode),
            // then the mode with setMode's per-mode work. eCockpit,
            // eDrivable and eCar are ported; another mode is reported
            // and eCar stands in for it.
            if (drivableCamera) drivableCamera->setCurrentCamera(drivableMode);
            if (mode == static_cast<int>(app::CameraMode::Cockpit) && onBoardCamera) {
                cameraMode = app::CameraMode::Cockpit;
                lastDrivingMode = app::CameraMode::Cockpit;
                setModeGlobalCameraIndex();
                return;
            }
            if (mode == static_cast<int>(app::CameraMode::Drivable) && drivableCamera) {
                cameraMode = app::CameraMode::Drivable;
                lastDrivingMode = app::CameraMode::Drivable;
                setModeGlobalCameraIndex();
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
    simEscMenu = escMenu;
    // Sim::Sim (0x1401951db): with a MirrorTextureRenderer, the
    // VirtualMirrorRenderer (no VR, no server's useMousePitstop here) and
    // its evOnPreGUI handler.
    if (mirrorTextureRenderer && session->scene) {
        const auto gameplayIni = ks::INIReader::open((documents / "cfg" / "gameplay.ini").string());
        virtualMirrorRenderer = std::make_unique<VirtualMirrorRenderer>(*session->scene, gameplayIni ? &*gameplayIni : nullptr,
                                                                        false, false);
        screen.setPreGui([this](render::GraphicsManager& g) {
            // ACCameraManager::isVirtualMirrorOn (0x140033760): eCockpit or eDrivable.
            const bool on = cameraMode == CameraMode::Cockpit || cameraMode == CameraMode::Drivable;
            virtualMirrorRenderer->onPreGui(g, on, mirrorTextureRenderer->texture);
        });
    }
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

void Sim::addGameObjects(ksgame::Game& game, ksgame::GameObject& sim, const std::string& trackName,
                         const std::string& carName, const std::filesystem::path& documents) {
    audioEngine = game.audioEngine;
    game_ = &game;
    // ksGame.md, "What the tree holds": the Sim's children in the order
    // Sim::Sim and RaceManager::initOffline add them, those ported, each as
    // a proxy (game_object_proxy.h) with the original's name. Each body
    // checks what it needs, as the calls did before the tree.
    auto add = [&game](ksgame::GameObject& parent, ks::wstring name, std::function<void(float)> u) -> ksgame::GameObject& {
        return *parent.addGameObject(new GameObjectProxy(std::move(name), &game, std::move(u)));
    };
    add(sim, u"PHYSICS_AVATAR", [this](float dt) { updatePhysicsAvatar(dt); }); // 3
    add(sim, u"WEATHER_MANAGER", nullptr);                                       // 9: update not ported
    auto& raceManagerNode = static_cast<GameObjectProxy&>(
        add(sim, u"RACE_MANAGER", [this](float dt) { updateRaceManager(dt); })); // 11
    // RaceManager::shutdown (0x140141320): ReplayManager's hasLoadedReplay
    // false (ReplayManager not ported).
    raceManagerNode.onShutdown = [this] {
        if (raceManager) raceManager->shutdown(false);
    };
    raceManagerNode.onRenderHUD = [this](float) { renderRaceManagerHUD(); };
    // RaceManager::loadSessions → initOffline: initLighting's SunAnimator,
    // loadTrack's TrackAvatar (named after the track), addCar's CarAvatar.
    add(sim, u"SUN_ANIMATOR", [this](float dt) { updateSunAnimator(dt); });
    add(sim, ks::widen(trackName), [this](float dt) { updateTrackAvatar(dt); });
    // Sim::loadTrack (0x14019a4c0), after the TrackAvatar: with the game's
    // AudioEngine (+0x148), each SurfacesManager surface in key order whose
    // WAV is not empty → AudioEngine::addCache("event:/surfaces/" + the WAV
    // without its last 4 characters) (the call at 0x14019a663). A WAV
    // shorter than 4 would make the original throw (a negative length);
    // none is.
    if (game.audioEngine && physicsSession) {
        for (const auto& [key, def] : physicsSession->trackSurfaces().surfaces()) {
            const ks::wstring& wav = def.wavString;
            if (wav.empty() || wav.size() < 4) continue;
            game.audioEngine->addCache(u"event:/surfaces/" + wav.substr(0, wav.size() - 4));
        }
    }
    ksgame::GameObject& car = add(sim, u"CAR_AVATAR", [this](float dt) { updateCarAvatar(dt); });
    // The CarAvatar's own, in init3D's and initCommonPostPhysics' order.
    // initDriver's DriverModels come first; ours updates them at the end
    // of CarAvatar::update, which is the same place (car_avatar.cpp).
    add(car, u"SUSPENSION_AVATAR", [this](float) { updateSuspensionAvatar(); });
    add(car, u"MIRROR_MANAGER", [this](float) { updateCarMirrorManager(); });
    // CarAvatar::initCommonPostPhysics (0x1400d6190), after TyreSmoke and
    // EngineSmoke (not ported), inside a DebugTimer "AUDIO LOAD" (not
    // ported): with the game's AudioEngine and content/cars/<car>/sfx/
    // <car>.bank present (Path::fileExists), sfx/GUIDs.txt through
    // parseGUIDs when it exists, then CarAudioFMOD as the CarAvatar's child.
    if (game.audioEngine && physicsSession) {
        const ks::wstring u = ks::widen(carName);
        const std::string sfx = "content/cars/" + carName + "/sfx/";
        if (std::filesystem::exists(installRoot / (sfx + carName + ".bank"))) {
            if (std::filesystem::exists(installRoot / (sfx + "GUIDs.txt")))
                game.audioEngine->parseGUIDs(u"content/cars/" + u + u"/sfx/GUIDs.txt");
            const auto audioIni = ks::INIReader::open((documents / "cfg" / "audio.ini").string());
            CarAudioHost host;
            host.focusedCarIndex = [] { return 0; }; // Sim::getFocusedCarIndex: car 0 (the only car)
            host.cameraMode = &cameraMode;
            host.cameraCar = &cameraCar;
            host.carCameras = &carCameras;
            host.drivable = &drivableCamera;
            host.isInPit = [this] {
                return app::isInPit(carAvatar.physicsState.worldMatrix, physicsSession->pitPosition());
            };
            host.isConnected = [] { return true; }; // carNode->isActive: car 0 is never disconnected
            host.openCarIni = [this](const std::string& name) { return physicsSession->carDataIni(name); };
            carAudio = car.addGameObject(new CarAudioFMOD(&carAvatar, &game, game.audioEngine, u,
                                                          audioIni ? &*audioIni : nullptr, std::move(host)));
            // The ctor's handler on CarAvatar::evOnGearChanged.
            carAvatar.evOnGearChanged.push_back([a = carAudio](const OnValueChanged& v) { a->onGearChangedEvent(v); });
        }
    }
    add(car, u"CAR_ANIMATIONS", [this](float dt) { updateCarAnimations(dt); });
    add(car, u"CAR_BRAKE_LIGHTS", [this](float dt) { updateCarBrakeLights(dt); });
    // 23: SimScreen (its ctor's name, 0x140188540): no update; its render
    // (0x140188610) is Sim::renderScene — the frame's 3D scene.
    auto& simScreen = static_cast<GameObjectProxy&>(add(sim, u"SIM_SCREEN", nullptr));
    simScreen.onRender = [this](float dt) {
        if (frame && frame->renderSimScreen) frame->renderSimScreen(dt);
    };
    ksgame::GameObject& cameraManager = add(sim, u"CAMERA_MANAGER", [this](float dt) { updateCameraManager(dt); }); // 28
    // ACCameraManager's first child: the CameraMouseControl "MOUSE" on the
    // scene camera (unless video_editing.ini asks for the cinematic one,
    // not ported). The other modes' objects are ours, inside
    // updateCameraManager. GetAsyncKeyState and GetCursorPos as main's.
    if (!cinematicCameras) {
        mouseControl = cameraManager.addGameObject(new CameraMouseControl(u"MOUSE", &sceneCamera, &game, installRoot));
        mouseControl->isActive = false;
        if (asyncKeys) mouseControl->base.getAsyncKeyState = [keys = asyncKeys](int vk) { return keys->isDown(vk); };
        if (device) mouseControl->base.getCursorPos = [dev = device](std::int32_t& x, std::int32_t& y) {
            int ix = 0, iy = 0;
            dev->cursorPosition(ix, iy);
            x = ix;
            y = iy;
        };
    }
    // 29: no update of its own ported; its renderHUD (0x1401a2e80) the start
    // lights over the scene.
    auto& lights = static_cast<GameObjectProxy&>(add(sim, u"STARTING_LIGHTS", nullptr));
    lights.onRenderHUD = [this](float) { renderStartingLightsHUD(); };
    // 32: JsonOutputFile (ctor 0x14010c0e0), its handler on the race
    // manager's evOnSessionEnd. No update or shutdown of its own: Sim::
    // shutdown writes the file.
    if (raceManager && physicsSession && trackAvatar) {
        jsonOutputFile.emplace(*raceManager, ks::widen(trackName), ks::widen(trackAvatar->getConfig()));
        jsonOutputFile->cars.push_back({carAvatar.guid, carAvatar.driverInfo.name, carAvatar.unixName, carAvatar.currentSkin});
        add(sim, u"JSON_OUTPUT_FILE", nullptr);
    }
    add(sim, u"PIT_STOP", [this](float dt) { updatePitStop(dt); });             // 37
    add(sim, u"DrivingAIDSManager", [this](float) { updateDrivingAssists(); }); // 42
    add(sim, u"VIRTUAL_MIRROR_RENDERER", [this](float) { updateVirtualMirror(); }); // 47
    // CarAvatar::onPostLoad's CAR_FAKE_SHADOW (the car's last child): its
    // update is not ported.
    add(car, u"CAR_FAKE_SHADOW", nullptr);
}

void Sim::setModeCockpit() {
    // ACCameraManager::setMode(eCockpit, false, false) (0x1400340d0): from
    // eCockpit → eDrivable; from eDrivable → CameraDrivableManager::
    // nextMode, back to eCockpit when it wraps past eDash; from anything
    // else → lastDrivingMode. Then eCockpit / eDrivable become
    // lastDrivingMode.
    if (!onBoardCamera || !drivableCamera) return;
    if (cameraMode == CameraMode::Cockpit) cameraMode = CameraMode::Drivable;
    else if (cameraMode == CameraMode::Drivable)
        cameraMode = drivableCamera->nextMode() ? CameraMode::Cockpit : CameraMode::Drivable;
    else cameraMode = lastDrivingMode;
    if (cameraMode == CameraMode::Cockpit || cameraMode == CameraMode::Drivable) lastDrivingMode = cameraMode;
    setModeGlobalCameraIndex();
}

void Sim::setModeGlobalCameraIndex() {
    if (cameraMode == CameraMode::Cockpit) currentGlobalCameraIndex = 0;
    else if (cameraMode == CameraMode::Drivable && drivableCamera)
        currentGlobalCameraIndex = static_cast<int>(drivableCamera->currentMode) + static_cast<int>(DrivableCamera::Chase2);
}

void Sim::shutdown() {
    // ksgui::GameScreen::shutdown (0x1402510c0: the apps' visibility, each
    // Form's vtable +0xb0) and ESCMenu::onShutdown (0x1400fdf80: the setup
    // saved to setups/<car>/generic/last.ini) are not ported.
    writeOutputJson();
    // The user FF gain written to Documents/Assetto Corsa/cfg/user_ff.ini
    // ([unixName] VALUE = "%0.3f", WritePrivateProfileStringW): not ported
    // (no profile writer).
}

void Sim::writeOutputJson() {
    // The first game object that is a JsonOutputFile (__RTDynamicCast) →
    // writeOutputFile.
    if (jsonOutputFile) jsonOutputFile->writeOutputFile();
}

void Sim::systemMessage(const std::string& title, const std::string& text) {
    std::printf("SYSTEM MESSAGE (not ported): %s: %s\n", title.c_str(), text.c_str());
}

void Sim::update(float dt) {
    // benchmarkMode (the global 0x141559c12, 0x14019efd8): game->gui
    // ->isActive = false every frame.
    if (benchmarkMode && gui_) gui_->isActive = false;
    // connectedCarsCount (+0x1fc): 0, then one per CarAvatar::isConnected
    // (0x1400d8b40) car — car 0, never disconnected.
    connectedCarsCount = 0;
    if (physicsSession) ++connectedCarsCount;
    runMainThreadFunctions();
    // CarNodeSorter::sort (0x14006be30) on carsNode.
    if (session && session->carsNode) session->carsNode->sort(currentGlobalCameraIndex);
    // The console (+0x228) is not ported (never visible): with car 0's
    // controls provider, its keyboardEnabled (+0x13) set true when false;
    // Node::setActive(cameraManager, !console visible) — active.
    if (physicsSession)
        if (physics::ICarControlsProvider* p = physicsSession->car().controlsProvider(); p && !p->keyboardEnabled)
            p->keyboardEnabled = true;
    stepPhysicsEvent();

    // FormRenderStats' figures (0x14019f1e0–0x14019f39d). The blend factor
    // is dt clamped to [0, 1] (COMISS against 1.0f 0x1414196f0 and 0).
    const float a = dt > 1.0f ? 1.0f : (dt >= 0.0f ? dt : 0.0f);
    if (physicsAvatar) {
        // simulationOccupancy += ((float)occupancy (CVTDQ2PS) − it) · a.
        const float occ = renderStats.simulationOccupancy;
        renderStats.simulationOccupancy = (static_cast<float>(physicsAvatar->occupancy) - occ) * a + occ;
    }
    if (game_) {
        // cpuTime: (float)((stats.cpuTime / (double)(dt · 1000.0f)) · 100.0)
        // (0x141419720, 0x1404ad318), blended the same way.
        const float cpu = renderStats.cpuTime;
        const double frameMS = static_cast<double>(dt * 1000.0f);
        const float now = static_cast<float>((game_->stats.cpuTime / frameMS) * 100.0);
        renderStats.cpuTime = (now - cpu) * a + cpu;
    }
    // ≥ 99.0f (0x1404d967c): SystemMessage "WARNING" / L"CPU OCCUPANCY > 99% "
    // (0x1404d8690), every frame it holds.
    if (renderStats.simulationOccupancy >= 99.0f) systemMessage("WARNING", "CPU OCCUPANCY > 99% ");
    if (game_) renderStats.renderAudioTime = static_cast<float>(game_->stats.renderAudioTime); // CVTPD2PS
    if (physicsAvatar) {
        // min(physicsLateLoops (+0x30c), 10000) as a float (CVTSI2SS of the
        // zero-extended 64-bit value).
        const unsigned late = physicsAvatar->physicsLateLoops < 10000u ? physicsAvatar->physicsLateLoops : 10000u;
        renderStats.physicsLate = static_cast<float>(static_cast<std::int64_t>(late));
    }

    // The cars' listener priority and distance, then getPerformanceStats.
    updateCarAudioListeners();
    if (audioEngine) {
        const audio::AudioStats s = audioEngine->getPerformanceStats();
        renderStats.fmodUpdateUsage = s.updateCpuUsage; // +0x18 → +0x1c8
        if (audioPerformanceSpew) {
            // swprintf of the CHANNELS line (0x1404d86c0) to
            // OutputDebugStringW (a debugger's, not ported), then the
            // "Audio performance stats|…" line (0x1404d87d0) through
            // printf("%S\n"). Each float as a double; the render time is
            // game->stats.renderAudioTime.
            const double renderMS = game_ ? game_->stats.renderAudioTime : 0.0;
            std::printf("Audio performance stats|%d|%f|%f|%f|%f|%f|%f|%f\n", s.numChannels,
                        static_cast<double>(s.commandQueueUsage), static_cast<double>(s.commandQueueStallTime),
                        static_cast<double>(s.handleUsage), static_cast<double>(s.handleStallTime), renderMS,
                        static_cast<double>(s.dspCpuUsage), static_cast<double>(s.updateCpuUsage));
        }
    }

    // changingCameraTrigger (+0x270): car 0's physicsState.actionsState
    // bit 5 (DriverActions::ChangingCamera) through ignoreSubsequentTrue —
    // on its press, the ACCameraManager among the Sim's children
    // (__RTDynamicCast) gets setMode(eCockpit, false, false).
    if (physicsSession) {
        const bool changing = ((static_cast<unsigned>(carAvatar.physicsState.actionsState) >> 5) & 1u) != 0;
        if (changingCameraTrigger.ignoreSubsequentTrue(changing)) setModeCockpit();
    }
    // The ReplayManager's first byte set (its replay mode) →
    // updatePlayState(dt) (0x14015b9a0): the replay is not ported.
}

void Sim::renderRaceManagerHUD() {
    // RaceManager::renderHUD (0x14013f960): the pause menu, the replay and
    // the end-session displayer are not ported (hidden, off, absent).
    if (!raceManager || !frame || !frame->drawHUD) return;
    RaceManager::HudState st;
    st.escMenuVisible = simEscMenu && simEscMenu->isVisible();
    st.screenWidth = static_cast<int>(frame->screenWidth);
    ui::DrawList out;
    raceManager->renderHUD(st, out);
    if (!out.empty()) frame->drawHUD(out);
}

void Sim::renderStartingLightsHUD() {
    // StartingLights::renderHUD (0x1401a2e80) on what it reads from the
    // RaceManager; the pause menu is not ported (hidden).
    if (!startingLights || !raceManager || !frame || !frame->drawHUD) return;
    ui::DrawList out;
    startingLights->renderHUD({raceManager->hasSessionStarted(), raceManager->currentSession.sessionType,
                               raceManager->getTimeToSessionStart()},
                              frame->screenWidth, false, out);
    frame->drawHUD(out);
}

void Sim::updatePhysicsAvatar(float dt) {
    // PhysicsAvatar::update (0x140122480): car 0's physicsState from the
    // last step (the physics runs on its own thread).
    if (physicsSession && physicsAvatar) physicsAvatar->update(dt, {&carAvatar});
}

void Sim::stepPhysicsEvent() {
    // Sim::stepPhysicsEvent (0x14019ebd0): _Internal_pop_if_present until
    // the queue is empty.
    if (!physicsSession) return;
    physics::PhysicsEventQueue& queue = physicsSession->engine().eventQueue;
    physics::ACPhysicsEvent e;
    while (queue.tryPop(e)) {
        if (e.type != physics::ACEventType::Collision) continue;
        CollisionEvent ev;
        ev.carIndex = static_cast<int>(e.param1); // CVTTSS2SI R14D (0x14019ec72)
        ev.normalForce = e.param2;
        ev.pos = e.vParam1;
        ev.normal = e.vParam2;
        ev.impactAngle = e.param3;
        ev.relativeSpeed = e.param4;
        ev.colliderCategory = e.ulParam0;
        for (auto& h : evOnCollisionEvent) h(ev);
        // Sim::cars: car 0, the only car here.
        const std::size_t carCount = 1;
        if (ev.carIndex < 0 || carCount <= static_cast<std::size_t>(ev.carIndex)) {
            std::printf("ERROR: Trying to send a collision to car out of bounds: %d cars: %u\n", ev.carIndex,
                        static_cast<unsigned>(carCount));
        } else if (carAudio != nullptr) {
            // cars[i]->carAudioFMOD (CarAvatar +0xe18).
            carAudio->onCarHit(e.param2, e.vParam1, e.vParam2, e.param3, e.param4, e.ulParam0);
        }
    }
}

void Sim::updateCarAudioListeners() {
    // Sim::update (0x14019ef90): CMP [game +0x148], 0 → JZ past the block.
    if (audioEngine == nullptr) return;
    // acs.pdb Sim::CarItemCmp (0x10): car 0x0, dist 0x8.
    struct CarItemCmp {
        CarAvatar* car;
        CarAudioFMOD* audio;
        bool (*inPit)(Sim&);
        float dist;
    };
    std::vector<CarItemCmp> items;
    // Sim::cars: car 0, the only car here; CarAvatar::isConnected
    // (0x1400d8b40) is carNode->isActive, never false for car 0.
    if (carAudio != nullptr) {
        const core::mat44f body = carAvatar.bodyMatrix();
        // {M41, M42, M43} packed into the vec3f at RBP-0x80 (0x14019f3f0).
        const float d = audioEngine->listenerDistance({body.M41, body.M42, body.M43});
        items.push_back({&carAvatar, carAudio,
                         [](Sim& s) {
                             return app::isInPit(s.carAvatar.physicsState.worldMatrix,
                                                 s.physicsSession->pitPosition());
                         },
                         d});
    }
    // std::_Sort (0x1401918e0) with MSVC 2013's _ISORT_MAX = 32: up to 32
    // cars it is _Insertion_sort alone, which keeps equal distances in their
    // order — std::stable_sort gives the same order. Past 32 the original's
    // introsort partitions (not ported: one car here).
    std::stable_sort(items.begin(), items.end(),
                     [](const CarItemCmp& a, const CarItemCmp& b) { return a.dist < b.dist; });
    int priority = 0;   // R14D = R15D = 0 (0x14019f5cd)
    float previous = 0; // XMM6, zeroed at 0x14019f1ef, callee-saved across the calls
    for (const CarItemCmp& it : items) {
        it.audio->listenerPriority = priority;            // 0x14019f5ea
        it.audio->listenerDistance = it.dist - previous;  // SUBSS (0x14019f5f6)
        previous = it.dist;
        // CarAvatar::isInPit (0x14019f614): a car in the pit takes no rank.
        if (!it.inPit(*this)) ++priority;
    }
}

void Sim::updateSunAnimator(float dt) {
    // SunAnimator::update, paused while sim->pauseMenu is visible
    // (0x1401adc35: Sim +0x110 → Control +0x150) — the in-race PauseMenu,
    // not the ESCMenu shown after loading; PauseMenu is not ported
    // (hidden), so never paused here.
    if (sunAnimator) sunAnimator->update(*frame->graphics, dt, false, skyBox.get());
}

void Sim::updateTrackAvatar(float dt) {
    // TrackAvatar::update (0x1401cca10): the dynamic objects move.
    if (trackAvatar && session) trackAvatar->update(dt);
}

void Sim::updateCarAvatar(float dt) {
    if (!physicsSession || !physicsAvatar) return;
    const physics::CarPhysicsState& ps = carAvatar.physicsState;
    // CarAvatar::update (0x1400db830), in its order: updateInPitlaneState
    // (0x1400dd6d0): each tyre's copied tyreSurfaceDef (kept from the last
    // step that had a surface).
    for (int i = 0; i < 4; ++i) tyrePitlane[i] = ps.tyreSurfaceDef[i].isPitlane;
    // The backfire: not ported. updateFromChannels (0x1400dd390): the
    // queued laps (→ RaceManager::onLapCompleted, lambda 12a6a1fd), then
    // the splits (→ RaceTimingServices::onSectorSplit, lambda f13f7862),
    // then the tyre compounds.
    if (raceManager) {
        const auto laps = physicsSession->takeLaps();
        const auto splits = physicsSession->takeSplits();
        for (const auto& e : laps) raceManager->onLapCompleted(e);
        for (const auto& e : splits)
            if (raceManager->rts) raceManager->rts->onSectorSplit(e);
        carAvatar.updateTyreCompoundChannel();
        // The page's lap fields after them (an instrument line).
        if (raceManager->rts && (!laps.empty() || !splits.empty())) {
            const auto fields = pageLapFields(*raceManager->rts, 0);
            std::printf("RACE step %u: %zu lap(s), %zu split(s) — completedLaps %d currentSectorIndex %d lastSectorTime %u "
                        "iLastTime %u iBestTime %u position %d\n",
                        physicsAvatar->stateStepCounter, laps.size(), splits.size(), fields.completedLaps,
                        fields.currentSectorIndex, fields.lastSectorTime, ps.lastLap, ps.bestLap,
                        raceManager->getCarLeaderboardPosition(0));
        }
    } else {
        carAvatar.updateTyreCompoundChannel();
    }
    // makeBodyMatrix: the body node at the car's body matrix.
    session->carNode->matrix = carAvatar.bodyMatrix();
    // The 3D part (car_avatar.h). ACCameraManager::isCameraOnBoard
    // (0x1400336f0): the focused car in eCockpit, or eDrivable's eDash —
    // the camera manager's mode as its last update (a later game object)
    // and this frame's keys left it.
    CarAvatarFrame cf;
    cf.dt = dt;
    cf.cameraMode = cameraMode;
    cf.dash = cameraMode == CameraMode::Drivable && drivableCamera && drivableCamera->currentMode == DrivableCamera::Dash;
    cf.onBoard = cameraMode == CameraMode::Cockpit || cf.dash;
    cf.worldMatrix = ps.worldMatrix;
    cf.sceneCamera = sceneCameraMatrix;
    carAvatar.update(cf);
    // Car 0's door (0x1400dbbf2): open while the camera manager is in
    // eStart (the start camera), closed otherwise.
    if (carAnimations) carAnimations->setDoorOpen(startCamera.has_value() && cameraMode == CameraMode::Start);
}

void Sim::updateSuspensionAvatar() {
    if (physicsSession && physicsAvatar && suspensionAvatar) suspensionAvatar->update(carAvatar.physicsState);
}

void Sim::updateCarMirrorManager() {
    // CarMirrorManager::update: the mirror meshes' material by
    // isCameraOnBoard.
    if (!physicsSession || !physicsAvatar || !carMirrorManager) return;
    const bool dash = cameraMode == CameraMode::Drivable && drivableCamera && drivableCamera->currentMode == DrivableCamera::Dash;
    carMirrorManager->update(cameraMode == CameraMode::Cockpit || dash);
}

void Sim::updateCarAnimations(float dt) {
    // CarAnimations::update on car 0's state this frame
    // (CarAvatar::setNewPhysicsState once per frame).
    if (carAnimations) carAnimations->update(dt, carAvatar.physicsState.steer, carAvatar.physicsInfo.steerLock);
}

void Sim::updateCarBrakeLights(float dt) {
    if (!brakeLights || !physicsSession) return;
    const physics::CarPhysicsState& ps = carAvatar.physicsState;
    CarLightsInput in;
    in.brake = ps.brake;
    in.lightsOn = (ps.statusBytes & 1u) != 0;
    in.flashAction = (ps.actionsState & (1 << 10)) != 0;
    in.kersIsCharging = ps.kersIsCharging;
    in.inPitlane = tyrePitlane[0] || tyrePitlane[1] || tyrePitlane[2] || tyrePitlane[3];
    brakeLights->update(dt, in);
}

void Sim::updateDrivingAssists() {
    // DrivingAssistManager::update (0x1400fcb20): the ideal line's
    // isActive = the assist, every frame.
    if (idealLine) idealLine->isActive = assistIdealLine;
}

void Sim::updatePitStop(float dt) {
    if (!pitStop || !raceManager) return;
    PitStopInput in;
    in.sessionType = raceManager->currentSession.sessionType;
    // pauseMenu: the in-race pause menu, not ported (hidden);
    // isRaceOver: not ported (false before a race ends).
    in.escMenuVisible = frame->menuOpen;
    in.carInPitlane = tyrePitlane[0] || tyrePitlane[1] || tyrePitlane[2] || tyrePitlane[3];
    const core::mat44f& b = session->carNode->matrix; // CarAvatar::bodyMatrix
    in.carPosition = {b.M41, b.M42, b.M43};
    pitStop->update(dt, in);
}

void Sim::updateVirtualMirror() {
    // VirtualMirrorRenderer::update: F11 (GetAsyncKeyState(0x7a)).
    if (virtualMirrorRenderer) virtualMirrorRenderer->update(asyncKeys && asyncKeys->isDown(0x7a), false, false);
}

void Sim::updateRaceManager(float dt) {
    if (raceManager) raceManager->update(dt);
}

void Sim::onKeyDown(const ksgame::OnKeyEvent& e) {
    // Sim::onKeyDown (0x14019a940). Before its switch on keyCode the
    // function tests Tab, the Ctrl+Shift combinations and the keys
    // controls.ini maps (each returning when it matches): not ported — F6
    // and F1 reach the switch unless controls.ini maps them.
    switch (e.keyCode) {
    case 0x75:
        // VK_F6: in eCar CameraCarManager::nextCamera; otherwise lambda
        // 53d05fae on the camera manager's fade (sender the Sim) →
        // setMode(eCar), and fadeIn({colour, 0, cameraFadeTime}). Every
        // WM_KEYDOWN of a held key does it again.
        if (!physicsSession || !cameraFade || !raceManager) break;
        if (cameraMode == CameraMode::Car) {
            cameraCar.nextCamera(carCameras);
        } else {
            cameraFade->registerToFadeInEvent(
                [this](bool) {
                    cameraMode = CameraMode::Car;
                    sceneNearPlane = 0.0500000007f; // setMode(eCar): nearPlane 0x3d4ccccd
                },
                &*raceManager);
            cameraFade->fadeIn({FadeMode::Color, 0.0f, cameraFadeTime, &*raceManager});
        }
        break;
    case 0x70:
        // VK_F1: SystemMessage::clearMessage (not ported), then
        // setMode(eCockpit) at once.
        setModeCockpit();
        break;
    case 0x76:
        // VK_F7: with allowFreeCamera (Sim +0x200), setMode(eFree, false,
        // false) — the scene camera's nearPlane 0.05f (0x3d4ccccd), the
        // mode eFree; the rest of setMode's tail is not ported (the
        // audio distance scale, the selected-index event).
        if (!allowFreeCamera) break;
        cameraMode = CameraMode::Free;
        sceneCamera.nearPlane = 0.0500000007f;
        sceneNearPlane = 0.0500000007f;
        break;
    default:
        // The other cases (ESC, F2–F5, F8, F12, PgUp/PgDn, the arrows,
        // +/−, the default branch's keys): not ported.
        break;
    }
}

void Sim::updateCameraManager(float dt) {
    // ACCameraManager::update (0x1400345e0): every child inactive, then the
    // mode's object active; eFree's mouseControl only while the window has
    // the focus (RenderWindow::hasFocus) and isKeyboardCameraControlEnabled
    // (true from the ctor; its writers not ported). The children update
    // after this, in the tree's walk.
    if (mouseControl) mouseControl->isActive = cameraMode == CameraMode::Free && device && device->hasFocus();
    // The glances: the controls provider's getAction
    // (physicsState.actionsState's bits 0, 1, 9).
    const physics::CarPhysicsState& ps = carAvatar.physicsState;
    const bool lookingLeft = (ps.actionsState & (1 << 0)) != 0;
    const bool lookingRight = (ps.actionsState & (1 << 1)) != 0;
    const bool lookingBack = (ps.actionsState & (1 << 9)) != 0;
    // eDrivable: CameraDrivableManager::update on car 0.
    if (cameraMode == CameraMode::Drivable && physicsSession && drivableCamera && onBoardCamera) {
        DrivableCar dc;
        dc.world = ps.worldMatrix;
        dc.bodyMatrix = session->carNode->matrix;
        dc.rearSuspension[0] = ps.suspensionMatrix[2];
        dc.rearSuspension[1] = ps.suspensionMatrix[3];
        dc.accG = ps.accG;
        dc.speed = ps.speed;
        dc.lookingLeft = lookingLeft;
        dc.lookingRight = lookingRight;
        dc.lookingBack = lookingBack;
        drivableOut = drivableCamera->update(dt, dc, drivableCam, onBoardCamera->onBoardFov, onBoardCamera->farPlane);
        // Each mode's own setListener (the camera before the glance, the
        // focused car's velocity: CarAvatar +0x4dc, physicsState.velocity).
        if (audioEngine) audioEngine->setListener(drivableOut.listenerMatrix, ps.velocity);
    }
    // eCockpit: CameraOnBoard::update on car 0 (the glances from the
    // controls provider's getAction — physicsState.actionsState's bits).
    if (cameraMode == CameraMode::Cockpit && physicsSession && onBoardCamera) {
        OnBoardCar oc;
        oc.bodyMatrix = session->carNode->matrix;
        oc.driverEyesPosition = physicsSession->driverEyesPosition();
        oc.accG = ps.accG;
        oc.speed = ps.speed;
        oc.lookingLeft = lookingLeft;
        oc.lookingRight = lookingRight;
        oc.lookingBack = lookingBack;
        onBoardCamera->update(dt, oc, onBoardCam, *frame->mainRng);
        // CameraOnBoard::update's last call (0x1400ca8a7): the camera's
        // world matrix, the glance applied; the car's velocity.
        if (audioEngine) audioEngine->setListener(onBoardCam.matrix, ps.velocity);
    }
    if (cameraMode == CameraMode::Car && physicsSession) {
        carCameraOut = cameraCar.update(carCameras, session->carNode->matrix, hdrMinExposure, hdrMaxExposure);
        // CameraCarManager::update's tail (0x1400c4976): the camera's
        // matrix, the focused car's velocity.
        if (audioEngine && carCameraOut) audioEngine->setListener(carCameraOut->matrix, ps.velocity);
    }
    // eStart: the start camera.
    if (cameraMode == CameraMode::Start && startCamera && physicsSession) {
        StartCameraCar sc;
        for (int i = 0; i < 4; ++i) sc.contact[i] = ps.tyreContactPoint[i];
        sc.worldMatrix = ps.worldMatrix;
        sc.driverEyesPosition = physicsSession->driverEyesPosition();
        sc.pitPosition = physicsSession->pitPosition();
        startCameraOut = startCamera->updateCar(dt, sc, *frame->mainRng);
        // CameraModeStart::updateCar ends with setListener(camera +0xc, a
        // zero velocity) (0x140060ae0), and CameraModeStart::update repeats
        // it after updateCar with the same arguments (0x140060457).
        if (audioEngine) {
            audioEngine->setListener(startCameraOut->matrix, {0.0f, 0.0f, 0.0f});
            audioEngine->setListener(startCameraOut->matrix, {0.0f, 0.0f, 0.0f});
        }
    }
}

void Sim::afterUpdate(const SimFrame& f) {
    // ESCMenu::render (0x1400fe420) step 1, each frame it is shown: car
    // 0's setControlsLock(true) — GUI::render's, after the tree's update
    // (Game::onIdle).
    if (f.menuOpen && physicsSession) carAvatar.setControlsLock(true);
    // Ours: the race control screen's copy of the sessions.
    if (raceManager) {
        RaceControlState& raceControl = *f.raceControl;
        raceControl.sessions = raceManager->sessions;
        // The current session's own copy (its start time, overtime).
        if (!raceControl.sessions.empty())
            raceControl.sessions[static_cast<std::size_t>(raceManager->currentSessionIndex)] = raceManager->currentSession;
        raceControl.currentSessionIndex = raceManager->currentSessionIndex;
        raceControl.timeToSessionStart = raceManager->getTimeToSessionStart();
        raceControl.sessionTimeLeft = raceManager->getSessionTimeLeft();
    }
}

void Sim::renderScene(gfx::Screen2D& screen, float aspect, bool freeCamera, const FixedCamera* fixedCamera,
                      const core::vec3f& eye, const core::vec3f& fwd) {
    // KunosSim's main pass. Sim::renderScene traverses the world
    // matrices each frame, then the camera's renderPass. The
    // camera is CameraModeStart's (the mode after loading); with
    // --free-camera, or without car 0's physics, our free camera
    // (a viewing aid: its fov, near and far are not the
    // original's). The black clear is ours.
    gfx::Camera cam;
    cam.fov = 57.29578f;
    cam.nearPlane = 0.1f;
    cam.farPlane = 5000.0f;
    cam.matrix = gfx::inverseRigid(gfx::createLookAt(eye, {eye.x + fwd.x, eye.y + fwd.y, eye.z + fwd.z}, {0, 1, 0}));
    float splits[4] = {0, 0, 0, 0};
    const bool cockpitCam = cameraMode == CameraMode::Cockpit && onBoardCamera && !freeCamera && !fixedCamera;
    const bool drivableCamOn = cameraMode == CameraMode::Drivable && drivableCamera && !freeCamera && !fixedCamera;
    const bool carCam =
        !cockpitCam && !drivableCamOn && cameraMode == CameraMode::Car && carCameraOut && !freeCamera && !fixedCamera;
    // eFree: the one scene camera as the last mode left it, moved by
    // CameraMouseControl (its nearPlane setMode's 0.05).
    const bool freeModeCam = cameraMode == CameraMode::Free && mouseControl && !freeCamera && !fixedCamera;
    const bool startCam =
        (startCameraOut && !freeCamera && !carCam && !cockpitCam && !drivableCamOn && !freeModeCam) || fixedCamera;
    if (freeModeCam) {
        cam = sceneCamera;
    } else if (drivableCamOn) {
        // eDrivable: CameraDrivableManager::update's camera and splits.
        cam.matrix = drivableCam.matrix;
        cam.fov = drivableOut.fov;
        cam.nearPlane = drivableOut.nearPlane;
        cam.farPlane = drivableOut.farPlane;
        for (int i = 0; i < 4; ++i) splits[i] = drivableOut.splits[i];
    } else if (cockpitCam) {
        // eCockpit: CameraOnBoard::update's camera,
        // setShadowMapsSplits(1.3, 80, 250, 500).
        cam.matrix = onBoardCam.matrix;
        cam.fov = onBoardCam.fov;
        cam.nearPlane = onBoardCam.nearPlane;
        cam.farPlane = onBoardCam.farPlane;
        const float s[4] = {1.29999995f, 80.0f, 250.0f, 500.0f};
        for (int i = 0; i < 4; ++i) splits[i] = s[i];
    } else if (carCam) {
        // eCar: CameraCarManager::update's matrix and fov; the
        // nearPlane setMode left (0.05f); farPlane as the start
        // camera left it (15000).
        cam.matrix = carCameraOut->matrix;
        cam.fov = carCameraOut->fov;
        cam.nearPlane = sceneNearPlane;
        cam.farPlane = startCameraOut ? startCameraOut->farPlane : 15000.0f;
        for (int i = 0; i < 4; ++i) splits[i] = carCameraOut->splits[i];
    } else if (fixedCamera) {
        // --camera: the original's camera of a shot.
        cam.matrix = fixedCamera->matrix;
        cam.fov = fixedCamera->fov;
        cam.nearPlane = fixedCamera->nearPlane;
        cam.farPlane = fixedCamera->farPlane;
        for (int i = 0; i < 4; ++i) splits[i] = fixedCamera->splits[i];
    } else if (startCam) {
        cam.matrix = startCameraOut->matrix;
        cam.fov = startCameraOut->fov;
        cam.nearPlane = startCameraOut->nearPlane;
        cam.farPlane = startCameraOut->farPlane;
        for (int i = 0; i < 4; ++i) splits[i] = startCameraOut->splits[i];
    }
    const core::vec3f camPos{cam.matrix.M41, cam.matrix.M42, cam.matrix.M43};
    const bool modeSplits = startCam || carCam || cockpitCam || drivableCamOn;
    // CarLodManager::updateLodVisibility against the scene
    // camera of this frame (its caller — an Event<float> handler
    // the ctor registers — and its place in the frame are not read).
    sceneCameraMatrix = cam.matrix;
    sceneCamera = cam;
    if (session->carLods && session->carNode)
        carAvatar.isDriverHR = session->carLods->updateLodVisibility({cam.matrix.M41, cam.matrix.M42, cam.matrix.M43}, cam.fov,
                                                                     session->carNode->matrix, cameraMode == CameraMode::Track);
    // Sim::renderScene (0x14019e570): the mirror texture when
    // isCameraOnBoard(the focused car), or before its first render, or with
    // the virtual mirror's node active and isVirtualMirrorOn (eCockpit or
    // eDrivable). The 3D GUI node's switch around it is not ported.
    const bool dash = cameraMode == CameraMode::Drivable && drivableCamera && drivableCamera->currentMode == DrivableCamera::Dash;
    const bool onBoardNow = cameraMode == CameraMode::Cockpit || dash;
    const bool virtualMirrorOn = cameraMode == CameraMode::Cockpit || cameraMode == CameraMode::Drivable;
    const bool renderMirror =
        mirrorTextureRenderer && (onBoardNow || !mirrorTextureRenderer->hasBeenRendered ||
                                  (virtualMirrorRenderer && virtualMirrorRenderer->nodeVirtualMirror->isActive && virtualMirrorOn));
    // The pass runs when the screen draws the frame (after this returns):
    // it reaches the Sim through `this` only.
    screen.setScene([this, cam, aspect, modeSplits, splits, camPos, renderMirror](render::GraphicsManager& gm) {
        // WorldMatrixTraverser::traverse(rootNode), then the mirror.
        render::traverseWorldMatrices(*session->scene);
        render::PassCamera pass;
        pass.matrix = cam.matrix;
        pass.proj = cam.getPerspectiveMatrix(aspect);
        pass.view = cam.getViewMatrix();
        pass.lod = {camPos, cam.fov, 1.0f, nullptr};
        pass.clearMode = render::CameraClearMode::ColorAndDepth;
        pass.clearColor[3] = 1.0f;
        pass.maxLayer = 1.0e9f;
        pass.nearPlane = cam.nearPlane;
        pass.farPlane = cam.farPlane;
        // CameraShadowMapped::render (0x14020cec0): the shadow
        // maps, the screen's targets back, the main pass. The
        // viewport back to the screen is ours (the shadow pass
        // leaves the map's; who restores it in the original —
        // CameraForward::render — is not read).
        if (!shadowMaps) shadowMaps = std::make_unique<render::ShadowMaps>(gm, gm.videoSettings.shadowMapSize);
        // The mode's setShadowMapsSplits (CameraModeStart::
        // updateCar's, CameraCarManager::update's).
        if (modeSplits) shadowMaps->setShadowMapsSplits(splits[0], splits[1], splits[2], splits[3]);
        // The scene camera's skyBox (Camera +0x98).
        if (skyBox) pass.skyBox = [this](const render::RenderContext& ctx) { skyBox->render(ctx); };
        // Sim::initStaticCubemap's draw, at the first scene frame
        // (see load); the model deleted after it.
        if (sceneCube && staticCubemapModel && staticCubemapModel->root) {
            const render::LightingSettings frameLighting = gm.lightingSettings;
            if (postLoadLighting) {
                gm.lightingSettings = *postLoadLighting;
                gm.updateLightingSetttings();
            }
            renderStaticCubemap(*sceneCube, *staticCubemapModel->root, core::mat44f{}, pass.skyBox);
            gm.lightingSettings = frameLighting;
            gm.updateLightingSetttings();
            staticCubemapModel.reset();
        }
        // MirrorTextureRenderer::render before the scene camera's render
        // (ours: after the static cube map's one draw, which the original
        // makes before any frame).
        if (renderMirror) {
            MirrorRenderScene ms;
            ms.rootNode = session->scene.get();
            ms.particlesNode = session->particlesNode;
            ms.beforeCarsNode = session->beforeCarsNode;
            ms.idealLine = idealLine;
            ms.car = physicsSession ? &carAvatar : nullptr;
            mirrorTextureRenderer->render(0.0f, ms);
        }
        shadowMaps->shadowMapPass(pass, cam.matrix, cam.nearPlane, *session->scene);
        // CameraForward::render (0x14021fc40): after the shadow
        // maps, CubeMapRenderer::render(cubeMap, blurredNode, this).
        if (sceneCube) sceneCube->renderer.render(*sceneCube->cubeMap, *session->blurredNode, cam.matrix, pass.skyBox);
        kgl::kglSetRenderTargets(kgl::kglGetScreenRenderTarget(), kgl::kglGetScreenDepthTarget());
        gm.setViewport(0, 0, gm.videoSettings.width, gm.videoSettings.height);
        std::vector<kgl::KGLRenderTarget*> shadowRT;
        for (const auto& rt : shadowMaps->targets()) shadowRT.push_back(rt.kidDepth);
        render::renderPass(gm, pass, *session->scene, &shadowRT);
    });
}

} // namespace oac::app
