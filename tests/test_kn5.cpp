// kn5 reader against small files built here, one per branch of KN5IO
// (docs/functions/KunosSim.md): the header with and without the DLC key, an
// inactive texture, the depth mode from version 5, every node class, the
// version-gated mesh fields, V1's 32-bit indices, and truncation.

#include "check.h"
#include "model/kn5.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace oac::model;

namespace {

struct Writer {
    std::vector<std::uint8_t> bytes;

    template <class T>
    Writer& put(T v) {
        const auto* p = reinterpret_cast<const std::uint8_t*>(&v);
        bytes.insert(bytes.end(), p, p + sizeof(T));
        return *this;
    }
    Writer& i32(std::int32_t v) { return put(v); }
    Writer& u8(std::uint8_t v) { return put(v); }
    Writer& f32(float v) { return put(v); }
    Writer& str(const std::string& s) {
        i32(static_cast<std::int32_t>(s.size()));
        bytes.insert(bytes.end(), s.begin(), s.end());
        return *this;
    }
    Writer& floats(int n, float base) {
        for (int i = 0; i < n; ++i) {
            f32(base + static_cast<float>(i));
        }
        return *this;
    }
    Writer& header(std::int32_t version, std::int32_t dlc = 0) {
        bytes.insert(bytes.end(), {'s', 'c', '6', '9', '6', '9'});
        i32(version);
        if (version >= 6) {
            i32(dlc);
        }
        return *this;
    }
};

// One material, named "mat", with one property and one texture mapping.
void material(Writer& w, std::int32_t version) {
    w.str("mat").str("ksPerPixel").u8(1).u8(0);
    if (version > 4) {
        w.i32(1);
    }
    w.i32(1).str("ksDiffuse").floats(10, 0.5f);
    w.i32(1).str("txDiffuse").i32(0).str("tex.dds");
}

void meshNode(Writer& w, std::int32_t version, const std::string& name) {
    w.i32(2).str(name).i32(0).u8(1);
    w.u8(1).u8(1).u8(0);
    w.i32(3);
    for (int v = 0; v < 3; ++v) {
        w.floats(11, static_cast<float>(v * 100));
    }
    w.i32(3).put<std::uint16_t>(0).put<std::uint16_t>(1).put<std::uint16_t>(2);
    w.i32(0);
    if (version > 2) {
        w.i32(7).f32(0.0f).f32(500.0f);
    }
    if (version > 3) {
        w.floats(3, 1.0f).f32(2.5f).u8(1);
    }
}

std::vector<std::uint8_t> file(std::int32_t version, std::int32_t dlc = 0) {
    Writer w;
    w.header(version, dlc);
    // two textures: one active with 4 bytes of data, one inactive
    w.i32(2);
    w.i32(1).str("tex.dds").i32(4).u8(0xde).u8(0xad).u8(0xbe).u8(0xef);
    w.i32(0);
    w.i32(1);
    material(w, version);
    // root transform with a mesh, a plain node and a skinned mesh
    w.i32(1).str("root").i32(3).u8(1).floats(16, 0.0f);
    meshNode(w, version, "mesh");
    w.i32(0).str("empty").i32(0).u8(0);
    w.i32(3).str("skin").i32(0).u8(1);
    w.u8(0).u8(1).u8(0);
    w.i32(1).str("bone").floats(16, 1.0f);
    w.i32(1).floats(19, 3.0f);
    w.i32(3).put<std::uint16_t>(0).put<std::uint16_t>(0).put<std::uint16_t>(0);
    w.i32(0);
    if (version > 2) {
        w.i32(1).f32(1.0f).f32(2.0f);
    }
    return w.bytes;
}

void testVersion(std::int32_t version) {
    const auto bytes = file(version, version >= 6 ? 912125 : 0);
    const auto result = parseKn5(bytes);
    CHECK(result.error.empty());
    CHECK(result.file.has_value());
    if (!result.file) {
        return;
    }
    const auto& f = *result.file;
    CHECK(result.endOffset == bytes.size());
    CHECK(std::memcmp(f.magic, "sc6969", 6) == 0);
    CHECK(f.version == version);
    CHECK(f.dlcKey.has_value() == (version >= 6));
    if (version >= 6) {
        CHECK(*f.dlcKey == 912125);
    }

    CHECK(f.textures.size() == 2);
    CHECK(f.textures[0].active == 1 && f.textures[0].name == "tex.dds" && f.textures[0].size == 4);
    CHECK(bytes[f.textures[0].dataOffset] == 0xde);
    CHECK(f.textures[1].active == 0 && f.textures[1].name.empty());

    CHECK(f.materials.size() == 1);
    const auto& m = f.materials[0];
    CHECK(m.name == "mat" && m.shader == "ksPerPixel" && m.alphaBlend == 1 && m.alphaTested == 0);
    CHECK(m.depthMode.has_value() == (version > 4));
    CHECK(m.properties.size() == 1 && m.properties[0].name == "ksDiffuse");
    CHECK(m.properties[0].valueA == 0.5f && m.properties[0].valueD.w == 9.5f);
    CHECK(m.mappings.size() == 1 && m.mappings[0].texture == "tex.dds");

    const auto& root = f.root;
    CHECK(root.nodeClass == Kn5NodeClass::eTransform && root.name == "root");
    CHECK(root.matrix.M11 == 0.0f && root.matrix.M44 == 15.0f);
    CHECK(root.children.size() == 3);
    if (root.children.size() != 3) {
        return;
    }
    const auto& mesh = root.children[0];
    CHECK(mesh.nodeClass == Kn5NodeClass::eMesh);
    CHECK(mesh.vertices.size() == 3 && mesh.vertices[2].pos.x == 200.0f && mesh.vertices[2].tangent.z == 210.0f);
    CHECK(mesh.indices.size() == 3 && mesh.indices[2] == 2);
    CHECK(mesh.layer.has_value() == (version > 2));
    CHECK(mesh.boundingSphere.has_value() == (version > 3));
    if (version > 3) {
        CHECK(mesh.boundingSphere->radius == 2.5f && *mesh.isRenderable == 1);
    }
    CHECK(root.children[1].nodeClass == Kn5NodeClass::eNode && root.children[1].isActive == 0);
    const auto& skin = root.children[2];
    CHECK(skin.nodeClass == Kn5NodeClass::eSkinnedMesh);
    CHECK(skin.bones.size() == 1 && skin.bones[0].name == "bone" && skin.bones[0].bindMatrix.M11 == 1.0f);
    CHECK(skin.skinnedVertices.size() == 1 && skin.skinnedVertices[0].bones.w == 21.0f);
    CHECK(!skin.boundingSphere.has_value());
    CHECK(result.badMaterialIds == 0);
}

void testV1() {
    Writer w;
    w.header(1);
    w.i32(0); // no textures
    w.i32(1);
    material(w, 1);
    w.i32(2).str("m").i32(0).u8(1).u8(0).u8(0).u8(0);
    w.i32(1).floats(11, 0.0f);
    w.i32(2).put<std::uint32_t>(0x10005).put<std::uint32_t>(1); // narrowed to u16
    w.i32(0);
    const auto result = parseKn5(w.bytes);
    CHECK(result.error.empty() && result.file);
    if (result.file) {
        CHECK(result.file->root.indices.size() == 2 && result.file->root.indices[0] == 5);
        CHECK(!result.file->root.layer.has_value());
    }
}

void testErrors() {
    auto bytes = file(6);
    bytes.resize(bytes.size() - 5);
    const auto truncated = parseKn5(bytes);
    CHECK(!truncated.file && !truncated.error.empty());

    Writer w;
    w.header(6).i32(0).i32(0);
    w.i32(9).str("odd").i32(0).u8(1);
    const auto unknown = parseKn5(w.bytes);
    CHECK(!unknown.file && unknown.error.find("unknown node class 9") != std::string::npos);

    Writer bad;
    bad.header(5).i32(0).i32(0);
    meshNode(bad, 5, "m"); // material id 0 with no materials
    const auto badId = parseKn5(bad.bytes);
    CHECK(badId.file && badId.badMaterialIds == 1);
}

} // namespace

int main() {
    for (std::int32_t v = 2; v <= 6; ++v) {
        testVersion(v);
    }
    testV1();
    testErrors();
    return CHECK_RESULT();
}
