#pragma once

// IdealLine (acs.pdb 0xe8; docs/functions/acs.md, "IdealLine"): the driving
// assist's racing line — a Node "IDEAL_LINE" with one strip Mesh along the
// track's ideal_line.ai, coloured by its gas and brake, laid on the track
// by a ray. DrivingAssistManager shows it per assists.ini [ASSISTS]
// IDEAL_LINE.

#include "physics/ai_spline.h"
#include "physics/track_surfaces.h"
#include "render/scene.h"

#include <filesystem>
#include <memory>
#include <string>

namespace oac::render {
class GraphicsManager;
}

namespace oac::app {

// IdealLine::IdealLine (0x140109d10): the node with its mesh.
std::unique_ptr<render::Node> buildIdealLine(const physics::AISpline& spline, render::GraphicsManager& graphics,
                                             const physics::TrackSurfaces& track);

// TrackAvatar::TrackAvatar's part (0x1401c58de): `<data folder>/data/
// ideal_line.ai` loaded and the line built, compiled and added to
// `trackNode`; null (and nothing added) when the file is missing — the
// original then takes the AI recorder's best-lap spline (not ported).
// `dataFolder`: the track's (layout's) folder relative to the install.
render::Node* addIdealLine(const std::filesystem::path& root, const std::string& dataFolder, render::GraphicsManager& graphics,
                           const physics::TrackSurfaces& track, render::Node& trackNode);

} // namespace oac::app
