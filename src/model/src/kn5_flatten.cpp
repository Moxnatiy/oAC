#include "model/kn5_flatten.h"

#include <cmath>

namespace oac::model {
namespace {

std::size_t countMeshes(const Kn5Node& n) {
    std::size_t c = n.nodeClass == Kn5NodeClass::eMesh ? 1 : 0;
    for (const auto& child : n.children) c += countMeshes(child);
    return c;
}

core::vec3f normalized(core::vec3f v) {
    const float len = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    if (len > 0.0f) {
        v.x /= len;
        v.y /= len;
        v.z /= len;
    }
    return v;
}

struct Context {
    const Kn5File& file;
    FlatGeometry& out;
    FlattenStats& stats;
    const FlattenOptions& options;
};

bool isBlended(const Context& c, const Kn5Node& n) {
    if (n.materialId < 0 || static_cast<std::size_t>(n.materialId) >= c.file.materials.size()) return false;
    const Kn5Material& m = c.file.materials[static_cast<std::size_t>(n.materialId)];
    return m.alphaBlend != 0 && m.alphaTested == 0; // eAlphaBlend (alphaTested wins)
}

void walk(const Context& c, const Kn5Node& n, const core::mat44f& parentWorld, bool emit) {
    if (c.options.only && n.name == *c.options.only) emit = true;
    if (!n.isActive || (emit && c.options.hidden && c.options.hidden->count(n.name))) {
        c.stats.meshesSkippedInactive += countMeshes(n);
        return;
    }
    // Only eTransform carries a matrix; the others keep the identity they are
    // constructed with (Node::Node — not read; the kn5 reader does not set it).
    core::mat44f local = n.matrix;
    if (n.nodeClass == Kn5NodeClass::eTransform && c.options.preRotate) {
        if (const auto it = c.options.preRotate->find(n.name); it != c.options.preRotate->end()) {
            local = core::mul(it->second, n.matrix);
        }
    }
    const core::mat44f world = n.nodeClass == Kn5NodeClass::eTransform ? core::mul(local, parentWorld) : parentWorld;

    if (n.nodeClass == Kn5NodeClass::eSkinnedMesh) {
        ++c.stats.skinnedSkipped;
    } else if (n.nodeClass == Kn5NodeClass::eMesh && emit) {
        if (!n.isVisible || (n.isRenderable && *n.isRenderable == 0)) {
            ++c.stats.meshesSkippedInvisible;
        } else if (c.options.skipAlphaBlended && isBlended(c, n)) {
            ++c.stats.blendedSkipped;
        } else {
            ++c.stats.meshesDrawn;
            const auto base = static_cast<std::uint32_t>(c.out.vertices.size());
            c.out.vertices.reserve(c.out.vertices.size() + n.vertices.size());
            for (const auto& v : n.vertices) {
                c.out.vertices.push_back({core::transformPoint(v.pos, world), normalized(core::transformVector(v.normal, world))});
            }
            c.out.indices.reserve(c.out.indices.size() + n.indices.size());
            for (const auto i : n.indices) {
                c.out.indices.push_back(base + i);
            }
        }
    }
    for (const auto& child : n.children) {
        walk(c, child, world, emit);
    }
}

bool find(const Kn5Node& n, const core::mat44f& parentWorld, const std::string& name, core::mat44f& world) {
    const core::mat44f w = n.nodeClass == Kn5NodeClass::eTransform ? core::mul(n.matrix, parentWorld) : parentWorld;
    if (n.name == name) {
        world = w;
        return true;
    }
    for (const auto& child : n.children) {
        if (find(child, w, name, world)) return true;
    }
    return false;
}

} // namespace

void flattenKn5(const Kn5File& file, const core::mat44f& placement, FlatGeometry& out, FlattenStats& stats,
                const FlattenOptions& options) {
    walk(Context{file, out, stats, options}, file.root, placement, options.only == nullptr);
}

bool findNodeWorld(const Kn5File& file, const std::string& name, core::mat44f& world) {
    return find(file.root, core::mat44f{}, name, world);
}

} // namespace oac::model
