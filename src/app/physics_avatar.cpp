#include "physics_avatar.h"

#include "car_avatar.h"
#include "physics_session.h"

#include <cstdio>

namespace oac::app {

PhysicsAvatar::PhysicsAvatar(PhysicsSession& session, const std::filesystem::path& root,
                             const std::filesystem::path& documentsCfg, std::function<double()> clockMs,
                             std::function<void(std::function<void()>)> executeOnMainThread)
    : engine(session.engine()), driveThread(session.engine(), root, documentsCfg, std::move(clockMs)),
      executeOnMainThread_(std::move(executeOnMainThread)) {
    // The ctor's handlers, in its order: evOnPreStep → stepCommandQueue
    // (lambda ac4834ed, 0x140121af0); evPhysicsStepCompleted →
    // onPhysicsStepCompleted (lambda 0315ffb6, 0x140121a50); evOnFlagEvent
    // and Sim's evOnNewSession (lambda 5253f544 → 910a5785: the session
    // info on the physics thread) — PhysicsSession::create applies the
    // first session itself (not ported as a handler).
    engine.onPreStep.push_back([this](double) { stepCommandQueue(); });
    driveThread.evPhysicsStepCompleted.push_back([this](double t) { onPhysicsStepCompleted(t); });
}

PhysicsAvatar::~PhysicsAvatar() { shutdown(); }

void PhysicsAvatar::updateCrossThreadValues() {
    // The temperatures: when the engine's differ from temperatureInfoPT,
    // PT takes them and a main-thread lambda (ff490ca0, 0x140121b10) writes
    // them into temperatureInfo.
    const float ambient = engine.ambientTemperature;
    if (ambient != temperatureInfoPT.ambientTemperature || engine.roadTemperature != temperatureInfoPT.roadTemperature) {
        temperatureInfoPT.ambientTemperature = ambient;
        const float road = engine.roadTemperature;
        temperatureInfoPT.roadTemperature = road;
        executeOnMainThread_([this, ambient, road] {
            temperatureInfo.ambientTemperature = ambient;
            temperatureInfo.roadTemperature = road;
        });
    }
    // The wind: compared with windData itself, which only the main-thread
    // lambda (11151673, 0x140121a60) writes — directionDEG, then
    // Speed::Speed(speed) (0x140239990: value = speed) — so every step
    // until the main thread has run one posts another.
    const float dir = engine.wind.directionDeg;
    if (dir != windData.directionDEG || engine.wind.speed != windData.speed) {
        const float speed = engine.wind.speed;
        executeOnMainThread_([this, dir, speed] {
            windData.directionDEG = dir;
            windData.speed = speed;
        });
    }
}

void PhysicsAvatar::onPhysicsStepCompleted(double physicsTime) {
    updateCrossThreadValues();
    {
        std::lock_guard<std::mutex> lock(mutex);
        engine.getPhysicsStates(currentStates, wingStates);
        stepCounterPT = engine.stepCounter();
        // dynamicTrackStatusPT = the track's dynamicGripLevel and
        // (dynamicTrack.enabled || isExternal): the dynamic track is not
        // ported — {false, 1} stays.
    }
    // DRSManager::wasRaceSwitchedOn(car 0) → a main-thread system message
    // (lambda 8769fcaf, "DRS available for overtake"): DRS not ported.
    OnPhysicsStepCompleted ev;
    ev.physicsTime = physicsTime;
    ev.states = &currentStates;
    for (auto& h : evOnStepCompleted) h(ev);
}

void PhysicsAvatar::update(float dt, const std::vector<CarAvatar*>& cars) {
    if (isPaused) return;
    physicsLateLoops = driveThread.physicsLateLoops;
    occupancy = driveThread.occupancy;
    cpuTimeMS = driveThread.cpuTimeAtomic;
    std::vector<physics::CarPhysicsState> states;
    std::vector<std::vector<physics::WingState>> wings;
    {
        std::lock_guard<std::mutex> lock(mutex);
        states = currentStates;
        wings = wingStates;
        dynamicTrackStatus = dynamicTrackStatusPT;
        stateStepCounter = stepCounterPT;
    }
    // useMatrixSmoothing (false): the time-corrected matrices are skipped.
    if (states.size() != cars.size()) return;
    for (std::size_t i = 0; i < states.size(); ++i) {
        cars[i]->setNewPhysicsState(states[i], dt);
        cars[i]->wingsStatus = wings[i];
    }
}

void PhysicsAvatar::startPhysics() {
    std::printf("STARTING PHYSICS ENGINE\n");
    if (!driveThread.hasStarted) driveThread.start();
}

void PhysicsAvatar::pausePhysics(bool pause) {
    isPaused = pause;
    if (!pause) {
        driveThread.start();
        return;
    }
    driveThread.isPaused = true;
}

void PhysicsAvatar::shutdown() {
    if (driveThread.hasStarted) driveThread.stop();
}

} // namespace oac::app
