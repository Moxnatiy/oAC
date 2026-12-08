#pragma once

// CarAvatar (acs.pdb, CarAvatar.obj): one car in the session — its nodes,
// its physics, its drivers. docs/functions/acs.md ("The car's 3D…",
// "CarAvatar"), docs/acs-port.md (this object is the first to move here:
// the rest of CarAvatar still lives in physics_session, session_view and
// camera_car_manager until its batch moves it).

#include "camera_car_manager.h"
#include "kscommon/ini_reader.h"
#include "core/math.h"
#include "driver_model.h"
#include "physics/car.h"
#include "render/scene.h"

#include <filesystem>
#include <map>
#include <cstdint>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace oac::app {

class PhysicsAvatar;
class PhysicsSession;
class PitStop;
class SuspensionAvatar;

// What CarAvatar::update reads of the Sim and its camera manager this frame.
struct CarAvatarFrame {
    float dt = 0.0f;
    CameraMode cameraMode = CameraMode::Start; // ACCameraManager::mode
    bool onBoard = false;                      // ACCameraManager::isCameraOnBoard(this)
    bool dash = false;                         // eDrivable's eDash on the focused car (this)
    core::mat44f worldMatrix;                  // physicsState.worldMatrix
    core::mat44f sceneCamera;                  // Sim::getSceneCamera()->matrix (DriverModel's cull)
};

// acs.pdb OnValueChanged: an EventTriggerOnChange's handler argument.
struct OnValueChanged {
    float currentValue = 0.0f;
    float oldValue = 0.0f;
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

    // What the main thread asks of the physics car: each queues a lambda on
    // PhysicsAvatar::executeOnPhysicsThread, and does nothing without a
    // physics car. docs/functions/acs.md, "CarAvatar's queued calls".
    void setControlsLock(bool lock);                               // 0x1400d9f00: Car::lockControls
    void setControlsProvider(physics::ICarControlsProvider* p);    // 0x1400d9f90: Car::setControllerProvider
    // lockControlsUntilTime (0x1400d8e20; lambda 82079022): forceToPits →
    // Car::getPitstopTime (not ported: a warning, `time` alone) and, for
    // car 0, a main-thread message; else Car::lockControlsUntil(time, start).
    void lockControlsUntilTime(double time, double start, bool forceToPits);
    // forcePosition(m) (0x1400d2f30): car 0 with a PitStop → its state
    // Undefined; the lambda (08739c0c) forceRotation(−row 3),
    // forcePosition(row 4, true), the damage reset (physics::forceSpawnPosition).
    void forcePosition(const core::mat44f& m);
    // goToSpawnPosition(set) (0x1400d3ae0): "goToSpawnPosition %S"; the
    // track's spawn at getSpawnPositionIndex(set); the fuel-lap evaluator's
    // ignoreLap (not ported); forcePosition.
    void goToSpawnPosition(const std::string& set);
    // getSpawnPositionIndex / setSpawnPositionIndex (0x1400d3730 /
    // 0x1400da760): CarRaceInfo's map (0 for a set not in it). Setting
    // "PIT" with a physics car also sets pitPosition and Car::pitPosition.
    int getSpawnPositionIndex(const std::string& set) const;
    void setSpawnPositionIndex(const std::string& set, int index);
    // isInSpawnPosition(set) (0x1400d8c40): |worldMatrix row 4 − the
    // spawn's| < 1.0f, with ((dy² + dx²) + dz²).
    bool isInSpawnPosition(const std::string& set) const;
    void armFirstLap();          // 0x1400d2300: TimeTransponder::armFirstLap
    void resetTimeTransponder(); // 0x1400d9b70: TimeTransponder::reset
    // setAbsEnabled / setTcEnabled(enabled, alsoPresent) (0x1400d9bc0 /
    // 0x1400da950): isActive = enabled; with alsoPresent isPresent too.
    void setAbsEnabled(bool enabled, bool alsoPresent);
    void setTcEnabled(bool enabled, bool alsoPresent);
    // cycleAbsMode / cycleTcMode(dir) (0x1400d2850 / 0x1400d2d60): reads
    // abs.isPresent / tractionControl.isPresent from the main thread; not
    // present → the system message "ABS"/"TC" "Not available" (SystemMessage
    // not ported: printed); else ABS/TractionControl::cycleMode queued.
    void cycleAbsMode(int dir);
    void cycleTcMode(int dir);
    // setStabilityControl(v) (0x1400da8c0): stabilityControl.gain = max(0, v).
    void setStabilityControl(float v);
    // setAutoBlip(on) (0x1400d9c50): autoBlip.isActive; off with
    // drivetrain.isShifterSupported → drivetrain.autoCutOffTime = 0.
    void setAutoBlip(bool on);
    // setAutoShifter(on) (0x1400d9d50): autoShift.isActive and the controls
    // provider's onAutoShifterChanged(on) (vtable +0x38).
    void setAutoShifter(bool on);
    void setHeadlights(bool on);  // 0x1400da340: Car::lightsOn
    void setGentleStop(bool on);  // 0x1400da280: Car::isGentleStopping
    // setUserFFGain (0x1400dad50): userFFGain here, Car::userFFGain there.
    // modifyUserFFGain(d) (0x1400d90f0): d ≠ 0 → clamp(gain + d, 0,
    // 200.0f (0x43480000)), queued the same way; returns the gain.
    void setUserFFGain(float gain);
    float modifyUserFFGain(float delta);
    float getUserFFGain() const { return userFFGain; } // 0x1400d3a90
    void setFFMult(float v);                           // 0x1400da160: Car::ffMult
    // setTyreCompound(tyre, index) (0x1400dabd0): "Changing Car:%u
    // tyre:%d  compoundindex:%d", Tyre::setCompound(index).
    void setTyreCompound(int tyre, int index);
    // setBallastKG (0x1400d9de0), setRestrictor (0x1400da6b0): the line, then
    // Car::setBallastKG / Car::setRestrictor.
    void setBallastKG(float kg);
    void setRestrictor(float value);

    // The getters. Those that read the physics car read it straight from the
    // main thread, as the original's do (the field may be mid-step); without
    // a physics car they give 0 / false (the network car's are not ported).
    float getBallastKG() const { return physics ? physics->ballastKG() : 0.0f; }   // 0x1400d3110
    float getFFMult() const { return physics ? physics->ffMult : 0.0f; }            // 0x1400d3490
    float getStabilityControl() const { return physics ? physics->stabilityControl().gain : 0.0f; } // 0x1400d37b0
    // getRestrictor (0x1400d3600) → Car::getRestrictor (0x140272140):
    // roundf(acEngine.restrictor · 400.0f (0x1404b374c)).
    float getRestrictor() const;
    bool isAbsAvailable() const { return physics && physics->abs().isPresent; }    // 0x1400d8a90
    bool isAbsEnabled() const { return physics && physics->abs().isActive && physics->abs().isPresent; } // 0x1400d8ab0
    // isAbsInAction (0x1400d8ae0): physicsState.brake > 0.1f (0x3dcccccd)
    // and some tyre's absOverride ≠ 1.
    bool isAbsInAction() const;
    bool isTcAvailable() const { return physics && physics->tractionControl().isPresent; } // 0x1400d8d90
    bool isTcEnabled() const {                                                      // 0x1400d8db0
        return physics && physics->tractionControl().isActive && physics->tractionControl().isPresent;
    }
    bool isTcInAction() const { return physics && physics->tractionControl().isInAction; } // 0x1400d8de0
    // getABSMode / getTCMode (0x1400d3050 / 0x1400d3820): {0, 0} without a
    // physics car, else ABS/TractionControl::getCurrentMode.
    std::pair<unsigned, unsigned> getABSMode() const;
    std::pair<unsigned, unsigned> getTCMode() const;
    // getWingAngle(i) (0x1400d3aa0): wing i's status.inputAngle when its
    // data.hasController, else status.angle.
    float getWingAngle(int i) const;
    // isCurrentLapValid (0x1400d8b50): not in a replay (ReplayManager not
    // ported: never) and the transponder's getCuts() == 0.
    bool isCurrentLapValid() const;
    // getActiveDriverModel (0x1400d30b0).
    DriverModel* getActiveDriverModel() const { return isDriverHR ? driverModel_HR : driverModel_LR; }
    // getRoadDirection (0x1400d3630): the best-lap spline's
    // getSplineDirection at physicsState.worldMatrix's translation.
    core::vec3f getRoadDirection() const;
    // isVisible / setVisible (0x1400d8e00 / 0x1400dade0): bodyTransform's
    // isActive; setVisible also each suspension avatar's sus and wheel
    // transforms (Node +0xd8).
    bool isVisible() const { return bodyTransform->isActive; }
    void setVisible(bool v);
    // getGraphicsOffset / setGraphicsOffset / setGraphicsPitchRotation
    // (0x1400d34e0 / 0x1400da310 / 0x1400da330): the fields.
    const core::vec3f& getGraphicsOffset() const { return graphicsOffset; }
    void setGraphicsOffset(const core::vec3f& v) { graphicsOffset = v; }
    void setGraphicsPitchRotation(float v) { graphicsPitchRotation = v; }
    // CarAvatar::initCommon (0x1400d56e0)'s car.ini [BASIC] GRAPHICS_OFFSET
    // and GRAPHICS_PITCH_ROTATION · 0.017453f (0x1400d5c5e), and
    // CarAvatar::update's body matrix: makeBodyMatrix(physicsState.
    // worldMatrix, graphicsOffset, graphicsPitchRotation).
    void readGraphicsOffset(const ks::INIReader& carIni);
    core::mat44f bodyMatrix() const;

    // The tyre compound channel: CarAvatar's handler on Car::
    // evOnTyreCompoundChanged pushes {tyre, compound} into chTyreCompound
    // (physics thread); updateFromChannels (0x1400dd390), after the laps and
    // splits, pops each: currentTyreCompoundIndex[tyre] = compound, then
    // evOnTyreCompoundChanged({tyre, compound, physicsInfo.tyreCompounds
    // [compound]}) (no handler ported).
    // checkACD (0x1400d2400), in CarAvatar's ctor: when content/cars/<car>/
    // data/ has files and data.acd exists, each file (Path::getFiles of
    // data\*.*; ours sorted by name) through FolderEncrypter::check
    // (0x14023ba90): "Checking encryption on data file: %S file:%S
    // agains:%S"; not in the archive → "FILE DOES NOT EXISTS IN DATA"; equal
    // texts → "ok"; else "CHECK FAILED. Size real: %d  encrypted:%d" and, at
    // the first differing character i, "DIFFERENCE AT:%d", "REAL:\n%S" and
    // "ENCR:\n%S" — each text from max(i − 10, 0) (i − 10 < 1 → 0) to i + 10
    // (the second clamp of the window is not read: here the text's end).
    // The texts compared byte for byte (the original's are UTF-8 decoded:
    // the same for ASCII). No car of the install has both, so it prints
    // nothing there.
    static void checkACD(const std::filesystem::path& root, const std::string& unixName,
                         const std::set<std::int32_t>& dlcKeys);
    void attachTyreCompoundChannel();
    void updateTyreCompoundChannel();
    int getTyreCompoundIndex(int tyre) const { return currentTyreCompoundIndex[tyre]; } // 0x1400d3a80
    // getTyreCompound(i, current) (0x1400d3980): current → physicsInfo.
    // tyreCompounds[currentTyreCompoundIndex[i]]; else, with a physics car
    // and i < tyres[0]'s compound count, compound i's shortName; else "".
    std::string getTyreCompound(int i, bool current) const;
    // getCurrentCompoundIdealPressure / StaticPressure(tyre) (0x1400d3180 /
    // 0x1400d32b0): car 0 with a physics car and a valid current index →
    // (int) the compound's modelData.idealPressure / pressureStatic; else 0.
    int getCurrentCompoundIdealPressure(int tyre) const;
    int getCurrentCompoundStaticPressure(int tyre) const;
    // getDistancesOnSpline(other, ahead, behind) (0x1400d3330): the spline
    // positions' differences wrapped into [0, 1) (+1.0f below 0), times the
    // best-lap spline's length.
    void getDistancesOnSpline(const CarAvatar& other, float& ahead, float& behind) const;
    // getTimeDifferenceOnSpline(other) (0x1400d3860): the same distances;
    // behind ≤ ahead → −(behind / other's speed), else ahead / this speed —
    // a speed ≤ 0.1f (0x1414196e0) taken as 0.1f — · 1000.0f (0x141419720).
    double getTimeDifferenceOnSpline(const CarAvatar& other) const;
    // setFrontBias(dir) (0x1400da1f0; lambda 6daa985b): BrakeSystem::
    // setManualFrontBias(dir) on the physics thread.
    void setFrontBias(int dir);
    // setSlipStreamEffects (0x1400da740): Car::setSlipStreamEffects, called
    // straight from the main thread.
    void setSlipStreamEffects(float receive, float speedFactor) {
        if (physics) physics->setSlipStreamEffects(receive, speedFactor);
    }
    // getScreenName (0x1400d36a0): the physics car's screenName, else
    // "REMOTE_CAR".
    std::string getScreenName() const { return physics ? physics->screenName : std::string("REMOTE_CAR"); }
    float getPackerRange(int i) const { return physics ? physics->suspension(i).getPackerRange() : 0.0f; } // 0x1400d3540
    int getAILapsToComplete() const { return physics ? physics->aiLapsToComplete : -1; }  // 0x1400d3090
    bool isRequestingPitStop() const { return physics && physics->isRequestingPitStop; } // 0x1400d8d70
    // hasPenalty (0x1400d3b70): 0 without a physics car; penaltyTime > 0 →
    // penaltyTimeAccumulator, else 0.
    double hasPenalty() const { return physics && 0.0 < physics->penaltyTime ? physics->penaltyTimeAccumulator : 0.0; }
    bool isMinSpeedPenaltyClearDisabled() const { return physics && physics->disableMinSpeedPenaltyClear; } // 0x1400d8d40
    bool getAutoBlip() const { return physics && physics->autoBlip().isActive; }    // 0x1400d30d0
    bool getAutoShifter() const { return physics && physics->autoShift().isActive; } // 0x1400d30f0
    physics::ICarControlsProvider* getControlsProvider() const {                     // 0x1400d3160
        return physics ? physics->controlsProvider() : nullptr;
    }
    physics::SetupManager* getSetupManager() const { return physics ? &physics->setupManager() : nullptr; } // 0x1400d3710
    physics::TimeTransponder* getTimeTransponder() const { return physics ? &physics->transponder() : nullptr; } // 0x1400d3960

    // CarAvatar::initCommonPostPhysics (0x1400d6190), the part read so far:
    // Documents' cfg/video.ini [ASSETTOCORSA] LOCK_STEER, HIDE_ARMS,
    // HIDE_STEER, all three when the section exists.
    void readVideoIni(const ks::INIReader* videoIni);
    // CarAvatar::initPhysics (0x1400d7660), its graphicSteerLockDegrees:
    // physics->steerLock, replaced by Documents' cfg/gameplay.ini
    // [STEER_ANIMATION] MAX_DEGREES when that is non-zero and smaller.
    void initGraphicSteerLock(const ks::INIReader* gameplayIni);
    // CarAvatar::initCommon's mirror position: car.ini [GRAPHICS]
    // MIRROR_POSITION (getFloat3), then DRIVEREYES into driverEyesPosition,
    // then mirrorPosition.y, .z = driverEyesPosition.y, .z — only
    // MIRROR_POSITION's x stays (acs.md "The mirrors").
    void initMirrorPosition(const ks::INIReader& carIni);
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
    // The event triggers' walk in update (0x1400db830, after makeBodyMatrix):
    // each trigger's update. The only trigger the ctor puts in eventTriggers
    // is evOnGearChanged, an EventTriggerOnChange<int> attached to
    // physicsState.gear with old 0; its update (0x1400daef0): when the
    // attached value differs from old, the handlers get {(float)current,
    // (float)old}; then old = current.
    void updateEventTriggers();
    std::vector<std::function<void(const OnValueChanged&)>> evOnGearChanged; // the trigger's handlers
    int evOnGearChangedOld = 0;                                              // the trigger's old value

    // acs.pdb fields (the ones these methods use).
    // physics (the Car): set in initPhysics; after the physics thread
    // starts, only code queued onto that thread may touch it.
    physics::Car* physics = nullptr;
    physics::CarPhysicsState physicsState;    // 0x268: PhysicsAvatar::update, once per frame
    CarPhysicsInfo physicsInfo;               // 0xe40
    std::vector<physics::WingState> wingsStatus; // 0xfa0
    int guid = 0;                             // 0x1158: the car's index (car 0: the player)
    ks::wstring unixName;                     // 0x138: the car's folder name
    ks::wstring currentSkin;                  // CarAvatar::currentSkin: the skin folder's name (getCurrentSkin 0x140096eb0)
    // DriverInfo (acs.pdb, 0x80): setDriverInfo (0x1400da0b0) from
    // initOffline's [CAR_n] DRIVER_NAME and NATION_CODE; team and
    // nationality set "" there.
    struct DriverInfo {
        ks::wstring name;        // 0x0
        ks::wstring team;        // 0x20
        ks::wstring nationality; // 0x40
        ks::wstring nationCode;  // 0x60 — not used yet
    } driverInfo;
    float userFFGain = 1.0f;                  // CarAvatar::userFFGain
    core::vec3f graphicsOffset{};             // CarAvatar::graphicsOffset
    core::vec3f mirrorPosition{};             // 0x120: initMirrorPosition (the ctor's and initCommon's 0 first)
    core::vec3f driverEyesPosition{};         // CarAvatar::driverEyesPosition: car.ini [GRAPHICS] DRIVEREYES
    float graphicsPitchRotation = 0.0f;       // CarAvatar::graphicsPitchRotation (radians)
    SuspensionAvatar* suspensionAvatar = nullptr; // CarAvatar::suspensionAvatar
    core::mat44f pitPosition;                 // CarAvatar::pitPosition
    std::map<std::string, int> spawnPositionIndices; // raceInfo's (CarRaceInfo)
    int currentTyreCompoundIndex[4] = {0, 0, 0, 0};  // 0x1258: 0 from the ctor
    std::mutex chTyreCompoundMutex;                  // chTyreCompound (0x1020), a BufferedChannel
    std::vector<std::pair<int, int>> chTyreCompound;
    // Ours: what the CarAvatar reaches through its Sim — sim->physicsAvatar,
    // the physics session (the car and the track's spawn sets), sim->pitStop.
    PhysicsAvatar* physicsAvatar = nullptr;
    PhysicsSession* physicsSession = nullptr;
    PitStop* pitStop = nullptr;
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
