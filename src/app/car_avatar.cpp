#include "car_avatar.h"

#include "core/transform.h"
#include "physics/session.h"
#include "physics_avatar.h"
#include "physics_session.h"
#include "pit_stop.h"
#include "suspension_avatar.h"

#include "core/file.h"
#include "vfs/car_data.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace oac::app {

void CarAvatar::readVideoIni(const ks::INIReader* vi) {
    lockVirtualSteer = false;
    hideArmsInCockpit = false;
    if (!vi || !vi->hasSection("ASSETTOCORSA")) return;
    lockVirtualSteer = vi->getInt("ASSETTOCORSA", "LOCK_STEER") != 0;
    hideArmsInCockpit = vi->getInt("ASSETTOCORSA", "HIDE_ARMS") != 0;
    hideSteer = vi->getInt("ASSETTOCORSA", "HIDE_STEER") != 0;
}

void CarAvatar::initPhysicsInfo(physics::Car& car) {
    physicsInfo.steerLock = car.steerLock();
    physicsInfo.maxGear = static_cast<int>(car.drivetrain().gears.size()) - 2;
    physicsInfo.minHeightM = car.setupManager().minimumHeight_m;
    physicsInfo.powerClassIndex = car.powerClassIndex();
    physicsInfo.tyreCompounds = car.tyreCompounds; // Car::tyreCompounds
}

void CarAvatar::checkACD(const std::filesystem::path& root, const std::string& unixName,
                         const std::set<std::int32_t>& dlcKeys) {
    namespace fs = std::filesystem;
    const fs::path carDir = root / "content" / "cars" / unixName;
    const fs::path acd = carDir / "data.acd";
    std::vector<std::string> files;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(carDir / "data", ec))
        if (e.is_regular_file(ec)) files.push_back(e.path().filename().string());
    if (files.empty() || !fs::is_regular_file(acd, ec)) return;
    std::sort(files.begin(), files.end());
    // CarData::open reads data.acd when it exists (it does here).
    const vfs::CarData archive = vfs::CarData::open(carDir, dlcKeys);
    const std::string acdName = "content\\cars\\" + unixName + "\\data.acd";
    for (const std::string& name : files) {
        const std::string full = "content/cars/" + unixName + "/data/" + name;
        std::printf("Checking encryption on data file: %s file:%s agains:%s\n", acdName.c_str(), name.c_str(), full.c_str());
        std::string real;
        if (const auto bytes = core::readFile(root / full)) real.assign(bytes->begin(), bytes->end());
        const auto enc = archive.read(name);
        if (!enc) {
            std::printf("FILE DOES NOT EXISTS IN DATA\n");
            continue;
        }
        const std::string encrypted(enc->begin(), enc->end());
        if (real == encrypted) {
            std::printf("ok\n");
            continue;
        }
        std::printf("CHECK FAILED. Size real: %d  encrypted:%d\n", static_cast<int>(real.size()), static_cast<int>(encrypted.size()));
        for (std::size_t i = 0; i < real.size(); ++i) {
            if (i < encrypted.size() && real[i] == encrypted[i]) continue;
            std::printf("DIFFERENCE AT:%d\n", static_cast<int>(i));
            const int ii = static_cast<int>(i);
            const std::size_t from = ii - 10 < 1 ? 0u : static_cast<std::size_t>(ii - 10);
            const std::size_t count = static_cast<std::size_t>(ii + 10) - from;
            std::printf("REAL:\n%s\n", real.substr(from, count).c_str());
            std::printf("ENCR:\n%s\n", from < encrypted.size() ? encrypted.substr(from, count).c_str() : "");
            break;
        }
    }
}

void CarAvatar::attachTyreCompoundChannel() {
    if (!physics) return;
    physics->evOnTyreCompoundChanged.push_back([this](int tyre, int compound) {
        std::lock_guard<std::mutex> lock(chTyreCompoundMutex);
        chTyreCompound.emplace_back(tyre, compound);
    });
}

void CarAvatar::updateTyreCompoundChannel() {
    std::vector<std::pair<int, int>> items;
    {
        std::lock_guard<std::mutex> lock(chTyreCompoundMutex);
        items.swap(chTyreCompound);
    }
    for (const auto& [tyre, compound] : items) {
        currentTyreCompoundIndex[tyre] = compound;
        // evOnTyreCompoundChanged({tyre, compound, tyreCompounds[compound]}):
        // no handler ported.
    }
}

std::string CarAvatar::getTyreCompound(int i, bool current) const {
    if (current) {
        const int c = currentTyreCompoundIndex[i];
        return physicsInfo.tyreCompounds.at(static_cast<std::size_t>(c));
    }
    if (physics && static_cast<std::size_t>(i) < physics->tyre(0).compounds().size())
        return physics->tyre(0).compounds()[static_cast<std::size_t>(i)].shortName;
    return "";
}

int CarAvatar::getCurrentCompoundIdealPressure(int tyre) const {
    if (guid != 0 || !physics) return 0;
    const int c = currentTyreCompoundIndex[tyre];
    const auto& defs = physics->tyre(tyre).compounds();
    if (c < 0 || static_cast<std::size_t>(c) >= defs.size()) return 0;
    return static_cast<int>(defs[static_cast<std::size_t>(c)].idealPressure);
}

int CarAvatar::getCurrentCompoundStaticPressure(int tyre) const {
    if (guid != 0 || !physics) return 0;
    const int c = currentTyreCompoundIndex[tyre];
    const auto& defs = physics->tyre(tyre).compounds();
    if (c < 0 || static_cast<std::size_t>(c) >= defs.size()) return 0;
    return static_cast<int>(defs[static_cast<std::size_t>(c)].pressureStatic);
}

void CarAvatar::getDistancesOnSpline(const CarAvatar& other, float& ahead, float& behind) const {
    ahead = other.physicsState.normalizedSplinePosition - physicsState.normalizedSplinePosition;
    behind = physicsState.normalizedSplinePosition - other.physicsState.normalizedSplinePosition;
    if (ahead < 0.0f) ahead = ahead + 1.0f;
    if (behind < 0.0f) behind = behind + 1.0f;
    const float len = physicsSession->engine().trackAI.bestLapSpline.spline.length();
    ahead = len * ahead;
    behind = len * behind;
}

double CarAvatar::getTimeDifferenceOnSpline(const CarAvatar& other) const {
    float ahead = other.physicsState.normalizedSplinePosition - physicsState.normalizedSplinePosition;
    float behind = physicsState.normalizedSplinePosition - other.physicsState.normalizedSplinePosition;
    if (ahead < 0.0f) ahead = ahead + 1.0f;
    if (behind < 0.0f) behind = behind + 1.0f;
    const float len = physicsSession->engine().trackAI.bestLapSpline.spline.length();
    ahead = ahead * len;
    behind = behind * len;
    float t;
    if (behind <= ahead) {
        const float v = other.physicsState.speed <= 0.100000001f ? 0.100000001f : other.physicsState.speed;
        t = -(behind / v);
    } else {
        const float v = physicsState.speed <= 0.100000001f ? 0.100000001f : physicsState.speed;
        t = ahead / v;
    }
    return static_cast<double>(t * 1000.0f);
}

void CarAvatar::setFrontBias(int dir) {
    if (!physics) return;
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c, dir] { c->brakeSystem().setManualFrontBias(dir); }); // lambda 6daa985b
}

void CarAvatar::setNewPhysicsState(physics::CarPhysicsState s, float dt) {
    if (guid != 0) {
        // dt · 10.0f (0x41200000), clamped to [0, 1] (the original
        // evaluates the clamp once per channel; the value is the same).
        const float k8 = dt * 10.0f;
        float k = 1.0f;
        if (k8 <= 1.0f) k = k8 < 0.0f ? 0.0f : k8;
        s.steer = (s.steer - physicsState.steer) * k + physicsState.steer;
        s.gas = (s.gas - physicsState.gas) * k + physicsState.gas;
        s.brake = (s.brake - physicsState.brake) * k + physicsState.brake;
    }
    physicsState = std::move(s);
}

namespace {

// TrackAvatar::getSpawnPosition(set, index) (0x1401c8200): the node's local
// matrix; past the end the error line and identity.
core::mat44f spawnPosition(const PhysicsSession& s, const std::string& set, int index) {
    const auto spawns = s.spawnSet(set);
    if (index < 0 || static_cast<std::size_t>(index) >= spawns.size()) {
        std::printf("ERROR: REQUESTING SPAWN SET %s POSITION:%u  BUT ONLY %d\n", set.c_str(), static_cast<unsigned>(index),
                    static_cast<int>(spawns.size()));
        return core::mat44f{};
    }
    return spawns[static_cast<std::size_t>(index)];
}

} // namespace

void CarAvatar::setControlsLock(bool lock) {
    if (!physics) return;
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c, lock] { c->lockControls(lock); }); // lambda fcfb54b1
}

void CarAvatar::setControlsProvider(physics::ICarControlsProvider* p) {
    if (!physics) return;
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c, p] { c->setControllerProvider(p); }); // lambda da14ae35
}

void CarAvatar::lockControlsUntilTime(double time, double start, bool forceToPits) {
    if (!physics) return;
    if (forceToPits)
        std::printf("WARNING: lockControlsUntilTime(forceToPits): Car::getPitstopTime not ported; locked for `time` only\n");
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c, time, start] { c->lockControlsUntil(time, start); }); // lambda 82079022
}

void CarAvatar::forcePosition(const core::mat44f& m) {
    if (guid == 0 && pitStop) pitStop->state = PitStopState::Undefined;
    if (!physics) return;
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c, m] { physics::forceSpawnPosition(*c, m); }); // lambda 08739c0c
}

void CarAvatar::goToSpawnPosition(const std::string& set) {
    std::printf("goToSpawnPosition %s\n", set.c_str());
    const core::mat44f m = spawnPosition(*physicsSession, set, getSpawnPositionIndex(set));
    // physics->fuelLapEvaluator.setIgnoreLap(true): not ported.
    forcePosition(m);
}

int CarAvatar::getSpawnPositionIndex(const std::string& set) const {
    const auto it = spawnPositionIndices.find(set);
    return it == spawnPositionIndices.end() ? 0 : it->second;
}

void CarAvatar::setSpawnPositionIndex(const std::string& set, int index) {
    if (set == "PIT" && physics) {
        pitPosition = spawnPosition(*physicsSession, "PIT", index);
        physics->pitPosition = pitPosition;
    }
    spawnPositionIndices[set] = index;
}

bool CarAvatar::isInSpawnPosition(const std::string& set) const {
    const core::mat44f s = spawnPosition(*physicsSession, set, getSpawnPositionIndex(set));
    const float dx = physicsState.worldMatrix.M41 - s.M41;
    const float dy = physicsState.worldMatrix.M42 - s.M42;
    const float dz = physicsState.worldMatrix.M43 - s.M43;
    const float l2 = (dy * dy + dx * dx) + dz * dz;
    const float d = l2 != 0.0f ? std::sqrt(l2) : 0.0f;
    return d < 1.0f;
}

void CarAvatar::armFirstLap() {
    if (!physics) return;
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c] { c->transponder().armFirstLap(); }); // lambda b580276a
}

void CarAvatar::resetTimeTransponder() {
    if (!physics) return;
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c] { c->transponder().reset(); }); // lambda 0d49ab5f
}

void CarAvatar::setAbsEnabled(bool enabled, bool alsoPresent) {
    if (!physics) return;
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c, enabled, alsoPresent] { // lambda e474c10f
        c->abs().isActive = enabled;
        if (alsoPresent) c->abs().isPresent = enabled;
    });
}

void CarAvatar::setTcEnabled(bool enabled, bool alsoPresent) {
    if (!physics) return;
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c, enabled, alsoPresent] { // lambda c20ca043
        c->tractionControl().isActive = enabled;
        if (alsoPresent) c->tractionControl().isPresent = enabled;
    });
}

void CarAvatar::cycleAbsMode(int dir) {
    if (!physics || !physics->abs().isPresent) {
        std::printf("SYSTEM MESSAGE (not ported): ABS: Not available\n");
        return;
    }
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c, dir] { // lambda d71a477d
        if (c->abs().isPresent) c->abs().cycleMode(dir);
    });
}

void CarAvatar::cycleTcMode(int dir) {
    if (!physics || !physics->tractionControl().isPresent) {
        std::printf("SYSTEM MESSAGE (not ported): TC: Not available\n");
        return;
    }
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c, dir] { // lambda d9dfe53a
        if (c->tractionControl().isPresent) c->tractionControl().cycleMode(dir);
    });
}

void CarAvatar::setStabilityControl(float v) {
    if (!physics) return;
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c, v] { c->stabilityControl().gain = 0.0f < v ? v : 0.0f; }); // lambda d8d0fc56
}

void CarAvatar::setAutoBlip(bool on) {
    if (!physics) return;
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c, on] { // lambda 61f776a6
        c->autoBlip().isActive = on;
        if (!on && c->drivetrain().isShifterSupported) c->drivetrain().autoCutOffTime = 0.0;
    });
}

void CarAvatar::setAutoShifter(bool on) {
    if (!physics) return;
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c, on] { // lambda ab7cdad9
        c->autoShift().isActive = on;
        c->controlsProvider()->onAutoShifterChanged(on);
    });
}

void CarAvatar::setHeadlights(bool on) {
    if (!physics) return;
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c, on] { c->lightsOn = on; }); // lambda 365270ae
}

void CarAvatar::setGentleStop(bool on) {
    if (!physics) return;
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c, on] { c->isGentleStopping = on; }); // lambda a23e8c24
}

void CarAvatar::setUserFFGain(float gain) {
    if (!physics) return;
    userFFGain = gain;
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c, gain] { c->userFFGain = gain; }); // lambda 36e9a2bd
}

float CarAvatar::modifyUserFFGain(float delta) {
    if (physics && delta != 0.0f) {
        const float g = delta + userFFGain;
        float v = 200.0f; // 0x43480000
        if (g <= 200.0f) v = g < 0.0f ? 0.0f : g;
        userFFGain = v;
        physics::Car* c = physics;
        physicsAvatar->executeOnPhysicsThread([c, v] { c->userFFGain = v; }); // lambda e01e7b5c
    }
    return userFFGain;
}

void CarAvatar::setFFMult(float v) {
    if (!physics) return;
    physics::Car* c = physics;
    physicsAvatar->executeOnPhysicsThread([c, v] { c->ffMult = v; }); // lambda f9335739
}

void CarAvatar::setTyreCompound(int tyre, int index) {
    if (!physics) return;
    physics::Car* c = physics;
    const unsigned g = static_cast<unsigned>(guid);
    physicsAvatar->executeOnPhysicsThread([c, g, tyre, index] { // lambda 6045af83
        std::printf("Changing Car:%u  tyre:%d  compoundindex:%d\n", g, tyre, index);
        c->tyre(tyre).setCompound(index);
    });
}

void CarAvatar::setBallastKG(float kg) {
    if (!physics) return;
    physics::Car* c = physics;
    const int g = guid;
    physicsAvatar->executeOnPhysicsThread([c, g, kg] { // lambda 2ac618b7
        std::printf("Setting ballast for car %d to %f Kg\n", g, static_cast<double>(kg));
        c->setBallastKG(kg);
    });
}

void CarAvatar::setRestrictor(float value) {
    if (!physics) return;
    physics::Car* c = physics;
    const int g = guid;
    physicsAvatar->executeOnPhysicsThread([c, g, value] { // lambda 4c6ff5ab
        std::printf("Setting restrictor for car %d at: %f\n", g, static_cast<double>(value));
        c->setRestrictor(value);
    });
}

float CarAvatar::getRestrictor() const {
    // roundf is exact: no CRT difference to follow.
    return physics ? std::roundf(physics->drivetrain().acEngine.restrictor * 400.0f) : 0.0f;
}

bool CarAvatar::isAbsInAction() const {
    if (!physics) return false;
    if (!(0.100000001f < physicsState.brake)) return false;
    for (int i = 0; i < 4; ++i)
        if (1.0f != physics->tyre(i).absOverride()) return true;
    return false;
}

std::pair<unsigned, unsigned> CarAvatar::getABSMode() const {
    if (!physics) return {0u, 0u};
    const physics::ABS& a = physics->abs();
    return physics::assistCurrentMode(a.isActive, a.currentMode, a.valueCurve);
}

std::pair<unsigned, unsigned> CarAvatar::getTCMode() const {
    if (!physics) return {0u, 0u};
    const physics::TractionControl& t = physics->tractionControl();
    return physics::assistCurrentMode(t.isActive, t.currentMode, t.valueCurve);
}

float CarAvatar::getWingAngle(int i) const {
    if (!physics) return 0.0f;
    const physics::Wing& w = physics->aeroMap().wings[static_cast<std::size_t>(i)];
    return w.data.hasController ? w.status.inputAngle : w.status.angle;
}

bool CarAvatar::isCurrentLapValid() const {
    // ReplayManager::isInReplaymode: the replay mode is not ported (false).
    return physics && physics->transponder().getCuts() == 0;
}

core::vec3f CarAvatar::getRoadDirection() const {
    const core::vec3f p{physicsState.worldMatrix.M41, physicsState.worldMatrix.M42, physicsState.worldMatrix.M43};
    return physicsSession->engine().trackAI.bestLapSpline.spline.getSplineDirection(p);
}

void CarAvatar::setVisible(bool v) {
    bodyTransform->isActive = v;
    if (!suspensionAvatar) return;
    for (int i = 0; i < 4; ++i) {
        if (render::Node* n = suspensionAvatar->getSusTransform(i)) n->isActive = v;
        if (render::Node* n = suspensionAvatar->getWheelTransform(i)) n->isActive = v;
    }
}

void CarAvatar::readGraphicsOffset(const ks::INIReader& carIni) {
    graphicsOffset = carIni.getFloat3("BASIC", "GRAPHICS_OFFSET");
    graphicsPitchRotation = carIni.getFloat("BASIC", "GRAPHICS_PITCH_ROTATION") * 0.017453f;
}

void CarAvatar::initMirrorPosition(const ks::INIReader& carIni) {
    mirrorPosition = carIni.getFloat3("GRAPHICS", "MIRROR_POSITION");
    driverEyesPosition = carIni.getFloat3("GRAPHICS", "DRIVEREYES");
    mirrorPosition.y = driverEyesPosition.y;
    mirrorPosition.z = driverEyesPosition.z;
}

core::mat44f CarAvatar::bodyMatrix() const {
    return core::makeBodyMatrix(physicsState.worldMatrix, graphicsOffset, graphicsPitchRotation);
}

void CarAvatar::initGraphicSteerLock(const ks::INIReader* gp) {
    graphicSteerLockDegrees = physics ? physicsInfo.steerLock : 0.0f;
    if (!gp) return;
    const float maxDeg = gp->getFloat("STEER_ANIMATION", "MAX_DEGREES");
    if (maxDeg != 0.0f && maxDeg < graphicSteerLockDegrees) graphicSteerLockDegrees = maxDeg;
}

float CarAvatar::getGraphicSteerDeg() const {
    // physicsState.steer = controls.steer · steerLock (Car::getPhysicsState);
    // without a physics car the original returns physicsState.steer.
    if (!physics) return 0.0f;
    return (physicsState.steer / physicsInfo.steerLock) * graphicSteerLockDegrees;
}

void CarAvatar::updateEventTriggers() {
    // EventTriggerOnChange<int>::update (0x1400daef0) for evOnGearChanged.
    const int cur = physicsState.gear;
    if (cur != evOnGearChangedOld) {
        const OnValueChanged v{static_cast<float>(cur), static_cast<float>(evOnGearChangedOld)};
        for (auto& h : evOnGearChanged) h(v);
    }
    evOnGearChangedOld = cur;
}

void CarAvatar::update(const CarAvatarFrame& f) {
    // update (0x1400db830): after makeBodyMatrix (ours: bodyMatrix(), on
    // demand), the event triggers.
    updateEventTriggers();
    // The steering wheel: unless lockVirtualSteer on board,
    // steerTransformHR = XMMatrixMultiply(createFromAxisAngle((0,0,1),
    // getGraphicSteerDeg() · 0.017453f (0x3c8ef998)), orgSteerMatrix); else
    // orgSteerMatrix.
    const float graphicSteerDeg = getGraphicSteerDeg();
    if (steerTransformHR) {
        if (!lockVirtualSteer || !f.onBoard)
            steerTransformHR->matrix =
                core::mulXM(core::createFromAxisAngle({0.0f, 0.0f, 1.0f}, graphicSteerDeg * 0.0174530004f), orgSteerMatrix);
        else
            steerTransformHR->matrix = orgSteerMatrix;
    }
    // With lockVirtualSteer each driver's lockAnimation = on board (and the
    // locked position on board); HR active iff isDriverHR, LR the other.
    if (lockVirtualSteer)
        for (DriverModel* d : {driverModel_HR, driverModel_LR})
            if (d) {
                d->lockAnimation = f.onBoard;
                if (f.onBoard) d->setLockedPosition();
            }
    if (driverModel_HR) driverModel_HR->driverRoot->isActive = isDriverHR;
    if (driverModel_LR) driverModel_LR->driverRoot->isActive = !isDriverHR;
    // The shown driver: car 0 in eStart → hidden (CarAnimations opens the
    // door — the caller's); else shown unless eDash, the steer transform
    // with it; HIDE_ARMS / HIDE_STEER hide it on board.
    if (DriverModel* d = isDriverHR ? driverModel_HR : driverModel_LR) {
        if (f.cameraMode == CameraMode::Start) {
            d->setVisible(false);
        } else {
            d->setVisible(!f.dash);
            if (steerTransformHR) steerTransformHR->isActive = !f.dash;
            if (hideArmsInCockpit) d->setVisible(!f.onBoard);
            if (hideSteer) {
                d->setVisible(!f.onBoard);
                if (steerTransformHR) steerTransformHR->isActive = !f.onBoard;
            }
        }
    }
    // DriverModel::update, both (game objects of the CarAvatar, after its
    // own update).
    if (!physics) return;
    DriverCarState ds;
    ds.graphicSteerDeg = graphicSteerDeg;
    ds.world = f.worldMatrix;
    ds.accG = physicsState.accG;
    ds.gear = physicsState.gear;
    ds.maxGear = physicsInfo.maxGear;
    ds.engineRPM = physicsState.engineRPM;
    ds.gas = physicsState.gas;
    ds.speed = physicsState.speed;
    for (DriverModel* d : {driverModel_HR, driverModel_LR})
        if (d) d->update(f.dt, ds, f.sceneCamera, f.onBoard);
}

} // namespace oac::app
