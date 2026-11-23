#pragma once

// KunosSim's animations (docs/functions/KunosSim.md, "Animations"):
// quatpos (acs.pdb 0x28), Animation (a .ksanim's sets, Animation::load
// 0x140207b30), AnimationPlayer (0x28: the sets bound to a node tree's
// nodes, setCurrentPos 0x140209040), mat44f::setScale (0x140209210).

#include "core/math.h"
#include "render/scene.h"

#include <filesystem>
#include <string>
#include <vector>

namespace oac::render {

// quatpos: XMFLOAT4 quat 0x0, vec3f pos 0x10, vec3f scale 0x1c.
struct QuatPos {
    core::vec4f quat;
    core::vec3f pos;
    core::vec3f scale;
};
static_assert(sizeof(QuatPos) == 0x28);

// quatpos(const mat44f&) (0x140207700): pos = the translation row, scale =
// mat44f::getScale, quat = XMQuaternionNormalize(XMQuaternionRotationMatrix
// (m)) on the matrix as it is.
QuatPos quatPosFromMatrix(const core::mat44f& m);

// quatpos::lerp(to, t) (0x140208d30): XMMatrixRotationQuaternion(
// XMQuaternionSlerpV(quat, to.quat, t)), the translation row (to.pos −
// pos)·t + pos, then setScale((to.scale − scale)·t + scale).
core::mat44f lerp(const QuatPos& from, const QuatPos& to, float t);

// mat44f::setScale(s) (0x140209210): each of the first three rows
// normalised (length² (x² + y²) + z²; kept as it is when the length is 0
// or NaN — UCOMISS's ZF) and times s.x, s.y, s.z; the third row goes
// through a negation and back (XORPS 0x1414197a0).
void setScale(core::mat44f& m, const core::vec3f& s);

// AnimationSet (0x40): targetName 0x0, frames 0x20, isAnimated 0x38.
struct AnimationSet {
    std::string targetName;
    std::vector<QuatPos> frames;
    bool isAnimated = false; // a frame's 40 bytes differ from frame 0's
};

// Animation (0x18): the sets.
struct Animation {
    std::vector<AnimationSet> sets;

    // Animation::load (0x140207b30): prints `LOADING ANIMATION: <path>` and
    // `VERSION: %d`; version < 2 frames are matrices through
    // quatPosFromMatrix. A missing file reads nothing (the original's
    // version stays 1, printed, and no set is added). A malformed file —
    // none in the install (ksanim_info --all) — keeps the sets read before
    // the error (the original's reads after a failure are not modelled).
    void load(const std::filesystem::path& root, const std::string& path);
};

enum class AnimationAddingMode { eAllNodes = 0, eOnlyAnimated = 1 };

// AnimationPlayerSet (0x68): target 0x0, frames 0x8, bakedMatrix 0x20
// (zeros until the first setCurrentPos), isActive 0x60.
struct AnimationPlayerSet {
    Node* target = nullptr;
    std::vector<QuatPos> frames;
    core::mat44f bakedMatrix = zeroMatrix();
    bool isActive = true;

    static core::mat44f zeroMatrix() {
        core::mat44f m;
        m.M11 = m.M22 = m.M33 = m.M44 = 0.0f;
        return m;
    }
};

class AnimationPlayer {
public:
    // The ctor (0x140208570): for each set, every node `root`'s
    // findChildrenByName finds; added when the set isAnimated or the mode
    // is eAllNodes.
    AnimationPlayer(const Animation& animation, Node* root, AnimationAddingMode mode);

    // setCurrentPos(pos, force) (0x140209040): see the notes.
    void setCurrentPos(float pos, bool force = false);
    float getCurrentPos() const { return currentPos; } // 0x140208cc0
    // getSetByNode (0x140208cd0): the set targeting `node`, null unless active.
    AnimationPlayerSet* getSetByNode(Node* node);
    // activateNodes (0x140208b80): every set inactive, then active for the
    // sets targeting `node` or a node under it (activateNodesRec 0x140208c30).
    void activateNodes(Node* node);

    std::vector<AnimationPlayerSet> sets; // 0x0
    float timeLength = 2.0f;              // 0x18
    bool debug = false;                   // 0x1c
    float loopPosition = 0.0f;            // 0x20
    float currentPos = -1.0f;             // 0x24

private:
    void activateNodesRec(Node* node);
};

} // namespace oac::render
