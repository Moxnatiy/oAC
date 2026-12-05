#include "car_audio_fmod.h"

#include "core/crt.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace oac::app {

using audio::AudioEvent;
using audio::EventReverbResponse;

namespace {

// _fdtest(&x) < 1: x is finite (MSVCR120's classification: ≤ 0 for zero and
// finite, 1 for infinity, 2 for NaN).
bool finite(float x) { return std::isfinite(x); }

// The volume rule shared by setEventVolumes and updateSkids:
// 1.0f − listenerDistance · 0.0133333337f (0x3c5a740e).
float distanceFactor(float listenerDistance) { return 1.0f - listenerDistance * 0.0133333337f; }

// startStopEvents' lambda (a584cdb7): a stopped event when the car node is
// not active or the condition fails; else a paused one resumed, a stopped
// one started.
void play(AudioEvent* e, bool connected, bool on) {
    if (!e) return;
    if (!connected || !on) {
        e->stop();
    } else if (e->isPaused()) {
        e->resume(true);
    } else if (!e->isPlaying()) {
        e->start();
    }
}

// A matrix with world's rows 1-3 and row 4 replaced.
core::mat44f withRow4(const core::mat44f& w, float x, float y, float z) {
    core::mat44f m = w;
    m.M41 = x;
    m.M42 = y;
    m.M43 = z;
    return m;
}

} // namespace

MixVolumes::MixVolumes(const ks::INIReader* ini) {
    // MixVolumes::MixVolumes (0x140064a40): the defaults, then, when
    // Documents' cfg/audio.ini is ready, [LEVELS]. WIND, TYRES, SURFACES,
    // DIRT_BOTTOM, OPPONENTS: v > 1.0f → 1, else v < 0 → 0, else v (a NaN
    // compares false on `v <= 1` → 1). ENGINE: v > 1 → 1, else 0 ≤ v → v,
    // else 0. TRANSMISSION only when the key exists: v > 1 → 1, v < −1.0f
    // (0xbf800000) → −1. Then transmission −1 → engineVolume, else
    // transmission · 3.0f (0x1414196f8) — inside the ready branch: without
    // the file transmissionVolume stays −1.
    if (!ini) return;
    const auto unit = [](float v) { return !(v <= 1.0f) ? 1.0f : (v < 0.0f ? 0.0f : v); };
    windVolume = unit(ini->getFloat(u"LEVELS", u"WIND"));
    tyresVolume = unit(ini->getFloat(u"LEVELS", u"TYRES"));
    surfacesVolume = unit(ini->getFloat(u"LEVELS", u"SURFACES"));
    dirtVolume = unit(ini->getFloat(u"LEVELS", u"DIRT_BOTTOM"));
    opponentsVolume = unit(ini->getFloat(u"LEVELS", u"OPPONENTS"));
    const float e = ini->getFloat(u"LEVELS", u"ENGINE");
    engineVolume = !(e <= 1.0f) ? 1.0f : (0.0f <= e ? e : 0.0f);
    if (ini->hasKey(u"LEVELS", u"TRANSMISSION")) {
        const float t = ini->getFloat(u"LEVELS", u"TRANSMISSION");
        transmissionVolume = !(t <= 1.0f) ? 1.0f : (t < -1.0f ? -1.0f : t);
    }
    transmissionVolume = transmissionVolume == -1.0f ? engineVolume : transmissionVolume * 3.0f;
}

SkidParams::SkidParams(const ks::INIReader* ini) {
    // SkidParams::SkidParams (0x140065110): the defaults (0x3f000000,
    // 0x3f400000, 0x3f4ccccd, 0x40200000, 0x426fffff); when audio.ini is
    // ready and has [SKIDS], entryPoint = (ENTRY_POINT · 0.5f (0x1414196ec))
    // · 0.00999999978f (0x1404ae7d8), left to right (MULSS twice).
    if (ini && ini->hasSection(u"SKIDS")) entryPoint = (ini->getFloat(u"SKIDS", u"ENTRY_POINT") * 0.5f) * 0.00999999978f;
}

void SmoothValue::update(float target, float dt) {
    // SmoothValue::update (0x140067eb0): only a finite target (_fdtest < 1);
    // alpha ≠ 0 (UCOMISS: a NaN alpha counts as 0) and not alpha · dt ≥ 1 →
    // ((target − value) · alpha) · dt + value; else target.
    if (!finite(target)) return;
    const bool zero = alpha == 0.0f || std::isnan(alpha);
    if (!zero && !(alpha * dt >= 1.0f)) {
        value = ((target - value) * alpha) * dt + value;
    } else {
        value = target;
    }
}

bool drivableShouldUseInternalSounds(const CameraDrivableManager& m) {
    // CameraDrivableManager::shouldUseInternalSounds (0x1400c69b0).
    switch (m.currentMode) {
    case DrivableCamera::Chase:
    case DrivableCamera::Chase2: return false;
    case DrivableCamera::Bonnet: return !m.def.bonnetExternalSound;
    case DrivableCamera::Bumper: return !m.def.bumperExternalSound;
    case DrivableCamera::Dash: return true;
    }
    return false;
}

CarAudioFMOD::CarAudioFMOD(CarAvatar* car_, ksgame::Game* game, audio::AudioEngine* engine, const ks::wstring& u,
                           const ks::INIReader* audioIni, CarAudioHost host_)
    // The ctor (0x140062830): GameObject "CARAUDIO" on the car's game; the
    // members in their order: dirt (Off), the bank, the mix volumes, then
    // engine_ext (On), engine_int, gear_ext (On), gear_int, bodywork, wind.
    : GameObject(u"CARAUDIO", game), car(car_), dirtEvent(engine, u"event:/common/dirt", EventReverbResponse::Off),
      bank(engine, u"content/cars/" + u + u"/sfx/" + u + u".bank"), mixVolumes(audioIni),
      engineExtEvent(engine, u"event:/cars/" + u + u"/engine_ext", EventReverbResponse::On),
      engineIntEvent(engine, u"event:/cars/" + u + u"/engine_int", EventReverbResponse::Off),
      gearExtEvent(engine, u"event:/cars/" + u + u"/gear_ext", EventReverbResponse::On),
      gearIntEvent(engine, u"event:/cars/" + u + u"/gear_int", EventReverbResponse::Off),
      bodyworkEvent(engine, u"event:/cars/" + u + u"/bodywork", EventReverbResponse::Off),
      windEvent(engine, u"event:/cars/" + u + u"/wind", EventReverbResponse::Off), skidParams(audioIni),
      host(std::move(host_)), engine_(engine) {
    // The collisions: for "car", "track", "object", .../hit and .../scrape
    // each made only when the bank has it.
    const char16_t* types[3] = {u"car", u"track", u"object"};
    for (int i = 0; i < 3; ++i) {
        const ks::wstring hit = ks::wstring(u"event:/collisions/") + types[i] + u"/hit";
        if (engine->hasEvent(hit)) hitEvents[i] = std::make_unique<AudioEvent>(engine, hit);
        const ks::wstring scrape = ks::wstring(u"event:/collisions/") + types[i] + u"/scrape";
        if (engine->hasEvent(scrape)) scrapeEvents[i] = std::make_unique<AudioEvent>(engine, scrape);
        scrapeDecays[i] = 0.0f;
    }
    // The optional events, each only when hasEvent; the backfire and the
    // traction control pairs only when both exist (ext with reverb On).
    const auto opt = [&](const ks::wstring& path, EventReverbResponse r = EventReverbResponse::Off) {
        return engine->hasEvent(path) ? std::make_unique<AudioEvent>(engine, path, r) : nullptr;
    };
    const ks::wstring cars = u"event:/cars/" + u;
    hornEvent = opt(cars + u"/horn");
    downShiftEvent = opt(u"event:/common/ds_protection");
    gearGrindEvent = opt(cars + u"/gear_grind");
    if (engine->hasEvent(cars + u"/backfire_ext") && engine->hasEvent(cars + u"/backfire_int")) {
        backfireExtEvent = std::make_unique<AudioEvent>(engine, cars + u"/backfire_ext", EventReverbResponse::On);
        backfireIntEvent = std::make_unique<AudioEvent>(engine, cars + u"/backfire_int");
    }
    if (engine->hasEvent(cars + u"/tractioncontrol_ext") && engine->hasEvent(cars + u"/tractioncontrol_int")) {
        tractionControlExtEvent = std::make_unique<AudioEvent>(engine, cars + u"/tractioncontrol_ext", EventReverbResponse::On);
        tractionControlIntEvent = std::make_unique<AudioEvent>(engine, cars + u"/tractioncontrol_int");
    }
    transmissionEvent = opt(cars + u"/transmission");
    limiterEvent = opt(cars + u"/limiter");
    // The turbo: maxTurboBoost = the sum of engine.ini's [TURBO_i]
    // MAX_BOOST, i = 0, 1, … while the section exists (CarAvatar::openINI;
    // `maxTurboBoost = v + maxTurboBoost`); with any section and the event,
    // turboEvent (Off).
    maxTurboBoost = 0.0f;
    bool anyTurbo = false;
    if (host.openCarIni) {
        if (const auto ini = host.openCarIni("engine.ini")) {
            for (int i = 0;; ++i) {
                const ks::wstring s = u"TURBO_" + ks::string2wstring(std::to_string(i));
                if (!ini->hasSection(s)) break;
                anyTurbo = true;
                maxTurboBoost = ini->getFloat(s, u"MAX_BOOST") + maxTurboBoost;
            }
        }
    }
    if (anyTurbo && engine->hasEvent(cars + u"/turbo")) turboEvent = std::make_unique<AudioEvent>(engine, cars + u"/turbo");
    // The wheels: reserve(4), four .../wheel (Off).
    wheelEvents.reserve(4);
    for (int i = 0; i < 4; ++i) wheelEvents.emplace_back(engine, cars + u"/wheel");
    // The skids: reserve(4) each, four .../skid_ext (On), four
    // .../skid_int (Off), each at base volume 0. (The reserves matter:
    // AudioEvent's move ctor resets reverbResponse to Off.)
    skidExtEvents.reserve(4);
    skidIntEvents.reserve(4);
    for (int i = 0; i < 4; ++i) {
        skidExtEvents.emplace_back(engine, cars + u"/skid_ext", EventReverbResponse::On);
        skidExtEvents.back().setBaseVolume(0.0f);
    }
    for (int i = 0; i < 4; ++i) {
        skidIntEvents.emplace_back(engine, cars + u"/skid_int");
        skidIntEvents.back().setBaseVolume(0.0f);
    }
    // (The handler on evOnGearChanged: the caller's, onGearChangedEvent.)
    // sounds.ini (openINI): ready and [ENGINE] → POSITION lowered
    // (std::transform with the CRT's case function), "front" → FRONT,
    // "rear" → REAR.
    if (host.openCarIni) {
        if (const auto ini = host.openCarIni("sounds.ini"); ini && ini->hasSection(u"ENGINE")) {
            ks::wstring p = ini->getString(u"ENGINE", u"POSITION");
            for (auto& c : p)
                if (c >= u'A' && c <= u'Z') c = static_cast<char16_t>(c - u'A' + u'a');
            if (p == u"front") {
                enginePosition = FRONT;
            } else if (p == u"rear") {
                enginePosition = REAR;
            }
        }
    }
    // gas.alpha = isOpponentCar ? 10.0f (0x41200000) : 0; bodyworkVolume's
    // alpha 3.2f.
    gas.alpha = isOpponentCar() ? 10.0f : 0.0f;
    bodyworkVolume.alpha = 3.20000005f;
    // (evOnDownshiftProtection's and evOnBackfireTriggered's handlers:
    // onDownshiftProtection, onBackfireTriggered — their triggers are not
    // ported.)
    for (int i = 0; i < 4; ++i) {
        skidVolumes[i].alpha = skidParams.smoothAlhpa;
        skidPitches[i].alpha = skidParams.smoothAlhpa;
    }
    limiterDecay = 0.0f;
    engine->updateProperties();
}

CarAudioFMOD::~CarAudioFMOD() {
    // ~CarAudioFMOD (0x1400653e0): every surface event back to the cache,
    // then the members in reverse order.
    for (auto& s : surfaceEvents)
        if (s.event && engine_) engine_->releaseCachedEvent(s.event);
}

bool CarAudioFMOD::focused() const { return host.focusedCarIndex && car->guid == host.focusedCarIndex(); }

bool CarAudioFMOD::isExternalCamera() const {
    // isExternalCamera (0x1400663d0): a camera manager in eFree or eTrack.
    return host.cameraMode && (*host.cameraMode == CameraMode::Free || *host.cameraMode == CameraMode::Track);
}

bool CarAudioFMOD::isOpponentCar() const { return car->guid != 0; } // 0x140066460

bool CarAudioFMOD::shouldUseInternalSounds() const {
    // shouldUseInternalSounds (0x140067810): the focused car with a camera
    // manager; eCockpit → true; eOnBoardFree → false; eDrivable → the
    // drivable manager's; eCar → !cameras[currentCameraIndex].externalSound;
    // else false.
    if (!focused() || !host.cameraMode) return false;
    switch (*host.cameraMode) {
    case CameraMode::Cockpit: return true;
    case CameraMode::OnBoardFree: return false;
    case CameraMode::Drivable:
        return host.drivable && host.drivable->has_value() && drivableShouldUseInternalSounds(**host.drivable);
    case CameraMode::Car:
        if (host.cameraCar && host.carCameras && host.cameraCar->currentCameraIndex < host.carCameras->size())
            return !(*host.carCameras)[host.cameraCar->currentCameraIndex].externalSound;
        return false;
    default: return false;
    }
}

void CarAudioFMOD::onGearChangedEvent(const OnValueChanged& v) {
    // The ctor's lambda d03eec0d (0x140065910): (int)current ≠ 1 (neutral) →
    // onGearChanged(current ≤ (float)lastGear ? DownShift : UpShift); then
    // lastGear = (int)current.
    const int cur = static_cast<int>(v.currentValue);
    if (cur != 1)
        onGearChanged(v.currentValue <= static_cast<float>(lastGear) ? GearChangeRequestDirection::DownShift
                                                                    : GearChangeRequestDirection::UpShift);
    lastGear = cur;
}

bool CarAudioFMOD::onGearChanged(GearChangeRequestDirection dir) {
    // onGearChanged (0x140066670): the internal or external gear event; not
    // playing and priority < 7 → stop, "state" = (dir ≠ DownShift), start.
    AudioEvent& e = shouldUseInternalSounds() ? gearIntEvent : gearExtEvent;
    const int priority = listenerPriority;
    if (!e.isPlaying() && priority < 7) {
        e.stop();
        e.setParameter("state", static_cast<float>(dir != GearChangeRequestDirection::DownShift));
        e.start();
    }
    return true;
}

void CarAudioFMOD::onDownshiftProtection(int guid) {
    // Lambda 6ab0168b (0x1400658a0): the downshift event not playing and the
    // event's car the focused one → start.
    if (downShiftEvent && !downShiftEvent->isPlaying() && host.focusedCarIndex && guid == host.focusedCarIndex())
        downShiftEvent->start();
}

void CarAudioFMOD::onBackfireTriggered() {
    // Lambda 4e787c02 (0x140065750): both backfires, neither playing,
    // priority < 7 → the internal one when shouldUseInternalSounds, else the
    // external one.
    if (!backfireExtEvent || !backfireIntEvent) return;
    if (backfireExtEvent->isPlaying() || backfireIntEvent->isPlaying() || listenerPriority >= 7) return;
    (shouldUseInternalSounds() ? backfireIntEvent : backfireExtEvent)->start();
}

void CarAudioFMOD::onCarHit(float, const core::vec3f& pos, const core::vec3f&, float, float speed, unsigned category) {
    // onCarHit (0x140066480): km/h = Speed(speed) · 3.5999999f (0x40666666);
    // below 2.0f nothing. The matrix: identity with row 4 = pos. The index:
    // category 4 or 8 → CAR, 0x10 → OBJECT, else TRACK.
    const float kmh = speed * 3.5999999f;
    if (kmh < 2.0f) return;
    core::mat44f m;
    m.M41 = pos.x;
    m.M42 = pos.y;
    m.M43 = pos.z;
    int i = TRACK;
    if (category != 1) {
        if (category == 4 || category == 8) i = CAR;
        if (category == 0x10) i = OBJECT;
    }
    const bool pri = listenerPriority < 7;
    const core::vec3f zero{0.0f, 0.0f, 0.0f};
    if (hitEvents[i] && !hitEvents[i]->isPlaying()) {
        hitEvents[i]->set3DAttributes(m, zero);
        hitEvents[i]->setParameter("impact_speed", kmh);
        if (!hitEvents[i]->isPlaying() && pri) hitEvents[i]->start();
    }
    if (scrapeEvents[i]) {
        if (!scrapeEvents[i]->isPlaying() && pri) scrapeEvents[i]->start();
        if (scrapeEvents[i]->isPaused() && pri) scrapeEvents[i]->resume(true);
        scrapeEvents[i]->set3DAttributes(m, zero);
        scrapeDecays[i] = 0.0f;
    }
}

void CarAudioFMOD::computeTransforms(core::mat44f& m1, core::mat44f& m2, core::mat44f& m3, core::mat44f& m4) const {
    // computeTransforms (0x140065f20). m1 = the world matrix. Each of m2
    // (engine), m3 (exhaust), m4 (wind) is the world matrix with row 4
    // moved; `M3k · c + v` per component (MULSS then ADDSS).
    const auto& ps = car->physicsState;
    const core::mat44f& w = ps.worldMatrix;
    m1 = w;
    const bool cockpit = focused() && host.cameraMode && *host.cameraMode == CameraMode::Cockpit;
    if (!cockpit) {
        // The axles' centres: (t0.M4k + t1.M4k) · 0.5f (0x1414196ec).
        const float fx = (ps.tyreMatrix[0].M41 + ps.tyreMatrix[1].M41) * 0.5f;
        const float fy = (ps.tyreMatrix[0].M42 + ps.tyreMatrix[1].M42) * 0.5f;
        const float fz = (ps.tyreMatrix[0].M43 + ps.tyreMatrix[1].M43) * 0.5f;
        const float rx = (ps.tyreMatrix[2].M41 + ps.tyreMatrix[3].M41) * 0.5f;
        const float ry = (ps.tyreMatrix[2].M42 + ps.tyreMatrix[3].M42) * 0.5f;
        const float rz = (ps.tyreMatrix[2].M43 + ps.tyreMatrix[3].M43) * 0.5f;
        m2 = w;
        if (enginePosition == FRONT) {
            m2 = withRow4(w, fx, fy, fz);
        } else if (enginePosition == REAR) {
            m2 = withRow4(w, rx, ry, rz);
            m2.M41 = m2.M31 * 0.5f + m2.M41;
            m2.M42 = m2.M32 * 0.5f + m2.M42;
            m2.M43 = m2.M33 * 0.5f + m2.M43;
        }
        // m3: the rear axle + row 3 · −0.5f (0x1404ae808); m4: + row 3 · 0.5f.
        m3 = withRow4(w, rx, ry, rz);
        m3.M41 = m3.M31 * -0.5f + m3.M41;
        m3.M42 = m3.M32 * -0.5f + m3.M42;
        m3.M43 = m3.M33 * -0.5f + m3.M43;
        m4 = withRow4(w, rx, ry, rz);
        m4.M41 = m4.M31 * 0.5f + m4.M41;
        m4.M42 = m4.M32 * 0.5f + m4.M42;
        m4.M43 = m4.M33 * 0.5f + m4.M43;
        return;
    }
    // In the cockpit everything sits at the listener L: m2 = row 3 · 0.5f +
    // L (FRONT), row 3 · −0.5f + L (REAR), L otherwise; m3 = row 3 · −0.5f
    // + L; m4 = row 3 · 0.5f + L.
    const core::vec3f l = engine_->getListenerPosition();
    if (enginePosition == FRONT) {
        m2 = withRow4(w, w.M31 * 0.5f + l.x, w.M32 * 0.5f + l.y, w.M33 * 0.5f + l.z);
    } else if (enginePosition == REAR) {
        m2 = withRow4(w, w.M31 * -0.5f + l.x, w.M32 * -0.5f + l.y, w.M33 * -0.5f + l.z);
    } else {
        m2 = withRow4(w, l.x, l.y, l.z);
    }
    m3 = withRow4(w, w.M31 * -0.5f + l.x, w.M32 * -0.5f + l.y, w.M33 * -0.5f + l.z);
    m4 = withRow4(w, w.M31 * 0.5f + l.x, w.M32 * 0.5f + l.y, w.M33 * 0.5f + l.z);
}

void CarAudioFMOD::setEventVolumes() {
    // setEventVolumes (0x140067330).
    const bool isFocused = focused();
    const bool ext = isExternalCamera();
    const MixVolumes& mv = mixVolumes;
    const float em = ext ? 2.5f : mv.engineMult; // 0x40200000
    const float base = (isFocused || ext ? mv.engineVolume : mv.opponentsVolume) * em;
    const int p = listenerPriority;
    const bool near56 = static_cast<unsigned>(p - 5) < 2u, near34 = static_cast<unsigned>(p - 3) < 2u,
               near45 = static_cast<unsigned>(p - 4) < 2u;
    float horn = isFocused ? base : base * mv.opponentsVolume;
    if (near56) horn = horn * distanceFactor(listenerDistance);
    const float bf = near56 ? distanceFactor(listenerDistance) * base : base;
    // The surfaces: focused → surfacesVolume, else opponents · 0.300000012f
    // (0x3e99999a); an external camera → surfacesVolume, · the distance
    // factor at priority 3 or 4.
    float surf = isFocused ? mv.surfacesVolume : mv.opponentsVolume * 0.300000012f;
    if (ext) {
        surf = mv.surfacesVolume;
        if (near34) surf = surf * distanceFactor(listenerDistance);
    }
    const float scr = near56 ? mv.surfacesVolume * distanceFactor(listenerDistance) : mv.surfacesVolume;
    const float lim = near56 ? distanceFactor(listenerDistance) * base : base;
    const float turb = near45 ? distanceFactor(listenerDistance) * base : base;
    dirtEvent.setBaseVolume(mv.dirtVolume);
    if (downShiftEvent) downShiftEvent->setBaseVolume(base);
    // The track's reverb value (AudioEngine +0x70): (double)rv <
    // 0.05000000000000000277 (0x3fa999999999999a) → 0; the focused car with
    // internal sounds and rv ≥ 0 → engine_ext at lim · rv.
    float rv = engine_->reverbValue;
    if (static_cast<double>(rv) < 0.050000000000000003) rv = 0.0f;
    float engineExt = lim;
    if (isFocused && shouldUseInternalSounds() && 0.0f <= rv) engineExt = lim * rv;
    engineExtEvent.setBaseVolume(engineExt);
    engineIntEvent.setBaseVolume(base);
    gearExtEvent.setBaseVolume(base);
    gearIntEvent.setBaseVolume(base);
    bodyworkEvent.setBaseVolume(base);
    if (tractionControlExtEvent && tractionControlIntEvent) {
        tractionControlExtEvent->setBaseVolume(base);
        tractionControlIntEvent->setBaseVolume(base);
    }
    windEvent.setBaseVolume(mv.windVolume);
    if (hornEvent) hornEvent->setBaseVolume(horn);
    if (backfireExtEvent && backfireIntEvent) {
        backfireExtEvent->setBaseVolume(bf);
        backfireIntEvent->setBaseVolume(bf);
    }
    if (transmissionEvent) transmissionEvent->setBaseVolume(em * mv.transmissionVolume);
    if (limiterEvent) limiterEvent->setBaseVolume(lim);
    if (turboEvent) turboEvent->setBaseVolume(turb);
    for (auto& e : wheelEvents) e.setBaseVolume(mv.tyresVolume);
    for (auto& s : surfaceEvents)
        if (s.event) s.event->setBaseVolume(surf);
    for (int i = 0; i < 3; ++i) {
        if (hitEvents[i]) hitEvents[i]->setBaseVolume((isFocused ? 1.0f : mv.opponentsVolume) * scr);
        if (scrapeEvents[i]) scrapeEvents[i]->setBaseVolume((isFocused ? 1.0f : mv.opponentsVolume) * scr);
    }
}

void CarAudioFMOD::startStopEvents() {
    // startStopEvents (0x1400678c0), each event through `play`.
    const auto& ps = car->physicsState;
    const bool connected = host.isConnected ? host.isConnected() : true;
    const bool notFocused = !focused();
    const bool in = shouldUseInternalSounds();
    const bool engineOn = !(ps.fuel <= 0.0f) && !(ps.engineLifeLeft <= 0.0f);
    const bool inPit = host.isInPit && host.isInPit();
    const bool rvNonZero = !notFocused && in && engine_->reverbValue != 0.0f;
    const bool hp = listenerPriority > 6;
    const bool dirty = !notFocused && in &&
                       ((ps.tyreDirtyLevel[1] + ps.tyreDirtyLevel[0]) + ps.tyreDirtyLevel[2]) + ps.tyreDirtyLevel[3] > 0.0f;
    play(&dirtEvent, connected, dirty);
    play(&bodyworkEvent, connected, !notFocused && in && !inPit);
    play(&windEvent, connected, !notFocused);
    play(hornEvent.get(), connected, ((ps.actionsState >> 6) & 1) && hornEvent && hornEvent->isWithinRange() && !hp);
    play(gearGrindEvent.get(), connected, !notFocused && ps.isGearGrinding);
    // 10.0f (0x41200000): the traction control's and the limiter's decay
    // limit.
    play(tractionControlExtEvent.get(), connected, !in && !(tractionControlDecay > 10.0f) && !hp);
    play(tractionControlIntEvent.get(), connected, !notFocused && in && !(tractionControlDecay > 10.0f));
    play(transmissionEvent.get(), connected, !notFocused && in);
    play(&engineExtEvent, connected, engineOn && !(in && !rvNonZero) && engineExtEvent.isWithinRange() && !hp);
    play(&engineIntEvent, connected, !notFocused && engineOn && in);
    play(turboEvent.get(), connected, !(listenerPriority > 5));
    for (auto& e : wheelEvents) play(&e, connected, !notFocused);
    play(limiterEvent.get(), connected, !(limiterDecay > 10.0f) && !hp);
}

void CarAudioFMOD::renderAudio(float dt) {
    // renderAudio (0x1400669b0). (The camera manager's lookup is ours:
    // host.cameraMode, set by the caller.)
    startStopEvents();
    setEventVolumes();
    const auto& ps = car->physicsState;
    if (host.isConnected && !host.isConnected()) {
        // The car node inactive: the surfaces' cached events released (the
        // pointers kept), usingCache false; nothing else this frame.
        if (usingCache) {
            for (auto& s : surfaceEvents)
                if (s.event && engine_) engine_->releaseCachedEvent(s.event);
            usingCache = false;
        }
        return;
    }
    const core::vec3f listener = engine_->getListenerPosition();
    core::vec3f vel = ps.velocity;
    if (!finite(vel.x) || !finite(vel.y) || !finite(vel.z)) vel = {0.0f, 0.0f, 0.0f};
    float kmh = ps.speed * 3.5999999f; // 0x40666666
    if (!finite(kmh)) kmh = 0.0f;
    // The four matrices zeroed first; computeTransforms writes every element.
    core::mat44f m1, m2, m3, m4;
    computeTransforms(m1, m2, m3, m4);
    gas.update(ps.gas, dt);
    tractionControlDecay += dt;
    if (car->isTcInAction()) tractionControlDecay = 0.0f;
    for (int i = 0; i < 3; ++i) {
        if (!scrapeEvents[i]) continue;
        scrapeDecays[i] += dt;
        if (scrapeDecays[i] <= 1.0f) {
            scrapeEvents[i]->setParameter("decay", scrapeDecays[i]);
            scrapeEvents[i]->setParameter("speed", kmh);
            if (!scrapeEvents[i]->isPlaying()) scrapeEvents[i]->start();
        } else {
            scrapeEvents[i]->stop();
        }
    }
    // Dirt: (((d0 + d1) + d2) + d3) · 0.100000001f (0x3dcccccd), clamped to
    // [0, 1].
    float dirt = (((ps.tyreDirtyLevel[0] + ps.tyreDirtyLevel[1]) + ps.tyreDirtyLevel[2]) + ps.tyreDirtyLevel[3]) *
                 0.100000001f;
    dirt = dirt > 1.0f ? 1.0f : (dirt >= 0.0f ? dirt : 0.0f);
    dirtEvent.set3DAttributes(m1, vel);
    dirtEvent.setParameter("dirtiness", dirt);
    dirtEvent.setParameter("speed", kmh);
    const float rpm = std::max(ps.engineRPM, 1.0f);
    engineExtEvent.set3DAttributes(m2, vel);
    engineExtEvent.setParameter("rpms", rpm);
    engineExtEvent.setParameter("throttle", gas.value);
    engineIntEvent.set3DAttributes(m2, vel);
    engineIntEvent.setParameter("rpms", rpm);
    engineIntEvent.setParameter("throttle", gas.value);
    gearIntEvent.set3DAttributes(m1, vel);
    gearExtEvent.set3DAttributes(m1, vel);
    bodyworkVolume.update(ps.bodyWorkVolume, dt);
    const float bw = bodyworkVolume.value > 1.0f ? 1.0f : (bodyworkVolume.value >= 0.0f ? bodyworkVolume.value : 0.0f);
    bodyworkEvent.set3DAttributes(m1, vel);
    bodyworkEvent.setParameter("susp_travel_speed", bw);
    windEvent.set3DAttributes(m4, vel);
    windEvent.setParameter("speed", kmh);
    // air_pressure: physicsState.airDensity, 1.21019995f (0x3f9ae7d5) when 0.
    windEvent.setParameter("air_pressure", ps.airDensity == 0.0f ? 1.21019995f : ps.airDensity);
    if (hornEvent) hornEvent->set3DAttributes(m1, vel);
    if (gearGrindEvent) gearGrindEvent->set3DAttributes(m1, vel);
    if (downShiftEvent) downShiftEvent->set3DAttributes();
    if (backfireExtEvent && backfireIntEvent) {
        backfireExtEvent->set3DAttributes(m3, vel);
        backfireExtEvent->setParameter("throttle", gas.value);
        backfireIntEvent->set3DAttributes(m3, vel);
        backfireIntEvent->setParameter("throttle", gas.value);
    }
    if (tractionControlExtEvent && tractionControlIntEvent) {
        tractionControlExtEvent->set3DAttributes(m2, vel);
        tractionControlExtEvent->setParameter("decay", tractionControlDecay);
        tractionControlIntEvent->set3DAttributes(m2, vel);
        tractionControlIntEvent->setParameter("decay", tractionControlDecay);
    }
    if (transmissionEvent) {
        transmissionEvent->set3DAttributes(m2, vel);
        transmissionEvent->setParameter("drivetrain_speed", ps.drivetrainSpeed);
        transmissionEvent->setParameter("throttle", gas.value);
    }
    if (limiterEvent) {
        limiterDecay += dt;
        if (ps.isEngineLimiterOn) limiterDecay = 0.0f;
        limiterEvent->set3DAttributes(m2, vel);
        limiterEvent->setParameter("decay", limiterDecay);
    }
    if (turboEvent) {
        turboBovDecay += dt;
        if (ps.turboBov > 0.0f) turboBovDecay = 0.0f;
        turboEvent->set3DAttributes(m2, vel);
        turboEvent->setParameter("boost", ps.turboBoost / maxTurboBoost);
        turboEvent->setParameter("bov", ps.turboBov);
        turboEvent->setParameter("bov_decay", turboBovDecay);
    }
    updateWheels(vel);
    updateSkids(vel, listener, dt);
    updateSurfaces(dt, vel);
}

void CarAudioFMOD::updateWheels(const core::vec3f& vel) {
    // updateWheels (0x140068730): per wheel its tyre matrix, "brake",
    // "speed" (km/h, 0 when not finite), "inflation", "suspension_damage".
    const auto& ps = car->physicsState;
    for (std::size_t i = 0; i < wheelEvents.size() && i < 4; ++i) {
        AudioEvent& e = wheelEvents[i];
        e.set3DAttributes(ps.tyreMatrix[i], vel);
        e.setParameter("brake", ps.brake);
        float kmh = ps.speed * 3.5999999f;
        if (!finite(kmh)) kmh = 0.0f;
        e.setParameter("speed", kmh);
        e.setParameter("inflation", ps.tyreInflation[i]);
        e.setParameter("suspension_damage", ps.susDamage[i]);
    }
}

void CarAudioFMOD::updateSkids(const core::vec3f& vel, const core::vec3f&, float dt) {
    // updateSkids (0x140067f30).
    const auto& ps = car->physicsState;
    const bool in = shouldUseInternalSounds();
    const bool isFocused = focused();
    std::vector<AudioEvent>& set = in ? skidIntEvents : skidExtEvents;
    std::vector<AudioEvent>& other = in ? skidExtEvents : skidIntEvents;
    const bool pri = listenerPriority < 4;
    // The mean load: (((l1 + l0) + l2) + l3) · 0.125f (0x3e000000); 0 →
    // 0.00999999978f (0x3c23d70a).
    float avg = (((ps.load[1] + ps.load[0]) + ps.load[2]) + ps.load[3]) * 0.125f;
    if (avg == 0.0f) avg = 0.00999999978f;
    for (int i = 0; i < 4 && i < static_cast<int>(set.size()); ++i) {
        float vol = 0.0f, pitch = 0.0f;
        // A surface with gripMod ≥ 0.899999976f (0x3f666666).
        if (0.899999976f <= ps.tyreSurfaceDef[i].gripMod) {
            const float speed = ps.speed;
            const bool locked = !((speed <= 1.0f && std::fabs(ps.wheelAngularSpeed[i]) <= 8.0f) ||
                                  std::fabs(ps.slipRatio[i]) <= 0.800000012f);
            if (locked) {
                // A locked wheel: pitch 1.20000005f (0x3f99999a); volume
                // km/h · 0.0500000007f (0x3d4ccccd), clamped to [0, 1].
                float kmh = speed * 3.5999999f;
                if (!finite(kmh)) kmh = 0.0f;
                const float v = kmh * 0.0500000007f;
                vol = v > 1.0f ? 1.0f : (v >= 0.0f ? v : 0.0f);
                pitch = 1.20000005f;
            } else if (speed > 1.0f && ps.ndSlip[i] >= skidParams.entryPoint) {
                // t = (ndSlip − entry) · 0.166666672f (0x3e2aaaab) in
                // [0, 1]; r = load / mean, 0.200000003f (0x3e4ccccd) when
                // ≤ it; volume (t · volumeGain) · r in [0, 1]; pitch
                // t · pitchGain + pitchBase, at most 1.2, at least pitchBase.
                float t = (ps.ndSlip[i] - skidParams.entryPoint) * 0.166666672f;
                t = t > 1.0f ? 1.0f : (t >= 0.0f ? t : 0.0f);
                float r = ps.load[i] / avg;
                if (!(r > 0.200000003f)) r = 0.200000003f;
                const float v = (t * skidParams.volumeGain) * r;
                vol = v > 1.0f ? 1.0f : (v >= 0.0f ? v : 0.0f);
                const float p = t * skidParams.pitchGain + skidParams.pitchBase;
                pitch = p > 1.20000005f ? 1.20000005f : (p < skidParams.pitchBase ? skidParams.pitchBase : p);
            }
        }
        // Pitch ≤ 0.100000001f (0x1414196e0) → 0.1.
        if (!(pitch > 0.100000001f)) pitch = 0.100000001f;
        skidPitches[i].update(pitch, dt);
        skidVolumes[i].update(vol, dt);
        AudioEvent& e = set[i];
        if (pri) {
            if (!e.isPlaying()) e.start();
        } else {
            skidVolumes[i].value = 0.0f;
            e.stop();
        }
        // The volume: f = 1 (external camera) or 0.600000024f (0x3f19999a),
        // times opponentsVolume for another car (1 for the focused one);
        // (skid · tyresVolume) · f, · tyresMult without internal sounds,
        // (1 − d · 0.0133333337f) · v at priority 2 or 3.
        float f = isExternalCamera() ? 1.0f : 0.600000024f;
        f = isFocused ? 1.0f : f * mixVolumes.opponentsVolume;
        float v = (skidVolumes[i].value * mixVolumes.tyresVolume) * f;
        if (!in) v = v * mixVolumes.tyresMult;
        if (static_cast<unsigned>(listenerPriority - 2) < 2u) v = distanceFactor(listenerDistance) * v;
        e.setBaseVolume(v);
        e.setBasePitch(skidPitches[i].value);
        e.set3DAttributes(ps.tyreMatrix[i], vel);
    }
    for (auto& e : other) e.stop();
}

void CarAudioFMOD::updateSurfaces(float, const core::vec3f& vel) {
    // updateSurfaces (0x140068450): an external camera (eTrack, eFree) or
    // another car at priority > 2 → every surface event back to the cache
    // and nulled, nothing played; otherwise each wheel's surface sound.
    const bool external = host.cameraMode && (*host.cameraMode == CameraMode::Track || *host.cameraMode == CameraMode::Free);
    if ((external || !focused()) && !(listenerPriority < 3)) {
        for (auto& s : surfaceEvents)
            if (s.event) {
                engine_->releaseCachedEvent(s.event);
                s.event = nullptr;
            }
        return;
    }
    const auto& ps = car->physicsState;
    for (int i = 0; i < 4; ++i) {
        // The tyre's SurfaceDef wavString: empty → its event released and
        // nulled; else "event:/surfaces/" + the name without its last four
        // characters (".wav").
        const ks::wstring& wav = ps.tyreSurfaceDef[i].wavString;
        if (wav.empty()) {
            if (surfaceEvents[i].event) {
                engine_->releaseCachedEvent(surfaceEvents[i].event);
                surfaceEvents[i].event = nullptr;
            }
            continue;
        }
        const ks::wstring name = wav.size() > 4 ? wav.substr(0, wav.size() - 4) : ks::wstring();
        playSurface(i, u"event:/surfaces/" + name, vel);
    }
}

void CarAudioFMOD::playSurface(int i, const ks::wstring& path, const core::vec3f& vel) {
    // playSurface (0x140066700).
    SurfaceList& s = surfaceEvents[i];
    if (s.event && s.path != path) {
        engine_->releaseCachedEvent(s.event);
        s.event = nullptr;
    }
    if (!s.event) {
        s.event = engine_->getCachedEvent(path);
        s.path = path;
        usingCache = true;
    }
    if (!s.event) return;
    if (!s.event->isPlaying()) s.event->start();
    s.event->set3DAttributes(car->physicsState.tyreMatrix[i], vel);
    float kmh = car->physicsState.speed * 3.5999999f;
    if (!finite(kmh)) kmh = 0.0f;
    s.event->setParameter("speed", kmh);
}

} // namespace oac::app
