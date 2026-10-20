#include "model/kn5.h"

#include "core/byte_reader.h"

#include <cstring>

// Every step below follows KN5IO in acs.exe 1.16.4; the addresses and the
// version branches are in docs/functions/KunosSim.md.

namespace oac::model {
namespace {

using core::ByteReader;

// Counts read from the file are ints; a negative count reads nothing (the
// original's loops run `while (i < count)`), and a count larger than the bytes
// left can only fail.
std::size_t countOf(std::int32_t n) { return n > 0 ? static_cast<std::size_t>(n) : 0; }

template <class T>
bool readArray(ByteReader& r, std::vector<T>& out, std::size_t count) {
    if (count > r.remaining() / sizeof(T)) {
        r.skip(r.remaining() + 1); // fail
        return false;
    }
    const auto view = r.bytes(count * sizeof(T));
    out.resize(count);
    if (count) {
        std::memcpy(out.data(), view.data(), view.size());
    }
    return true;
}

// KN5IO::loadTexture (0x1402171a0): int active; only when non-zero: string
// name, int size, size bytes (read or skipped — either way consumed).
void readTexture(ByteReader& r, Kn5Texture& t) {
    t.active = r.read<std::int32_t>();
    if (t.active == 0) {
        return;
    }
    t.name = r.lengthPrefixedString();
    t.size = r.read<std::int32_t>();
    t.dataOffset = r.position();
    r.skip(countOf(t.size));
}

// KN5IO::loadMaterialsBinary (0x140216240), one material.
void readMaterial(ByteReader& r, std::int32_t version, Kn5Material& m) {
    m.name = r.lengthPrefixedString();
    m.shader = r.lengthPrefixedString();
    m.alphaBlend = r.read<std::uint8_t>();
    m.alphaTested = r.read<std::uint8_t>();
    if (version > 4) {
        m.depthMode = r.read<std::int32_t>();
    }
    const auto properties = countOf(r.read<std::int32_t>());
    for (std::size_t i = 0; i < properties && !r.failed(); ++i) {
        Kn5ShaderProperty p;
        p.name = r.lengthPrefixedString();
        p.valueA = r.read<float>();
        p.valueB = r.read<core::vec2f>();
        p.valueC = r.read<core::vec3f>();
        p.valueD = r.read<core::vec4f>();
        m.properties.push_back(std::move(p));
    }
    const auto mappings = countOf(r.read<std::int32_t>());
    for (std::size_t i = 0; i < mappings && !r.failed(); ++i) {
        Kn5TextureMapping t;
        t.name = r.lengthPrefixedString();
        t.slot = r.read<std::int32_t>();
        t.texture = r.lengthPrefixedString();
        m.mappings.push_back(std::move(t));
    }
}

struct NodeReader {
    ByteReader& r;
    std::int32_t version;
    std::size_t materialCount;
    Kn5Result& result;

    void readMaterialId(Kn5Node& n) {
        n.materialId = r.read<std::int32_t>();
        if (n.materialId < 0 || static_cast<std::size_t>(n.materialId) >= materialCount) {
            ++result.badMaterialIds;
        }
    }

    // KN5IO::loadBinaryV1 (0x140215650): classes 0 and 1 as in V2, any other
    // class is a Mesh; indices are u32 narrowed to u16; nothing after the
    // material id.
    bool readV1(Kn5Node& n, std::int32_t childCount) {
        if (n.nodeClass == Kn5NodeClass::eTransform) {
            n.matrix = r.read<core::mat44f>();
        } else if (n.nodeClass != Kn5NodeClass::eNode) {
            n.castShadows = r.read<std::uint8_t>();
            n.isVisible = r.read<std::uint8_t>();
            n.isTransparent = r.read<std::uint8_t>();
            readArray(r, n.vertices, countOf(r.read<std::int32_t>()));
            std::vector<std::uint32_t> wide;
            readArray(r, wide, countOf(r.read<std::int32_t>()));
            n.indices.reserve(wide.size());
            for (const auto i : wide) {
                n.indices.push_back(static_cast<std::uint16_t>(i));
            }
            readMaterialId(n);
        }
        return readChildren(n, childCount);
    }

    // KN5IO::loadBinaryV2 (0x140215aa0).
    bool readV2(Kn5Node& n, std::int32_t childCount) {
        switch (n.nodeClass) {
        case Kn5NodeClass::eNode:
            break;
        case Kn5NodeClass::eTransform:
            n.matrix = r.read<core::mat44f>();
            break;
        case Kn5NodeClass::eMesh:
            n.castShadows = r.read<std::uint8_t>();
            n.isVisible = r.read<std::uint8_t>();
            n.isTransparent = r.read<std::uint8_t>();
            readArray(r, n.vertices, countOf(r.read<std::int32_t>()));
            readArray(r, n.indices, countOf(r.read<std::int32_t>()));
            readMaterialId(n);
            if (version > 2) {
                n.layer = r.read<std::int32_t>();
                n.lodIn = r.read<float>();
                n.lodOut = r.read<float>();
            }
            if (version > 3) {
                n.boundingSphere = r.read<core::sphere>();
                n.isRenderable = r.read<std::uint8_t>();
            }
            break;
        case Kn5NodeClass::eSkinnedMesh: {
            n.castShadows = r.read<std::uint8_t>();
            n.isVisible = r.read<std::uint8_t>();
            n.isTransparent = r.read<std::uint8_t>();
            const auto bones = countOf(r.read<std::int32_t>());
            for (std::size_t i = 0; i < bones && !r.failed(); ++i) {
                Kn5Bone b;
                b.name = r.lengthPrefixedString();
                b.bindMatrix = r.read<core::mat44f>();
                n.bones.push_back(std::move(b));
            }
            readArray(r, n.skinnedVertices, countOf(r.read<std::int32_t>()));
            readArray(r, n.indices, countOf(r.read<std::int32_t>()));
            readMaterialId(n);
            if (version > 2) {
                n.layer = r.read<std::int32_t>();
                n.lodIn = r.read<float>();
                n.lodOut = r.read<float>();
            }
            break;
        }
        default:
            // The original prints `ERROR newNode IS NULL`; what it does with
            // the children of a null node is not established, so stop here.
            result.error = "unknown node class " + std::to_string(static_cast<int>(n.nodeClass)) +
                           " at node '" + n.name + "'";
            return false;
        }
        return readChildren(n, childCount);
    }

    bool readNode(Kn5Node& n) {
        n.nodeClass = static_cast<Kn5NodeClass>(r.read<std::int32_t>());
        n.name = r.lengthPrefixedString();
        const auto childCount = r.read<std::int32_t>();
        n.isActive = r.read<std::uint8_t>();
        if (r.failed()) {
            return false;
        }
        return version == 1 ? readV1(n, childCount) : readV2(n, childCount);
    }

    bool readChildren(Kn5Node& n, std::int32_t childCount) {
        const auto count = countOf(childCount);
        n.children.reserve(count < 4096 ? count : 4096);
        for (std::size_t i = 0; i < count; ++i) {
            if (r.failed()) {
                return false;
            }
            n.children.emplace_back();
            if (!readNode(n.children.back())) {
                return false;
            }
        }
        return !r.failed();
    }
};

} // namespace

Kn5Result parseKn5(std::span<const std::uint8_t> data) {
    Kn5Result result;
    ByteReader r(data);
    Kn5File file;

    // KN5IO::load (0x1402151a0): 6 bytes of magic (not checked), int version,
    // int DLC key from version 6 on.
    const auto magic = r.bytes(6);
    if (!magic.empty()) {
        std::memcpy(file.magic, magic.data(), 6);
    }
    file.version = r.read<std::int32_t>();
    if (file.version >= 6) {
        file.dlcKey = r.read<std::int32_t>();
    }

    const auto textures = countOf(r.read<std::int32_t>());
    for (std::size_t i = 0; i < textures && !r.failed(); ++i) {
        file.textures.emplace_back();
        readTexture(r, file.textures.back());
    }
    const auto materials = countOf(r.read<std::int32_t>());
    for (std::size_t i = 0; i < materials && !r.failed(); ++i) {
        file.materials.emplace_back();
        readMaterial(r, file.version, file.materials.back());
    }

    NodeReader nodes{r, file.version, file.materials.size(), result};
    const bool ok = !r.failed() && nodes.readNode(file.root);
    result.endOffset = r.position();
    if (!ok || r.failed()) {
        if (result.error.empty()) {
            result.error = "read past the end of the file at offset " + std::to_string(r.position());
        }
        return result;
    }
    result.file = std::move(file);
    return result;
}

} // namespace oac::model
