#pragma once

// KunosSim's Shader, ShaderVariable and ShaderResource (acs.pdb): a kgl
// program with its variables bound to constant buffers by reflection
// (docs/functions/KunosSim.md).

#include "kgl/kgl.h"
#include "render/cbuffer.h"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace oac::render {

class GraphicsManager;

// eVariableType (acs.pdb: eFloat 0 … eMatrix 4, eTypeUndefined 5): the
// variable's type by its size in bytes (ShaderVariable::ShaderVariable
// 0x140209460).
enum class VariableType { Float = 0, Float2 = 1, Float3 = 2, Float4 = 3, Matrix = 4, Undefined = 5 };

// ShaderVariable (0x40 bytes).
struct ShaderVariable {
    // ShaderVariable(name, buffer, offset, size) (0x140209460): size 4, 8,
    // 12, 16, 64 → float … matrix; any other is undefined and prints
    // "ERROR: Variable type cannot be found" unless the name is "bones".
    ShaderVariable(std::string name, CBuffer* buffer, int offset, int size);
    // set(data) (0x140209600): `size` bytes at `offset` of the buffer.
    void set(const void* src) { buffer->set(src, offset, size); }

    std::string name;                       // 0x8
    VariableType type = VariableType::Undefined; // 0x28
    int size = 0;                           // 0x2c
    int offset = 0;                         // 0x30
    CBuffer* buffer = nullptr;              // 0x38
};

// ShaderResource (0x30 bytes): a texture the program reads, at its slot.
struct ShaderResource {
    std::string name; // 0x8
    int slot = 0;     // 0x28
};

class Shader {
public:
    // Shader(graphics, filename) (0x140219de0): kglCreateShader(filename);
    // isAlphaTested = param 0 ≠ 0, ilType = param 1; initShaderBinary.
    Shader(GraphicsManager* graphics, std::filesystem::path filename);
    ~Shader();
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    // apply() (0x14021a3b0): kglSetShader.
    void apply() { kgl::kglSetShader(kid); }
    // getVar(name) (0x14021a3c0): the first variable of that name, else null.
    ShaderVariable* getVar(const std::string& name) const;

    std::string name;                                     // 0x8
    std::vector<std::unique_ptr<ShaderVariable>> vars;    // 0x28
    std::vector<ShaderResource> resources;                // 0x40
    std::vector<std::unique_ptr<CBuffer>> cBuffers;       // 0x58: the program's own, not the system ones
    std::vector<std::string> options;                     // 0x70: not filled by anything read
    bool isAlphaTested = false;                           // 0x88
    int ilType = 0;                                       // 0x8c: ILType (kgl's input layout type)
    int guid = 0;                                         // 0x90
    bool useNullPS = false;                               // 0x94
    static int guidCount;                                 // static
    GraphicsManager* graphics = nullptr;                  // 0x98
    std::filesystem::path filename;                       // 0xa0
    kgl::KGLShader* kid = nullptr;                        // 0xc0

private:
    // initShaderBinary() (0x14021a490): name = the file name without its
    // extension, guid = ++guidCount, reflectVars.
    void initShaderBinary();
    // reflectVars() (0x14021a550).
    void reflectVars();
};

} // namespace oac::render
