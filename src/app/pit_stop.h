#pragma once

// PitStop (acs.pdb 0x240; docs/functions/acs.md, "PitStop"): the pit
// indicator's part — the model content/objects3D/pit_indicator.kn5 at car
// 0's PIT spawn position under the track node, and the update's state
// machine as far as it switches that model on and off. Not ported: the pit
// menu (strategies, the GUI's buttons, the quick menu, timers), the states
// WaitingForDriver → Choosing → Operating (isInPitPosition, the pit menu)
// — reached only in the pit lane.

#include "race_session.h"

#include "kscommon/ini_reader.h"
#include "core/math.h"
#include "render/scene.h"

#include <filesystem>
#include <memory>

namespace oac::render {
class GraphicsManager;
}

namespace oac::app {

// PitStopState (acs.pdb enum).
enum class PitStopState { Idle = 0, WaitingForDriver = 1, Choosing = 2, Operating = 3, Finished = 4, Undefined = 5 };

// What PitStop::update reads of the Sim each frame.
struct PitStopInput {
    bool carBlackFlagged = false;  // car 0's CarAvatar +0x1000: not ported (false)
    bool replay = false;           // ReplayManager::isInReplaymode
    SessionType sessionType = SessionType::Undefined; // RaceManager::getCurrentSessionType
    bool pauseMenuVisible = false; // sim->pauseMenu (+0x110) control's visible (+0x150)
    bool raceOver = false;         // RaceManager::isRaceOver(0)
    bool escMenuVisible = false;   // sim->escMenu (+0x118) visible (+0x150)
    bool carInPitlane = false;     // CarAvatar::isInPitlane (car 0)
    core::vec3f carPosition{0, 0, 0}; // car 0's bodyMatrix M41..M43
};

class PitStop {
public:
    // PitStop::PitStop (0x1400a55d0), its indicator part: the Model
    // "PIT_INDICATOR" loaded from content/objects3D/pit_indicator.kn5,
    // compiled, added to the track node (`trackNode`, vtable +8 addChild);
    // its matrix and pitPosition from TrackAvatar::getSpawnPosition("PIT",
    // car 0's getSpawnPositionIndex("PIT")) — `pitSpawn`; then gameplay.ini
    // [PIT_INDICATOR] ONLY_IN_PITLINE. `gameplayIni`: Documents' cfg/
    // gameplay.ini (INIReaderDocuments), null when there is none.
    PitStop(const std::filesystem::path& root, render::GraphicsManager& graphics, render::Node& trackNode,
            const core::mat44f& pitSpawn, const ks::INIReader* gameplayIni);

    // update(dt) (0x1400ab190), the indicator's part.
    void update(float dt, const PitStopInput& in);

    // isInsidePitArea (0x1400a9af0): car 0 within 3 m (0x40400000) of
    // pitPosition.
    bool isInsidePitArea(const core::vec3f& carPosition) const;
    // isCarOutOfPitArea (0x1400a9840): outside → the indicator active, true.
    bool isCarOutOfPitArea(const core::vec3f& carPosition);

    float pitTimer = 0.0f;                     // 0xa4
    bool indicatorOnlyInPitline = true;        // 0xc0: the ctor's true, then the ini; not read by update
    render::Model* pitIndicator = nullptr;     // 0xd8 (owned by the track node)
    core::vec3f pitPosition{0, 0, 0};          // 0xe0
    PitStopState state = PitStopState::Finished; // 0x120: the ctor's Finished
};

} // namespace oac::app
