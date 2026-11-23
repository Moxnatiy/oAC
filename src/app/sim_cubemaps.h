#pragma once

// The scene camera's cube map (CameraForward's `cubeMapRenderer` and
// `cubeMap`) and the Sim's two functions that set it up (docs/functions/
// acs.md, "The cube map"): Sim::initCubemaps (from Sim::Sim) and
// Sim::initStaticCubemap (from Sim::onPostLoad).

#include "render/cube_map.h"
#include "render/cube_map_renderer.h"
#include "render/scene_kn5.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

namespace oac::app {

struct SceneCubeMap {
    // CameraForward::CameraForward (0x14021f230): CubeMapRenderer(graphics),
    // cubeMap null, then setCubemapSize(512) (0x200).
    explicit SceneCubeMap(render::GraphicsManager& graphics);

    // CameraForward::setCubemapSize(size) (0x1402201b0): the old cube
    // deleted; new CubeMap(size, 1, 7) — R16G16B16A16_FLOAT, 7 levels.
    void setCubemapSize(unsigned size);

    render::CubeMapRenderer renderer;   // CameraForward::cubeMapRenderer
    std::unique_ptr<render::CubeMap> cubeMap; // CameraForward::cubeMap
};

// Sim::initCubemaps (0x1401997a0): Documents' cfg/video.ini
// (INIReaderDocuments); when it is read: [CUBEMAP] SIZE (getInt), [CUBEMAP]
// FACES_PER_FRAME (getInt, clamped to 0..6) into facesPerFrame, [CUBEMAP]
// FARPLANE (getFloat; not 0 → setCameraNearFarPlanes(0.01 (0x3c23d70a),
// far)), and two handlers: evOnRenderBegin → TrackAvatar::
// setDynamicGrooveVisibility(false), evOnRenderEnd → (true) (the groove is
// not ported: the handlers are not added). setCubemapSize(SIZE) — 512 when
// the file is not read.
void initCubemaps(SceneCubeMap& cube, const std::filesystem::path& documentsVideoIni);

// Sim::initStaticCubemap's load (0x14019a2a0): `content/tracks/<track>/
// cubemap_model.kn5` when it exists (Path::fileExists), else
// `content/objects3D/cubemap_model.kn5`, through KN5IO::load (its log
// lines), then GraphicsManager::compile. `track`: the Track's name as the
// original keeps it (Track +0x0). Nullopt when the file cannot be read.
std::optional<render::Kn5Scene> loadStaticCubemapModel(const std::filesystem::path& root, const std::string& track,
                                                       render::GraphicsManager& graphics);

// Sim::initStaticCubemap's draw: facesPerFrame kept, set to 6;
// CubeMapRenderer::render(cubeMap, the model, the scene camera); kept value
// back. (Then the model is deleted — the caller drops it.)
void renderStaticCubemap(SceneCubeMap& cube, render::Node& model, const core::mat44f& sceneCameraMatrix,
                         const std::function<void(const render::RenderContext&)>& sceneSkyBox);

} // namespace oac::app
