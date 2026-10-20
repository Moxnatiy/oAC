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

void walk(const Kn5Node& n, const core::mat44f& parentWorld, FlatGeometry& out, FlattenStats& stats) {
    if (!n.isActive) {
        stats.meshesSkippedInactive += countMeshes(n);
        return;
    }
    // Only eTransform carries a matrix; the others keep the identity they are
    // constructed with (Node::Node — not read; the kn5 reader does not set it).
    const core::mat44f world = n.nodeClass == Kn5NodeClass::eTransform ? core::mul(n.matrix, parentWorld) : parentWorld;

    if (n.nodeClass == Kn5NodeClass::eSkinnedMesh) {
        ++stats.skinnedSkipped;
    } else if (n.nodeClass == Kn5NodeClass::eMesh) {
        if (!n.isVisible || (n.isRenderable && *n.isRenderable == 0)) {
            ++stats.meshesSkippedInvisible;
        } else {
            ++stats.meshesDrawn;
            const auto base = static_cast<std::uint32_t>(out.vertices.size());
            out.vertices.reserve(out.vertices.size() + n.vertices.size());
            for (const auto& v : n.vertices) {
                out.vertices.push_back({core::transformPoint(v.pos, world), normalized(core::transformVector(v.normal, world))});
            }
            out.indices.reserve(out.indices.size() + n.indices.size());
            for (const auto i : n.indices) {
                out.indices.push_back(base + i);
            }
        }
    }
    for (const auto& child : n.children) {
        walk(child, world, out, stats);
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

void flattenKn5(const Kn5File& file, const core::mat44f& placement, FlatGeometry& out, FlattenStats& stats) {
    walk(file.root, placement, out, stats);
}

bool findNodeWorld(const Kn5File& file, const std::string& name, core::mat44f& world) {
    return find(file.root, core::mat44f{}, name, world);
}

} // namespace oac::model
