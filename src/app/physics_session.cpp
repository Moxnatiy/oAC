#include "physics_session.h"

#include "core/transform.h"
#include "physics/driving_assists.h"

#include <cstdio>

namespace oac::app {

std::unique_ptr<PhysicsSession> PhysicsSession::create(const std::filesystem::path& root, const std::string& track,
                                                       const std::string& car, const config::Ini& race,
                                                       const std::filesystem::path& documentsCfg, core::CrtRandom& mainRandom,
                                                       const std::function<void()>& beforeCar) {
    std::unique_ptr<PhysicsSession> s(new PhysicsSession());
    std::string error;
    s->track_ = physics::loadTrackPhysics(s->core_, root, track, &error);
    if (!s->track_) {
        std::printf("ERROR: %s\n", error.c_str());
        return nullptr;
    }
    // TrackAvatar::initTimeLines, in TrackAvatar's ctor — before any car.
    physics::initTrackAI(s->engine_, root / "content" / "tracks" / track);
    physics::initTimeLines(s->engine_.trackTiming, s->engine_.trackAI.bestLapSpline, s->track_->modelPointers());
    s->files_ = physics::loadCarFiles(root, car, &error);
    if (!s->files_) {
        std::printf("ERROR: %s\n", error.c_str());
        return nullptr;
    }
    // PhysicsEngine's ctor values (0x140262430), then initOffline's
    // [TEMPERATURE] and wind (physics/session_setup.h).
    s->engine_.ambientTemperature = 26.0f;
    s->engine_.roadTemperature = 30.0f;
    const physics::WindSettings wind = physics::applyRaceIni(race, s->engine_, mainRandom).wind;
    if (beforeCar) beforeCar();
    s->car_ = std::make_unique<physics::Car>(s->core_, s->engine_, s->track_->surfaces, s->files_->files(&mainRandom, car));
    physics::makeDynamicTempData(s->engine_, mainRandom);
    s->car_->setupManager().carName = car;
    // DrivingAssistManager's ctor on car 0: Documents' cfg/assists.ini and
    // cfg/controls.ini.
    const auto assists = config::Ini::load((documentsCfg / "assists.ini").string());
    const auto controls = config::Ini::load((documentsCfg / "controls.ini").string());
    physics::DrivingAssists::read(assists ? &*assists : nullptr, controls ? &*controls : nullptr).apply(*s->car_, s->engine_);
    physics::loadColliderMesh(*s->car_, root, car, *s->files_->car);
    // The controls locked while the ESC menu holds the car (brake 1, the
    // page at rest; docs/research/03-car-at-rest.md).
    s->car_->controls.brake = 1.0f;
    s->engine_.addCar(s->car_.get());
    // The physics thread's queue, in order.
    const auto pits = s->track_->spawnSet("PIT");
    if (pits.empty()) {
        std::printf("ERROR: no AC_PIT_0 in content/tracks/%s\n", track.c_str());
        return nullptr;
    }
    physics::SessionInfo session;
    session.type = race.getInt("SESSION_0", "TYPE").value_or(0);
    session.laps = race.getInt("SESSION_0", "LAPS").value_or(0);
    session.timeSecs = static_cast<double>(race.getFloat("SESSION_0", "DURATION_MINUTES").value_or(0.0f) * 60.0f);
    // PhysicsAvatar's lambda 910a5785 copies startTimeMS = session.
    // startTime: an offline race's is DBL_MAX until RaceManager::startRace
    // (setCurrentSession, 0x140140df0), so the lap clock stands until the
    // start. Other sessions: ksGetTime() at setCurrentSession — 0 here (the
    // physics clock has not started; not measured against the original).
    if (session.type == 3) session.startTimeMS = 1.7976931348623157e+308;
    std::string spawnSet = race.getString("SESSION_0", "SPAWN_SET");
    if (spawnSet.empty()) spawnSet = "PIT";
    const auto second = s->track_->spawnSet(spawnSet);
    if (second.empty()) {
        std::printf("ERROR: no AC_%s_0 in content/tracks/%s\n", spawnSet.c_str(), track.c_str());
        return nullptr;
    }
    physics::generateWind(wind, s->engine_, s->physicsRandom_);
    physics::goToSpawnPosition(*s->car_, "PIT", pits[0]);
    s->engine_.onNewSession(session);
    physics::goToSpawnPosition(*s->car_, spawnSet, second[0]);
    if (s->files_->setup) s->car_->applySetupScreen(*s->files_->setup, *s->files_->tyres);
    // CarAvatar's graphics offset and pitch (CarAvatar::initCommon).
    s->graphicsOffset_ = s->files_->car->getVector3("BASIC", "GRAPHICS_OFFSET").value_or(core::vec3f{});
    s->graphicsPitchRad_ = s->files_->car->getFloat("BASIC", "GRAPHICS_PITCH_ROTATION").value_or(0.0f) * 0.017453f;
    s->driverEyes_ = s->files_->car->getVector3("GRAPHICS", "DRIVEREYES").value_or(core::vec3f{});
    s->pitPosition_ = pits[0];
    // CarAvatar's handlers on the Car's evOnLapCompleted / evOnSectorSplit:
    // into the queues (BufferedChannel).
    PhysicsSession* self = s.get();
    s->car_->transponder().evOnLapCompleted.push_back([self](const physics::OnLapCompletedEvent& e) { self->lapQueue_.push_back(e); });
    s->car_->transponder().evOnSectorSplit.push_back([self](const physics::OnSectorSplitEvent& e) { self->splitQueue_.push_back(e); });
    return s;
}

void PhysicsSession::goToSpawnPosition(const std::string& set) {
    const auto spawns = track_->spawnSet(set);
    if (spawns.empty()) {
        std::printf("ERROR: no AC_%s_0 in the track\n", set.c_str());
        return;
    }
    physics::goToSpawnPosition(*car_, set, spawns[0]);
}

void PhysicsSession::update(double nowMs) {
    if (!started_) {
        // The thread starts with the clock at now (STARTING PHYSICS ENGINE).
        loop_.setCurrentTime(nowMs);
        started_ = true;
    }
    loop_.run(nowMs, [this](float dt, double physicsTime, double gameTime) {
        if (beforeStep) beforeStep(engine_.stepCounter() + 1, physicsTime);
        engine_.step(dt, physicsTime, gameTime);
    });
}

std::optional<config::Ini> PhysicsSession::carDataIni(const std::string& name) const {
    const auto b = files_->data.read(name);
    if (!b) return std::nullopt;
    return config::Ini::parse(std::string(b->begin(), b->end()), name);
}

core::mat44f PhysicsSession::bodyMatrix() const {
    return core::makeBodyMatrix(car_->body().getWorldMatrix(), graphicsOffset_, graphicsPitchRad_);
}

} // namespace oac::app
