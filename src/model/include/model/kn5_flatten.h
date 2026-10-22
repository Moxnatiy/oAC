#pragma once

// Flattens a kn5 node tree into world-space triangles for the debug view.
//
// This is a viewing aid, not the engine's renderer: which meshes the original
// draws, in which pass and with which LOD, is decided by its render code,
// which is not reversed yet. The filter here is stated, not reversed:
//   * a node with isActive == 0 is skipped with its subtree;
//   * a mesh with isVisible == 0 or isRenderable == 0 is skipped;
//   * every LOD range is drawn; skinned meshes are skipped.
// World matrices follow Node::getWorldMatrix: world = local * parentWorld.

#include "model/kn5.h"

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace oac::model {

struct FlatVertex {
    core::vec3f pos;
    core::vec3f normal;
};

struct FlatGeometry {
    std::vector<FlatVertex> vertices;
    std::vector<std::uint32_t> indices;
};

struct FlattenStats {
    std::size_t meshesDrawn = 0;
    std::size_t meshesSkippedInactive = 0;
    std::size_t meshesSkippedInvisible = 0;
    std::size_t skinnedSkipped = 0;
    std::size_t blendedSkipped = 0;
};

struct FlattenOptions {
    // Nodes skipped with their subtree — the engine's per-node visibility
    // flag (Node +0xd8), e.g. CarLodManager's COCKPIT_LR / STEER_LR.
    const std::set<std::string>* hidden = nullptr;
    // Meshes whose material is alpha-blended (Kn5Material alphaBlend without
    // alphaTested → eAlphaBlend) left out: glass the debug view cannot blend
    // would hide what is behind it.
    bool skipAlphaBlended = false;
    // A transform node's local matrix replaced by `rotation · local` — e.g.
    // CarAvatar::update turning STEER_HR (Rz(steer) · orgSteerMatrix).
    const std::map<std::string, core::mat44f>* preRotate = nullptr;
    // Only the meshes inside this node's subtree are emitted (the rest of the
    // tree is walked for its matrices only, `hidden` applying inside the
    // subtree) — to give a part of a model (a steering wheel, a cockpit) its
    // own draw.
    const std::string* only = nullptr;
};

// Appends `file`'s meshes, placed by `placement` (applied after the file's own
// root), to `out`.
void flattenKn5(const Kn5File& file, const core::mat44f& placement, FlatGeometry& out, FlattenStats& stats,
                const FlattenOptions& options = {});

// The world matrix of the first node with this name, or nullptr-like false.
bool findNodeWorld(const Kn5File& file, const std::string& name, core::mat44f& world);

} // namespace oac::model
