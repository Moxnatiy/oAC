#include "pit_stop.h"

#include "core/file.h"
#include "model/kn5.h"
#include "render/graphics_manager.h"
#include "render/scene_kn5.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace oac::app {

PitStop::PitStop(const std::filesystem::path& root, render::GraphicsManager& graphics, render::Node& trackNode,
                 const core::mat44f& pitSpawn, const config::Ini* gameplayIni) {
    // new Model("PIT_INDICATOR"), Model::load with a fresh KN5IO,
    // GraphicsManager::compile, trackNode->addChild.
    auto model = std::make_unique<render::Model>("PIT_INDICATOR");
    const std::string file = "content/objects3D/pit_indicator.kn5";
    if (auto bytes = core::readFile(root / file)) {
        auto parsed = model::parseKn5(*bytes);
        if (parsed.file) {
            std::vector<std::string> importerFolders;
            render::loadModel(*model, *parsed.file, *bytes, graphics, file, importerFolders);
        } else {
            std::printf("ERROR: %s: %s\n", file.c_str(), parsed.error.c_str());
        }
    } else {
        std::printf("ERROR: cannot open %s\n", file.c_str());
    }
    // (GraphicsManager::compile: buildKn5Scene already compiled the tree.)
    // The whole spawn matrix (four rows copied, 0x1400a5a1c..) and its
    // translation as pitPosition.
    model->matrix = pitSpawn;
    pitPosition = {pitSpawn.M41, pitSpawn.M42, pitSpawn.M43};
    pitIndicator = model.get();
    trackNode.addChild(std::move(model));
    // gameplay.ini [PIT_INDICATOR] ONLY_IN_PITLINE: 0 < value, when the key
    // exists.
    if (gameplayIni && gameplayIni->hasKey("PIT_INDICATOR", "ONLY_IN_PITLINE"))
        indicatorOnlyInPitline = 0 < gameplayIni->getInt("PIT_INDICATOR", "ONLY_IN_PITLINE").value_or(0);
}

bool PitStop::isInsidePitArea(const core::vec3f& car) const {
    // pitPosition − bodyMatrix row 4 (CarAvatar +0x254..0x25c); (dy² + dx²)
    // + dz²; 0 → 0 (UCOMISS JZ: a NaN too), else SQRTSS; COMISS 3.0
    // (0x1414196f8), SETC: below 3 or unordered.
    const float dx = pitPosition.x - car.x;
    const float dy = pitPosition.y - car.y;
    const float dz = pitPosition.z - car.z;
    const float s = dy * dy + dx * dx + dz * dz;
    float d = 0.0f;
    if (!(s == 0.0f || std::isnan(s))) d = std::sqrt(s);
    return !(d >= 3.0f);
}

bool PitStop::isCarOutOfPitArea(const core::vec3f& car) {
    if (isInsidePitArea(car)) return false;
    pitIndicator->isActive = true;
    return true;
}

void PitStop::update(float /*dt*/, const PitStopInput& in) {
    if (in.carBlackFlagged) return;
    const bool sessionHasPits = in.sessionType == SessionType::Race || in.sessionType == SessionType::Qualify ||
                                in.sessionType == SessionType::Pratice;
    if (in.replay || !sessionHasPits || in.pauseMenuVisible) {
        pitIndicator->isActive = false;
        return;
    }
    if (in.raceOver || in.escMenuVisible) state = PitStopState::Undefined;
    switch (state) {
    case PitStopState::Idle:
        if (in.carInPitlane) {
            pitIndicator->isActive = true;
            state = PitStopState::WaitingForDriver;
        }
        break;
    case PitStopState::WaitingForDriver:
    case PitStopState::Choosing:
    case PitStopState::Operating:
        // isInPitPosition, the pit menu, isPitStopDone: not ported.
        break;
    case PitStopState::Finished:
        pitIndicator->isActive = false;
        if (isCarOutOfPitArea(in.carPosition)) state = PitStopState::Idle;
        break;
    case PitStopState::Undefined:
        pitIndicator->isActive = false;
        pitTimer = 0.0f;
        if (isCarOutOfPitArea(in.carPosition)) state = PitStopState::Idle;
        break;
    }
    if (!in.carInPitlane && state != PitStopState::Undefined) state = PitStopState::Idle;
}

} // namespace oac::app
