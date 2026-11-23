#include "sim_cubemaps.h"

#include "config/ini.h"
#include "core/file.h"
#include "model/kn5.h"
#include "render/graphics_manager.h"

#include <cstdio>
#include <system_error>

namespace oac::app {

SceneCubeMap::SceneCubeMap(render::GraphicsManager& graphics) : renderer(graphics) { setCubemapSize(0x200); }

void SceneCubeMap::setCubemapSize(unsigned size) {
    cubeMap.reset();
    cubeMap = std::make_unique<render::CubeMap>(size, 1, 7);
}

void initCubemaps(SceneCubeMap& cube, const std::filesystem::path& documentsVideoIni) {
    unsigned size = 0x200;
    if (const auto ini = config::Ini::load(documentsVideoIni.string())) {
        // getInt: a missing or empty value is 0 (ksCommon.md, "Getters").
        size = static_cast<unsigned>(ini->getInt("CUBEMAP", "SIZE").value_or(0));
        int faces = ini->getInt("CUBEMAP", "FACES_PER_FRAME").value_or(0);
        if (faces < 7) {
            if (faces < 0) faces = 0;
        } else {
            faces = 6;
        }
        cube.renderer.facesPerFrame = faces;
        const float farPlane = ini->getFloat("CUBEMAP", "FARPLANE").value_or(0.0f);
        if (farPlane != 0.0f) cube.renderer.setCameraNearFarPlanes(0.00999999978f, farPlane); // 0x3c23d70a
        // The groove handlers (evOnRenderBegin/End → TrackAvatar::
        // setDynamicGrooveVisibility, lambdas 0x1401969f0 / 0x140196bc0):
        // the groove is not ported.
    }
    cube.setCubemapSize(size);
}

std::optional<render::Kn5Scene> loadStaticCubemapModel(const std::filesystem::path& root, const std::string& track,
                                                       render::GraphicsManager& graphics) {
    std::string file = "content/tracks/" + track + "/cubemap_model.kn5";
    std::error_code ec;
    if (!std::filesystem::is_regular_file(root / file, ec)) file = "content/objects3D/cubemap_model.kn5";
    auto bytes = core::readFile(root / file);
    if (!bytes) {
        std::printf("ERROR: cannot open %s\n", file.c_str());
        return std::nullopt;
    }
    auto parsed = model::parseKn5(*bytes);
    if (!parsed.file) {
        std::printf("ERROR: %s: %s\n", file.c_str(), parsed.error.c_str());
        return std::nullopt;
    }
    // KN5IO::load, then GraphicsManager::compile — buildKn5Scene does both.
    return render::buildKn5Scene(*parsed.file, *bytes, graphics, file);
}

void renderStaticCubemap(SceneCubeMap& cube, render::Node& model, const core::mat44f& sceneCameraMatrix,
                         const std::function<void(const render::RenderContext&)>& sceneSkyBox) {
    const int kept = cube.renderer.facesPerFrame;
    cube.renderer.facesPerFrame = 6;
    cube.renderer.render(*cube.cubeMap, model, sceneCameraMatrix, sceneSkyBox);
    cube.renderer.facesPerFrame = kept;
}

} // namespace oac::app
