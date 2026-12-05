#pragma once

// CarAudioFMOD (acs.pdb, 0x4b8; a GameObject "CARAUDIO", child of the
// CarAvatar): the car's sounds over ksAudioFMOD — the engine, gears, wind,
// bodywork, dirt, horn, backfires, traction control, transmission, limiter,
// turbo, the wheels, the skids, the surfaces and the collisions
// (docs/functions/ksAudioFMOD.md, "CarAudioFMOD").

#include "audio/audio_engine.h"
#include "camera_car_manager.h"
#include "camera_drivable_manager.h"
#include "car_avatar.h"
#include "core/math.h"
#include "kscommon/ini_reader.h"
#include "ksgame/game_object.h"

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace oac::app {

// acs.pdb MixVolumes (0x24); the ctor (0x140064a40) reads Documents'
// cfg/audio.ini (INIReaderDocuments; null: not opened).
struct MixVolumes {
    explicit MixVolumes(const ks::INIReader* audioIni);
    float windVolume = 1.0f;          // 0x0: [LEVELS] WIND
    float tyresVolume = 1.0f;         // 0x4: TYRES
    float surfacesVolume = 1.0f;      // 0x8: SURFACES
    float dirtVolume = 1.0f;          // 0xc: DIRT_BOTTOM
    float engineVolume = 1.0f;        // 0x10: ENGINE
    float transmissionVolume = -1.0f; // 0x14: TRANSMISSION
    float opponentsVolume = 1.0f;     // 0x18: OPPONENTS
    float tyresMult = 1.5f;           // 0x1c
    float engineMult = 1.5f;          // 0x20
};

// acs.pdb SkidParams (0x14); the ctor (0x140065110) reads Documents'
// cfg/audio.ini [SKIDS] ENTRY_POINT.
struct SkidParams {
    explicit SkidParams(const ks::INIReader* audioIni);
    float entryPoint = 0.5f;          // 0x0
    float pitchBase = 0.75f;          // 0x4
    float pitchGain = 0.800000012f;   // 0x8 (0x3f4ccccd)
    float volumeGain = 2.5f;          // 0xc
    float smoothAlhpa = 59.9999962f;  // 0x10 (0x426fffff; acs.pdb's spelling)
};

// acs.pdb SmoothValue (0x8).
struct SmoothValue {
    float alpha = 0.0f; // 0x0
    float value = 0.0f; // 0x4
    // update(target, dt) (0x140067eb0).
    void update(float target, float dt);
};

// What CarAudioFMOD reads of the Sim and its ACCameraManager (the
// original reaches them through car->sim and its cameraManager field).
struct CarAudioHost {
    // Sim::getFocusedCarIndex.
    std::function<int()> focusedCarIndex;
    // ACCameraManager::mode; null: no camera manager (cameraManager null).
    const CameraMode* cameraMode = nullptr;
    // ACCameraManager's cameraCar (eCar), its car's CameraCarDefinitions,
    // and the eDrivable manager (absent: not built).
    const CameraCarManager* cameraCar = nullptr;
    const std::vector<CameraCarDefinition>* carCameras = nullptr;
    const std::optional<CameraDrivableManager>* drivable = nullptr;
    // CarAvatar::isInPit (0x1400d8bd0).
    std::function<bool()> isInPit;
    // carNode->isActive (Node +0xd8, CarAvatar::isConnected's byte).
    std::function<bool()> isConnected;
    // car.ini's openINI for the car's data files (data.acd first).
    std::function<std::optional<ks::INIReader>(const std::string&)> openCarIni;
};

// CameraDrivableManager::shouldUseInternalSounds (0x1400c69b0).
bool drivableShouldUseInternalSounds(const CameraDrivableManager& m);

class CarAudioFMOD : public ksgame::GameObject {
public:
    // acs.pdb CarAudioFMOD::CollisionSound.
    enum CollisionSound : int { CAR = 0, TRACK = 1, OBJECT = 2, COUNT = 3, SURFACE = 4 };
    // acs.pdb ENGINEPOSITION.
    enum EnginePosition : int { UNSPECIFIED = 0, FRONT = 1, REAR = 2 };
    // acs.pdb GearChangeRequestDirection.
    enum class GearChangeRequestDirection : int { UpShift = 0, DownShift = 1 };
    // acs.pdb CarAudioFMOD::SurfaceList.
    struct SurfaceList {
        ks::wstring path;
        audio::AudioEvent* event = nullptr;
    };

    // The ctor (0x140062830). `unixName`: the car's folder; `audioIni`:
    // Documents' cfg/audio.ini (null: not opened). The caller attaches
    // onGearChanged to CarAvatar's evOnGearChanged (the ctor's handler).
    CarAudioFMOD(CarAvatar* car, ksgame::Game* game, audio::AudioEngine* engine, const ks::wstring& unixName,
                 const ks::INIReader* audioIni, CarAudioHost host);
    // ~CarAudioFMOD (0x1400653e0).
    ~CarAudioFMOD() override;

    // renderAudio (0x1400669b0).
    void renderAudio(float dt) override;

    // The ctor's handler on CarAvatar::evOnGearChanged (lambda d03eec0d,
    // 0x140065910).
    void onGearChangedEvent(const OnValueChanged& v);
    // onGearChanged(dir) (0x140066670).
    bool onGearChanged(GearChangeRequestDirection dir);
    // onCarHit (0x140066480), from Sim::stepPhysicsEvent: `force` the
    // event's param2 (Car::onCollisionCallBack's contact depth), `a` its
    // param3 (−1), `speed` its relative speed along the normal (already
    // · 3.5999999 in Car::onCollisionCallBack; onCarHit's Speed conversion
    // multiplies again); `category`: the other geom's getGroup.
    void onCarHit(float force, const core::vec3f& pos, const core::vec3f& normal, float a, float speed, unsigned category);
    // The ctor's handlers on evOnDownshiftProtection (lambda 6ab0168b,
    // 0x1400658a0) and evOnBackfireTriggered (lambda 4e787c02,
    // 0x140065750); their triggers are not ported.
    void onDownshiftProtection(int guid);
    void onBackfireTriggered();

    bool isExternalCamera() const;        // 0x1400663d0
    bool isOpponentCar() const;           // 0x140066460
    bool shouldUseInternalSounds() const; // 0x140067810

    CarAvatar* car = nullptr;                                   // 0x58
    // 0x60 cameraManager: ours is host.cameraMode.
    std::array<std::unique_ptr<audio::AudioEvent>, 3> hitEvents;    // 0x68
    std::array<std::unique_ptr<audio::AudioEvent>, 3> scrapeEvents; // 0x80
    float scrapeDecays[3] = {};                                 // 0x98
    audio::AudioEvent dirtEvent;                                // 0xa8
    audio::AudioBankRef bank;                                   // 0xf0
    MixVolumes mixVolumes;                                      // 0x118
    audio::AudioEvent engineExtEvent;                           // 0x140
    audio::AudioEvent engineIntEvent;                           // 0x188
    audio::AudioEvent gearExtEvent;                             // 0x1d0
    audio::AudioEvent gearIntEvent;                             // 0x218
    audio::AudioEvent bodyworkEvent;                            // 0x260
    audio::AudioEvent windEvent;                                // 0x2a8
    std::unique_ptr<audio::AudioEvent> downShiftEvent;          // 0x2f0
    std::unique_ptr<audio::AudioEvent> hornEvent;               // 0x2f8
    std::unique_ptr<audio::AudioEvent> gearGrindEvent;          // 0x300
    std::unique_ptr<audio::AudioEvent> backfireExtEvent;        // 0x308
    std::unique_ptr<audio::AudioEvent> backfireIntEvent;        // 0x310
    std::unique_ptr<audio::AudioEvent> tractionControlExtEvent; // 0x318
    std::unique_ptr<audio::AudioEvent> tractionControlIntEvent; // 0x320
    std::unique_ptr<audio::AudioEvent> transmissionEvent;       // 0x328
    std::unique_ptr<audio::AudioEvent> limiterEvent;            // 0x330
    std::unique_ptr<audio::AudioEvent> turboEvent;              // 0x338
    std::vector<audio::AudioEvent> wheelEvents;                 // 0x340
    std::vector<audio::AudioEvent> skidExtEvents;               // 0x358
    std::vector<audio::AudioEvent> skidIntEvents;               // 0x370
    std::array<SurfaceList, 4> surfaceEvents;                   // 0x388
    EnginePosition enginePosition = UNSPECIFIED;                // 0x428
    float maxTurboBoost = 0.0f;                                 // 0x42c
    SkidParams skidParams;                                      // 0x430
    bool backfireTriggerReady = false;                          // 0x444
    int lastGear = 0;                                           // 0x448
    SmoothValue gas{0.9f, 0.0f};                                // 0x44c
    SmoothValue bodyworkVolume{0.9f, 0.0f};                     // 0x454
    SmoothValue skidVolumes[4];                                 // 0x45c
    SmoothValue skidPitches[4];                                 // 0x47c
    float tractionControlDecay = 0.0f;                          // 0x49c
    float limiterDecay = 10.0f;                                 // 0x4a0
    float turboBovDecay = 10.0f;                                // 0x4a4
    // listenerPriority / listenerDistance (0x4a8 / 0x4ac): 0 from the ctor,
    // written each frame by Sim::update (0x14019f5ea / 0x14019f604;
    // Sim::updateCarAudioListeners).
    int listenerPriority = 0;
    float listenerDistance = 0.0f;
    bool usingCache = false;                                    // 0x4b0

    CarAudioHost host; // ours: what the original reaches through car->sim

private:
    audio::AudioEngine* engine_ = nullptr; // game->audioEngine
    bool focused() const;
    // computeTransforms (0x140065f20).
    void computeTransforms(core::mat44f& m1, core::mat44f& m2, core::mat44f& m3, core::mat44f& m4) const;
    void setEventVolumes();  // 0x140067330
    void startStopEvents();  // 0x1400678c0
    void updateWheels(const core::vec3f& vel);                                     // 0x140068730
    void updateSkids(const core::vec3f& vel, const core::vec3f& listener, float dt); // 0x140067f30
    void updateSurfaces(float dt, const core::vec3f& vel);                         // 0x140068450
    void playSurface(int i, const ks::wstring& path, const core::vec3f& vel);      // 0x140066700
};

} // namespace oac::app
