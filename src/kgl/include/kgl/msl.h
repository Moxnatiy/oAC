#pragma once

// A Shader Model 4 program (kgl/dxbc.h) as Metal Shading Language source,
// for SDL_GPU's Metal backend. The bindings are remapped to what SDL_GPU
// offers, and the map is returned so kgl binds the D3D11 slots to them:
//
// * every constant buffer the program declares is one member of a single
//   uniform block, SDL_GPU uniform slot 0 (SDL_GPU has 4 per stage, the
//   corpus uses up to 5 buffers, slots up to 13) — `constantBuffers` lists
//   them in that block's order, each `float4 cbN[size]` at `offset` bytes;
// * D3D11 samples texture tN with any sampler sM; SDL_GPU binds a texture
//   and a sampler as a pair — `samplerPairs` lists the (t, s) pairs the
//   program uses, pair k at SDL_GPU sampler slot k (a texture read without a
//   sampler, ld_ms and resinfo, gets a pair with no sampler).
//
// docs/functions/kgl.md, "The shaders".

#include "kgl/dxbc.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace oac::kgl::msl {

struct ConstantBufferSlot {
    std::uint32_t slot = 0;    // D3D11 cbN
    std::uint32_t vec4s = 0;   // the declared size, in float4s
    std::uint32_t offset = 0;  // bytes into the uniform block
};

struct SamplerPair {
    std::uint32_t texture = 0; // D3D11 tN
    std::int32_t sampler = -1; // D3D11 sM, −1: none (a load)
    std::uint32_t dimension = 0; // D3D10_SB_RESOURCE_DIMENSION of tN
};

struct VertexInput {
    std::string semanticName;
    std::uint32_t semanticIndex = 0;
    std::uint32_t reg = 0;
    std::uint8_t mask = 0;
    std::uint32_t componentType = 0; // 1 uint, 2 sint, 3 float
};

struct Translation {
    std::string source;     // MSL
    std::string entry;      // the entry point's name
    std::vector<ConstantBufferSlot> constantBuffers;
    std::uint32_t uniformBytes = 0;
    std::vector<SamplerPair> samplerPairs;
    std::vector<VertexInput> vertexInputs; // a vertex program: [[attribute(k)]] = vertexInputs[k]
    std::uint32_t colorOutputs = 0;        // a pixel program: the highest o register + 1
    bool writesDepth = false;
};

std::optional<Translation> translate(const dxbc::Shader& shader, std::string* error = nullptr);

} // namespace oac::kgl::msl
