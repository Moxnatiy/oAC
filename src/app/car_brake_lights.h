#pragma once

// CarBrakeLights (acs.pdb 0xf0; docs/functions/acs.md, "CarBrakeLights"): the
// car's emissive lights from data/lights.ini — brake lights, head lights,
// flashing, pit-lane and KERS lights. Each named mesh gets its own copy of
// its material, whose ksEmissive is set every frame from car 0's
// physicsState.

#include "kscommon/ini_reader.h"
#include "core/math.h"
#include "core/random.h"
#include "render/scene.h"

#include <vector>

namespace oac::render {
class GraphicsManager;
}

namespace oac::app {

// CarLightsVars (acs.pdb 0x30).
struct CarLightsVars {
    render::Mesh* mesh = nullptr;            // 0x0
    render::MaterialVar* matvar = nullptr;   // 0x8
    core::vec3f colors{0, 0, 0};             // 0x10
    core::vec3f colorsOff{0, 0, 0};          // 0x1c
    bool brake = false;                      // 0x28
    bool normal = false;                     // 0x29
    bool pitline = false;                    // 0x2a
    bool kers = false;                       // 0x2b
    bool flash = false;                      // 0x2c
};

// What update reads of CarAvatar (its per-frame physicsState and
// isInPitlane).
struct CarLightsInput {
    float brake = 0.0f;          // physicsState.brake = Car::controls.brake
    bool lightsOn = false;       // physicsState.statusBytes & 1 = Car::lightsOn
    bool flashAction = false;    // physicsState.actionsState.state bit 10: the controls provider's action 10
    bool kersIsCharging = false; // physicsState.kersIsCharging (the ERS's isCharging)
    bool inPitlane = false;      // CarAvatar::isInPitlane (+0x129c)
};

class CarBrakeLights {
public:
    // The ctor (0x1400ddbb0): every field 0, then loadLights. `lightsIni`:
    // data/lights.ini through CarAvatar::openINI (data.acd first), null when
    // there is none; `bodyTransform`: the car's node the sections search.
    CarBrakeLights(const ks::INIReader* lightsIni, render::Node* bodyTransform, const render::GraphicsManager& graphics,
                   core::CrtRandom& rng);

    // update(dt) (0x1400e0450). Not in a replay (no timeMult); observeINI is
    // 0, so the reload-on-change branch never runs.
    void update(float dt, const CarLightsInput& in);

    // getVars(mesh) (0x1400de020): the entry for that mesh, −1 when none.
    int getVars(const render::Mesh* mesh) const;
    bool getFrontLightOn() const { return frontLightsOn; } // 0x1400de010

    std::vector<CarLightsVars> vars;  // 0x60
    bool frontLightsOn = false;       // 0x78
    bool frontFlashLightsOn = false;  // 0x79
    int lightTriggerCount = 0;        // 0x7c: not used by the functions read
    bool lockedLights = false;        // 0x8c ([HEADER] NO_LIGHT_SWITCH)
    float flashingTime = 0.0f;        // 0x90
    float flashingBlink = 0.0f;       // 0x94 ([HEADER] FLASHING_BLINK_TIME)
    float flashingCount = 0.0f;       // 0x98
    int flashingRepeat = 0;           // 0x9c ([HEADER] FLASHING_REPEAT)
    bool hasPitLights = false;        // 0xa0
    bool pitLightsOn = false;         // 0xa1
    float pitLightTime = 0.0f;        // 0xa4
    float pitLightBlink = 0.0f;       // 0xa8 ([HEADER] PITLINE_BLINK_TIME)
    bool hasKersLights = false;       // 0xac
    bool kersLightsOn = false;        // 0xad
    float kersLightTime = 0.0f;       // 0xb0
    float kersLightBlink = 0.0f;      // 0xb4 ([HEADER] KERS_BLINK_TIME)
    float observeINI = 0.0f;          // 0xb8: the ctor's 0 (no reload)

private:
    // loadLights (0x1400de0b0).
    void loadLights(const ks::INIReader* ini, render::Node* bodyTransform, const render::GraphicsManager& graphics,
                    core::CrtRandom& rng);
    // The entry for `mesh` (getVars, or a new zeroed one at the end).
    CarLightsVars& entryFor(render::Mesh* mesh);
};

} // namespace oac::app
