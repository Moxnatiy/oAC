// kn5_info: reads kn5 files with the engine's reader and checks each one is
// read exactly to its end.
//
//   kn5_info <file.kn5>              one file: header, textures, materials, node tree
//   kn5_info --all <directory>       every *.kn5 below it: counts, and every file
//                                    that fails or does not end where the file does
//   kn5_info --bounds <file.kn5>     every mesh's vertex bounds, as stored and
//                                    after its nodes' matrices (row vectors, the
//                                    translation in M41..M43), parents applied after
//   kn5_info --material <file.kn5> <name>  one material: its properties and maps
//
// The file is read into memory and parsed there; nothing is written.

#include "model/kn5.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace oac::model;

namespace {

std::vector<std::uint8_t> readFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(in), {});
}

const char* className(Kn5NodeClass c) {
    switch (c) {
    case Kn5NodeClass::eNode: return "eNode";
    case Kn5NodeClass::eTransform: return "eTransform";
    case Kn5NodeClass::eMesh: return "eMesh";
    case Kn5NodeClass::eSkinnedMesh: return "eSkinnedMesh";
    }
    return "?";
}

void printTree(const Kn5Node& n, int depth) {
    std::printf("%*s%s '%s'%s", depth * 2, "", className(n.nodeClass), n.name.c_str(), n.isActive ? "" : " (inactive)");
    if (n.nodeClass == Kn5NodeClass::eMesh || n.nodeClass == Kn5NodeClass::eSkinnedMesh) {
        std::printf(" verts=%zu idx=%zu mat=%d", n.vertices.size() + n.skinnedVertices.size(), n.indices.size(), n.materialId);
        if (n.layer) {
            std::printf(" layer=%d lod=[%g,%g]", *n.layer, *n.lodIn, *n.lodOut);
        }
        if (!n.bones.empty()) {
            std::printf(" bones=%zu", n.bones.size());
        }
    }
    std::printf("\n");
    for (const auto& c : n.children) {
        printTree(c, depth + 1);
    }
}

struct Stats {
    std::size_t nodes = 0, meshes = 0, skinned = 0, vertices = 0, indices = 0;
};

void count(const Kn5Node& n, Stats& s) {
    ++s.nodes;
    if (n.nodeClass == Kn5NodeClass::eMesh) ++s.meshes;
    if (n.nodeClass == Kn5NodeClass::eSkinnedMesh) ++s.skinned;
    s.vertices += n.vertices.size() + n.skinnedVertices.size();
    s.indices += n.indices.size();
    for (const auto& c : n.children) count(c, s);
}

int one(const fs::path& path) {
    const auto bytes = readFile(path);
    const auto r = parseKn5(bytes);
    if (!r.file) {
        std::printf("%s: ERROR %s (stopped at %zu of %zu)\n", path.string().c_str(), r.error.c_str(), r.endOffset, bytes.size());
        return 1;
    }
    const auto& f = *r.file;
    std::printf("%s: %zu bytes, magic '%.6s', version %d", path.string().c_str(), bytes.size(), f.magic, f.version);
    if (f.dlcKey) std::printf(", dlc key %d", *f.dlcKey);
    std::printf("\nread to %zu%s\n", r.endOffset, r.endOffset == bytes.size() ? " (the end)" : " — NOT the end");
    std::printf("textures: %zu\n", f.textures.size());
    for (const auto& t : f.textures) {
        std::printf("  [%d] '%s' %d bytes\n", t.active, t.name.c_str(), t.size);
    }
    std::printf("materials: %zu\n", f.materials.size());
    for (const auto& m : f.materials) {
        std::printf("  '%s' shader '%s' blend %u alphatest %u depth %d props %zu maps %zu\n", m.name.c_str(), m.shader.c_str(),
                    m.alphaBlend, m.alphaTested, m.depthMode ? *m.depthMode : -1, m.properties.size(), m.mappings.size());
    }
    printTree(f.root, 0);
    if (r.badMaterialIds) std::printf("bad material ids: %d\n", r.badMaterialIds);
    return r.endOffset == bytes.size() ? 0 : 1;
}

int all(const fs::path& dir) {
    std::size_t files = 0, ok = 0, notEnd = 0, bytesTotal = 0, textures = 0, materials = 0, badIds = 0;
    Stats s;
    std::map<std::string, std::size_t> shaders;
    std::vector<std::string> failures;
    for (const auto& e : fs::recursive_directory_iterator(dir)) {
        if (!e.is_regular_file() || e.path().extension() != ".kn5") continue;
        ++files;
        const auto bytes = readFile(e.path());
        bytesTotal += bytes.size();
        const auto r = parseKn5(bytes);
        if (!r.file) {
            failures.push_back(e.path().string() + ": " + r.error);
            continue;
        }
        if (r.endOffset != bytes.size()) {
            ++notEnd;
            failures.push_back(e.path().string() + ": stopped at " + std::to_string(r.endOffset) + " of " + std::to_string(bytes.size()));
            continue;
        }
        ++ok;
        textures += r.file->textures.size();
        materials += r.file->materials.size();
        badIds += static_cast<std::size_t>(r.badMaterialIds);
        for (const auto& m : r.file->materials) ++shaders[m.shader];
        count(r.file->root, s);
    }
    std::printf("files: %zu (%zu MB), read exactly to the end: %zu, failed: %zu, not at the end: %zu\n", files, bytesTotal >> 20, ok,
                files - ok - notEnd, notEnd);
    std::printf("textures %zu, materials %zu, nodes %zu, meshes %zu, skinned %zu, vertices %zu, indices %zu, bad material ids %zu\n",
                textures, materials, s.nodes, s.meshes, s.skinned, s.vertices, s.indices, badIds);
    std::printf("shaders (%zu):\n", shaders.size());
    for (const auto& [name, n] : shaders) std::printf("  %6zu %s\n", n, name.c_str());
    for (const auto& f : failures) std::printf("FAIL %s\n", f.c_str());
    return failures.empty() ? 0 : 1;
}

// p · M for a row vector p (the kn5's matrices: translation in M41..M43).
oac::core::vec3f apply(const oac::core::mat44f& m, const oac::core::vec3f& p) {
    return {p.x * m.M11 + p.y * m.M21 + p.z * m.M31 + m.M41, p.x * m.M12 + p.y * m.M22 + p.z * m.M32 + m.M42,
            p.x * m.M13 + p.y * m.M23 + p.z * m.M33 + m.M43};
}

void bounds(const Kn5Node& n, std::vector<const oac::core::mat44f*>& chain) {
    if (n.nodeClass == Kn5NodeClass::eTransform) chain.push_back(&n.matrix);
    if (n.nodeClass == Kn5NodeClass::eMesh && !n.vertices.empty()) {
        oac::core::vec3f lo = n.vertices[0].pos, hi = lo, wlo{1e30f, 1e30f, 1e30f}, whi{-1e30f, -1e30f, -1e30f};
        for (const auto& v : n.vertices) {
            lo = {std::min(lo.x, v.pos.x), std::min(lo.y, v.pos.y), std::min(lo.z, v.pos.z)};
            hi = {std::max(hi.x, v.pos.x), std::max(hi.y, v.pos.y), std::max(hi.z, v.pos.z)};
            oac::core::vec3f w = v.pos;
            for (auto it = chain.rbegin(); it != chain.rend(); ++it) w = apply(**it, w); // innermost first
            wlo = {std::min(wlo.x, w.x), std::min(wlo.y, w.y), std::min(wlo.z, w.z)};
            whi = {std::max(whi.x, w.x), std::max(whi.y, w.y), std::max(whi.z, w.z)};
        }
        std::printf("'%s' %zu verts\n  stored  x [%g, %g] y [%g, %g] z [%g, %g]\n  placed  x [%g, %g] y [%g, %g] z [%g, %g]\n",
                    n.name.c_str(), n.vertices.size(), lo.x, hi.x, lo.y, hi.y, lo.z, hi.z, wlo.x, whi.x, wlo.y, whi.y, wlo.z, whi.z);
    }
    for (const auto& c : n.children) bounds(c, chain);
    if (n.nodeClass == Kn5NodeClass::eTransform) chain.pop_back();
}

int boundsOf(const fs::path& path) {
    const auto bytes = readFile(path);
    const auto r = parseKn5(bytes);
    if (!r.file) {
        std::printf("%s: ERROR %s\n", path.string().c_str(), r.error.c_str());
        return 1;
    }
    std::vector<const oac::core::mat44f*> chain;
    bounds(r.file->root, chain);
    return 0;
}

// --material: one material whole — every property's four values and every
// texture mapping.
int materialOf(const fs::path& path, const std::string& name) {
    const auto bytes = readFile(path);
    const auto r = parseKn5(bytes);
    if (!r.file) {
        std::printf("%s: ERROR %s\n", path.string().c_str(), r.error.c_str());
        return 1;
    }
    int found = 0;
    for (const auto& m : r.file->materials) {
        if (m.name != name) continue;
        ++found;
        std::printf("'%s' shader '%s' blend %u alphatest %u depth %d\n", m.name.c_str(), m.shader.c_str(), m.alphaBlend,
                    m.alphaTested, m.depthMode.value_or(-1));
        for (const auto& p : m.properties)
            std::printf("  %-20s A %.9g  B (%.9g %.9g)  C (%.9g %.9g %.9g)  D (%.9g %.9g %.9g %.9g)\n", p.name.c_str(),
                        static_cast<double>(p.valueA), static_cast<double>(p.valueB.x), static_cast<double>(p.valueB.y),
                        static_cast<double>(p.valueC.x), static_cast<double>(p.valueC.y), static_cast<double>(p.valueC.z),
                        static_cast<double>(p.valueD.x), static_cast<double>(p.valueD.y), static_cast<double>(p.valueD.z),
                        static_cast<double>(p.valueD.w));
        for (const auto& t : m.mappings) std::printf("  map %-16s slot %d '%s'\n", t.name.c_str(), t.slot, t.texture.c_str());
    }
    if (!found) std::printf("no material '%s'\n", name.c_str());
    return found ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--all") return all(argv[2]);
    if (argc == 3 && std::string(argv[1]) == "--bounds") return boundsOf(argv[2]);
    if (argc == 4 && std::string(argv[1]) == "--material") return materialOf(argv[2], argv[3]);
    if (argc == 2) return one(argv[1]);
    std::fprintf(stderr, "usage: kn5_info <file.kn5> | kn5_info --all <directory>\n");
    return 2;
}
