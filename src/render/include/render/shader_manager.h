#pragma once

// KunosSim's ShaderManager (acs.pdb, 0x28 bytes): the programs by name, each
// made once from system/shaders/win (docs/functions/KunosSim.md).

#include "render/shader.h"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace oac::render {

class ShaderManager {
public:
    // ShaderManager(graphics) (0x1402278b0). `root`: the install, the
    // directory the original runs in (its paths are relative to it).
    ShaderManager(GraphicsManager* graphics, std::filesystem::path root);

    // getShader(name) (0x140227b40): the one already made, else, when
    // system/shaders/win/<name>_ps.fxo and _vs.fxo both exist, a new
    // Shader("system/shaders/win/<name>"); else prints "ERROR: Shader %S NOT
    // FOUND, RETURNING NULL" and returns null.
    Shader* getShader(const std::string& name);
    // cleanup() (0x140227ae0): every shader deleted.
    void cleanup() { shaders.clear(); }

    GraphicsManager* graphics = nullptr;          // 0x8
    std::vector<std::unique_ptr<Shader>> shaders; // 0x10

private:
    std::filesystem::path root_;
};

} // namespace oac::render
