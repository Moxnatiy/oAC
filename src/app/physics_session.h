#pragma once

// Car 0 and the track in our physics, built in RaceManager::initOffline's
// order (docs/functions/acs.md "The session's entry"; the same pieces and
// order as tools/rest_probe): applyRaceIni, the track's surfaces, the car
// (Car::Car with the main thread's rand), DynamicTempData, the driving
// assists, the collider mesh, the controls provider (CarAvatar::
// initControls: the keyboard; without one brake 1, as the original's page
// shows at rest), then the physics thread's queue:
// generateWind, goToSpawnPosition("PIT"), the session (onNewSession), the
// session's SPAWN_SET, the setup screen. Stepped on the physics thread by
// PhysicsAvatar's PhysicsDriveThread; once that thread has started, the
// car, the track and the engine belong to it — the main thread reads
// CarAvatar::physicsState and queues work with executeOnPhysicsThread. Not
// ported: AI cars, the other race.ini cars.

#include "config/ini.h"
#include "core/random.h"
#include "physics_avatar.h"
#include "physics/keyboard_car_control.h"
#include "physics/session.h"
#include "physics/session_setup.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace oac::app {

class PhysicsSession {
public:
    // Null after printing the error. `beforeCar` runs where initOffline's
    // car loop draws the skin (after applyRaceIni's draws, before
    // Car::Car's): the caller's chooseSkin.
    // `keyDown`: GetAsyncKeyState for CarAvatar::initControls' keyboard
    // provider (controls.ini [HEADER] INPUT_METHOD=KEYBOARD); null: no
    // provider (the caller sets car().controls itself — --drive).
    static std::unique_ptr<PhysicsSession> create(const std::filesystem::path& root, const std::string& track,
                                                  const std::string& car, const config::Ini& raceIni,
                                                  const std::filesystem::path& documentsCfg, core::CrtRandom& mainRandom,
                                                  const std::function<void()>& beforeCar,
                                                  physics::KeyboardCarControl::KeyDown keyDown = {});

    // PhysicsAvatar::executeOnPhysicsThread (the avatar set by setAvatar):
    // queued, run in order by the next step's evOnPreStep.
    void setAvatar(PhysicsAvatar* avatar) { avatar_ = avatar; }
    void executeOnPhysicsThread(std::function<void()> f) { avatar_->executeOnPhysicsThread(std::move(f)); }
    // CarAvatar::setControlsLock (0x1400d9f00): lambda fcfb54b1 →
    // Car::lockControls(lock) on the physics thread.
    void setControlsLock(bool lock) {
        executeOnPhysicsThread([this, lock] { car_->lockControls(lock); });
    }
    // CarAvatar::lockControlsUntilTime(time, start, forceToPits)
    // (0x1400d8e20): lambda 82079022 (0x1400cf530) — forceToPits: the
    // lock lasts Car::getPitstopTime(…).total · 1000 + time and, for car
    // 0, a main-thread lambda (not ported: a message); else
    // Car::lockControlsUntil(time, start).
    void lockControlsUntilTime(double time, double start, bool forceToPits);
    // CarAvatar::setControlsProvider (0x1400d9f90): lambda da14ae35 →
    // Car::setControllerProvider on the physics thread.
    void setControlsProvider(physics::ICarControlsProvider* p) {
        executeOnPhysicsThread([this, p] { car_->setControllerProvider(p); });
    }
    // The keyboard provider initControls made; null without one.
    physics::KeyboardCarControl* keyboard() { return keyboard_.get(); }

    // CarAvatar::bodyMatrix: makeBodyMatrix(physicsState.worldMatrix, car.ini
    // GRAPHICS_OFFSET, GRAPHICS_PITCH_ROTATION · 0.017453).
    core::mat44f bodyMatrix(const core::mat44f& worldMatrix) const;
    // The physics car: the physics thread's (or before it starts).
    physics::Car& car() { return *car_; }
    // PhysicsEngine::stepCounter, physics thread only.
    std::uint32_t stepCounter() const { return engine_.stepCounter(); }
    // The track's collision (Track::rayCast's).
    const physics::TrackSurfaces& trackSurfaces() const { return track_->surfaces; }
    // CarAvatar::pitPosition: the PIT spawn the car was given (entry 0).
    const core::mat44f& pitPosition() const { return pitPosition_; }
    // car.ini [GRAPHICS] DRIVEREYES (CarAvatar::driverEyesPosition).
    core::vec3f driverEyesPosition() const { return driverEyes_; }
    // CarAvatar::openINI: one of the car's data files (data.acd first);
    // nullopt when it is absent.
    std::optional<config::Ini> carDataIni(const std::string& name) const;
    physics::PhysicsEngine& engine() { return engine_; }
    // CarAvatar::goToSpawnPosition(set)'s physics-thread lambda: entry 0 of
    // the track's set (the car's index, 0). Physics thread only — the main
    // thread queues it.
    void goToSpawnPosition(const std::string& set);
    // CarAvatar::lapQueue (+0x11f8) and splitQueue (+0x1220), BufferedChannels:
    // the transponder's events pushed on the physics thread; CarAvatar::
    // updateFromChannels (0x1400dd390) takes them once per frame, laps first.
    std::vector<physics::OnLapCompletedEvent> takeLaps() {
        std::lock_guard<std::mutex> lock(channelMutex_);
        return std::exchange(lapQueue_, {});
    }
    std::vector<physics::OnSectorSplitEvent> takeSplits() {
        std::lock_guard<std::mutex> lock(channelMutex_);
        return std::exchange(splitQueue_, {});
    }

private:
    PhysicsSession() : engine_(core_) {}
    physics::PhysicsCore core_;
    physics::PhysicsEngine engine_;
    std::unique_ptr<physics::TrackPhysics> track_;
    std::unique_ptr<physics::CarFilesOwned> files_;
    std::unique_ptr<physics::Car> car_;
    core::CrtRandom physicsRandom_;
    PhysicsAvatar* avatar_ = nullptr;
    core::vec3f graphicsOffset_, driverEyes_;
    core::mat44f pitPosition_;
    float graphicsPitchRad_ = 0.0f;
    std::mutex channelMutex_;
    std::vector<physics::OnLapCompletedEvent> lapQueue_;
    std::vector<physics::OnSectorSplitEvent> splitQueue_;
    std::unique_ptr<physics::KeyboardCarControl> keyboard_;
};

} // namespace oac::app
