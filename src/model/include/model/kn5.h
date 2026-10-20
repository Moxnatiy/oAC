#pragma once

// The kn5 model format, as KN5IO::load reads it (acs.exe 1.16.4, 0x1402151a0;
// the whole reader is in docs/functions/KunosSim.md). This module parses the
// bytes; it does not create GPU resources, and it keeps every field the
// original reads, used or not.

#include "core/math.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace oac::model {

// eNodeClassID (acs.pdb).
enum class Kn5NodeClass : std::int32_t {
    eNode = 0,
    eTransform = 1,
    eMesh = 2,
    eSkinnedMesh = 3,
};

// KN5IO::loadTexture (0x1402171a0). `active == 0` means nothing else was read.
struct Kn5Texture {
    std::int32_t active = 0;
    std::string name;
    std::int32_t size = 0;
    std::size_t dataOffset = 0; // where the embedded bytes start in the file
};

// One shader property record: name + float + vec2 + vec3 + vec4 (40 bytes).
// Which of the values the engine uses depends on the shader variable's type
// (KN5IO::loadMaterialsBinary, 0x140216240).
struct Kn5ShaderProperty {
    std::string name;
    float valueA = 0;
    core::vec2f valueB;
    core::vec3f valueC;
    core::vec4f valueD;
};

struct Kn5TextureMapping {
    std::string name;     // the shader resource (Material::getResourceIndex)
    std::int32_t slot = 0; // read and kept; its use is not established
    std::string texture;
};

struct Kn5Material {
    std::string name;
    std::string shader;
    std::uint8_t alphaBlend = 0;  // non-zero → eAlphaBlend
    std::uint8_t alphaTested = 0; // non-zero → eAlphaToCoverage (wins over alphaBlend)
    std::optional<std::int32_t> depthMode; // only present when version > 4
    std::vector<Kn5ShaderProperty> properties;
    std::vector<Kn5TextureMapping> mappings;
};

// MeshVertex (0x2c bytes) and SkinnedMeshVertex (0x4c bytes), acs.pdb.
struct Kn5Vertex {
    core::vec3f pos;
    core::vec3f normal;
    core::vec2f texCoord;
    core::vec3f tangent;
};
static_assert(sizeof(Kn5Vertex) == 0x2c);

struct Kn5SkinnedVertex {
    core::vec3f pos;
    core::vec3f normal;
    core::vec2f texCoord;
    core::vec3f tangent;
    core::vec4f weights;
    core::vec4f bones; // bone indices, stored as floats
};
static_assert(sizeof(Kn5SkinnedVertex) == 0x4c);

struct Kn5Bone {
    std::string name;
    core::mat44f bindMatrix;
};

struct Kn5Node {
    Kn5NodeClass nodeClass = Kn5NodeClass::eNode;
    std::string name;
    std::uint8_t isActive = 1;

    // eTransform
    core::mat44f matrix;

    // eMesh and eSkinnedMesh (Renderable)
    std::uint8_t castShadows = 0;
    std::uint8_t isVisible = 0;
    std::uint8_t isTransparent = 0;
    std::vector<Kn5Vertex> vertices;               // eMesh
    std::vector<Kn5SkinnedVertex> skinnedVertices; // eSkinnedMesh
    std::vector<Kn5Bone> bones;                    // eSkinnedMesh
    std::vector<std::uint16_t> indices;
    std::int32_t materialId = 0;
    // version > 2; the defaults are the engine object's construction values,
    // which are not read yet — "not measured"
    std::optional<std::int32_t> layer;
    std::optional<float> lodIn;
    std::optional<float> lodOut;
    // eMesh with version > 3
    std::optional<core::sphere> boundingSphere;
    std::optional<std::uint8_t> isRenderable;

    std::vector<Kn5Node> children;
};

struct Kn5File {
    char magic[6] = {};        // read, not checked by the original
    std::int32_t version = 0;
    std::optional<std::int32_t> dlcKey; // version >= 6
    std::vector<Kn5Texture> textures;
    std::vector<Kn5Material> materials;
    Kn5Node root;              // the file's single top node
};

struct Kn5Result {
    std::optional<Kn5File> file;
    std::string error;          // empty on success
    std::size_t endOffset = 0;  // where reading stopped
    // Material ids out of range (the original prints `ERROR: matid=%d` and
    // marks loadSuccess = false, but keeps the node).
    int badMaterialIds = 0;
};

// Parses a whole kn5 file from memory. Does not apply the DLC gate: the caller
// compares `dlcKey` against the keys it accepts (KN5IO::load returns null for
// a non-zero key not in KN5IO::dlc_keys).
Kn5Result parseKn5(std::span<const std::uint8_t> data);

} // namespace oac::model
