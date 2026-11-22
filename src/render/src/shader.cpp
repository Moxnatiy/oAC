#include "render/shader.h"

#include "render/graphics_manager.h"

#include <cstdio>

namespace oac::render {

int Shader::guidCount = 0;

ShaderVariable::ShaderVariable(std::string name_, CBuffer* buffer_, int offset_, int size_)
    : name(std::move(name_)), size(size_), offset(offset_), buffer(buffer_) {
    switch (size_) {
    case 4: type = VariableType::Float; break;
    case 8: type = VariableType::Float2; break;
    case 12: type = VariableType::Float3; break;
    case 16: type = VariableType::Float4; break;
    case 64: type = VariableType::Matrix; break;
    default:
        type = VariableType::Undefined;
        if (name != "bones") std::printf("ERROR: Variable type cannot be found\n");
        break;
    }
}

Shader::Shader(GraphicsManager* graphics_, std::filesystem::path filename_)
    : graphics(graphics_), filename(std::move(filename_)) {
    kid = kgl::kglCreateShader(filename);
    useNullPS = false;
    isAlphaTested = kgl::kglShaderGetParam(kid, 0) != 0;
    ilType = kgl::kglShaderGetParam(kid, 1);
    initShaderBinary();
}

Shader::~Shader() {
    if (kid != nullptr) kgl::kglDestroyShader(kid);
}

ShaderVariable* Shader::getVar(const std::string& n) const {
    for (const auto& v : vars) {
        if (v->name == n) return v.get();
    }
    return nullptr;
}

void Shader::initShaderBinary() {
    // Path::getFileNameWithoutExtension of the name kglCreateShader took
    // ("system/shaders/win/GL" → "GL").
    name = filename.stem().string();
    guid = ++guidCount;
    reflectVars();
}

void Shader::reflectVars() {
    if (kid == nullptr) return;
    // 1. Every constant buffer the program declares: a system or registered
    //    one by name (GraphicsManager::getCBuffer), else one of the
    //    program's own at the declared slot and size.
    const unsigned nCB = kgl::kglShaderGetCBuffersCount(kid);
    for (unsigned i = 0; i < nCB; ++i) {
        const kgl::ShaderCBufferDesc d = kgl::kglShaderGetCBufferDescAtIndex(kid, i);
        if (graphics->getCBuffer(d.name) == nullptr) {
            cBuffers.push_back(std::make_unique<CBuffer>(static_cast<int>(d.slot), static_cast<int>(d.size)));
        }
    }
    // 2. Every variable **of a buffer that is not a system one** (the whole
    //    block is under getCBuffer(cBufferName) == null in reflectVars,
    //    0x14021a550):
    //    the program's own buffer with the variable's slot (null when
    //    none); a name already in `vars` is skipped. A system buffer's
    //    variables get no ShaderVariable — so no material ever writes into
    //    a system buffer, and initShaderVars never misses a buffer.
    const unsigned nVars = kgl::kglShaderGetVarsCount(kid);
    for (unsigned i = 0; i < nVars; ++i) {
        const kgl::ShaderVarDesc d = kgl::kglShaderGetVarDescAtIndex(kid, i);
        if (graphics->getCBuffer(d.cBufferName) != nullptr) continue;
        CBuffer* cb = nullptr;
        for (const auto& own : cBuffers) {
            if (own->slot == static_cast<int>(d.cBufferSlot)) {
                cb = own.get();
                break;
            }
        }
        if (getVar(d.name) != nullptr) continue;
        vars.push_back(std::make_unique<ShaderVariable>(d.name, cb, static_cast<int>(d.offset), static_cast<int>(d.size)));
    }
    // 3. Every texture: a ShaderResource(name, slot).
    const unsigned nTex = kgl::kglShaderGetTexturesCount(kid);
    for (unsigned i = 0; i < nTex; ++i) {
        const kgl::ShaderTextureDesc d = kgl::kglShaderGetTextureDescAtIndex(kid, i);
        resources.push_back({d.name, d.slot});
    }
}

} // namespace oac::render
