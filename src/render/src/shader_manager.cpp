#include "render/shader_manager.h"

#include <cstdio>

namespace oac::render {

ShaderManager::ShaderManager(GraphicsManager* graphics_, std::filesystem::path root) : graphics(graphics_), root_(std::move(root)) {}

Shader* ShaderManager::getShader(const std::string& name) {
    // std::_Find_if with the search lambda (0x1402277e0) compares
    // Shader::name (initShaderBinary's file name without extension) with
    // the one asked for.
    for (const auto& s : shaders) {
        if (s->name == name) return s.get();
    }
    const std::filesystem::path base = root_ / "system" / "shaders" / "win" / name;
    std::filesystem::path ps = base, vs = base;
    ps += "_ps.fxo";
    vs += "_vs.fxo";
    std::error_code ec;
    if (std::filesystem::exists(ps, ec) && std::filesystem::exists(vs, ec)) {
        shaders.push_back(std::make_unique<Shader>(graphics, base));
        return shaders.back().get();
    }
    std::printf("ERROR: Shader %s NOT FOUND, RETURNING NULL\n", name.c_str());
    std::fflush(stdout);
    return nullptr;
}

} // namespace oac::render
