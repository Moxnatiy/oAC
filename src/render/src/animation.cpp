#include "render/animation.h"

#include "core/file.h"
#include "core/xm_quat.h"
#include "model/ksanim.h"
#include "render/frustum.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace oac::render {

namespace {

// COMISS-style clamps to [0, 1]: above 1 (ordered) → 1, not ≥ 0 (NaN
// included) → 0.
float clamp01(float v) {
    if (v > 1.0f) return 1.0f;
    if (!(v >= 0.0f)) return 0.0f;
    return v;
}

// One row of setScale: normalised when its length is neither 0 nor NaN
// (UCOMISS with 0: ZF on equal or unordered), the three components times
// 1/length (DIVSS of 1.0f 0x1414196f0).
void normaliseRow(float& x, float& y, float& z) {
    const float len = std::sqrt((x * x + y * y) + z * z);
    if (len == 0.0f || std::isnan(len)) return;
    const float inv = 1.0f / len;
    x = inv * x;
    y = y * inv;
    z = z * inv;
}

float negate(float v) { return std::bit_cast<float>(std::bit_cast<std::uint32_t>(v) ^ 0x80000000u); }

} // namespace

QuatPos quatPosFromMatrix(const core::mat44f& m) {
    QuatPos q;
    q.pos = {m.M41, m.M42, m.M43};
    q.scale = getScale(m);
    q.quat = core::xmQuaternionNormalize(core::xmQuaternionRotationMatrix(m));
    return q;
}

void setScale(core::mat44f& m, const core::vec3f& s) {
    // 0x140209210: the second row, the third (negated, normalised, scaled,
    // negated back), the first; each times its scale.
    normaliseRow(m.M21, m.M22, m.M23);
    m.M21 = m.M21 * s.y;
    m.M22 = m.M22 * s.y;
    m.M23 = m.M23 * s.y;
    float x = negate(m.M31), y = negate(m.M32), z = negate(m.M33);
    normaliseRow(x, y, z);
    m.M31 = negate(x * s.z);
    m.M32 = negate(y * s.z);
    m.M33 = negate(z * s.z);
    normaliseRow(m.M11, m.M12, m.M13);
    m.M11 = m.M11 * s.x;
    m.M12 = m.M12 * s.x;
    m.M13 = m.M13 * s.x;
}

core::mat44f lerp(const QuatPos& from, const QuatPos& to, float t) {
    core::mat44f m = core::xmMatrixRotationQuaternion(core::xmQuaternionSlerp(from.quat, to.quat, t));
    m.M41 = (to.pos.x - from.pos.x) * t + from.pos.x;
    m.M42 = (to.pos.y - from.pos.y) * t + from.pos.y;
    m.M43 = (to.pos.z - from.pos.z) * t + from.pos.z;
    const core::vec3f s{(to.scale.x - from.scale.x) * t + from.scale.x, (to.scale.y - from.scale.y) * t + from.scale.y,
                        (to.scale.z - from.scale.z) * t + from.scale.z};
    setScale(m, s);
    return m;
}

void Animation::load(const std::filesystem::path& root, const std::string& path) {
    std::printf("LOADING ANIMATION: %s\n", path.c_str());
    const auto bytes = core::readFile(root / path);
    if (!bytes) {
        // The stream failed: version keeps its preset 1, no set count read.
        std::printf("VERSION: %d\n", 1);
        return;
    }
    const model::KsAnimResult r = model::parseKsAnim(*bytes);
    std::uint32_t version = 1;
    if (bytes->size() >= 4) std::memcpy(&version, bytes->data(), 4);
    std::printf("VERSION: %d\n", static_cast<int>(version));
    if (!r.file) std::printf("ERROR: %s: %s\n", path.c_str(), r.error.c_str());
    if (!r.file) return;
    for (const model::KsAnimSet& s : r.file->sets) {
        AnimationSet a;
        a.targetName = s.targetName;
        if (!s.matrices.empty()) {
            a.frames.reserve(s.matrices.size());
            for (const core::mat44f& m : s.matrices) a.frames.push_back(quatPosFromMatrix(m));
        } else {
            a.frames.reserve(s.frames.size());
            for (const model::KsAnimQuatPos& f : s.frames) a.frames.push_back({f.quat, f.pos, f.scale});
        }
        // memcmp of each frame's 40 bytes against frame 0's.
        for (const QuatPos& f : a.frames) {
            if (std::memcmp(&f, a.frames.data(), sizeof(QuatPos)) != 0) {
                a.isAnimated = true;
                break;
            }
        }
        sets.push_back(std::move(a));
    }
}

AnimationPlayer::AnimationPlayer(const Animation& animation, Node* root, AnimationAddingMode mode) {
    for (const AnimationSet& s : animation.sets) {
        std::vector<Node*> found;
        root->findChildrenByName(s.targetName, found);
        for (Node* n : found) {
            if (!s.isAnimated && mode != AnimationAddingMode::eAllNodes) continue;
            AnimationPlayerSet p;
            p.target = n;
            p.frames = s.frames;
            sets.push_back(std::move(p));
        }
    }
}

void AnimationPlayer::setCurrentPos(float pos, bool force) {
    if (sets.empty()) return;
    const float p = clamp01(pos);
    // UCOMISS with currentPos: unordered counts as equal.
    const bool equal = p == currentPos || std::isnan(p) || std::isnan(currentPos);
    if (equal && !force) return;
    // The first set's frame count, through int (CVTDQ2PS).
    const std::size_t count = sets[0].frames.size();
    const int n = static_cast<int>(count);
    const float f = static_cast<float>(n) * p;
    int f0 = static_cast<int>(f); // CVTTSS2SI
    int f1 = f0 + 1;
    float blend = f - static_cast<float>(f0);
    if (blend > 1.0f) blend = 1.0f;
    else if (!(blend >= 0.0f)) blend = 0.0f;
    // (long long)f0 against count − 1, unsigned (JC 0x14020911e).
    if (!(static_cast<std::uint64_t>(static_cast<long long>(f0)) < static_cast<std::uint64_t>(count - 1))) {
        f0 = n - 1;
        f1 = n - 1;
        blend = 0.0f;
    }
    if (!(p > 0.0f)) {
        f0 = 0;
        f1 = 1;
        blend = 0.0f;
    }
    if (debug) std::printf("pp:%f f0:%d f1:%d blend:%f\n", static_cast<double>(p), f0, f1, static_cast<double>(blend));
    for (AnimationPlayerSet& s : sets) {
        if (!s.isActive) continue;
        // The original indexes each set's frames with set 0's f0 / f1 and
        // reads past a shorter set's end (and past a one-frame set's end at
        // p ≤ 0); ours clamps the index there — the bytes the original
        // reads are not reproducible.
        const int last = static_cast<int>(s.frames.size()) - 1;
        if (last < 0) continue;
        const QuatPos& a = s.frames[static_cast<std::size_t>(f0 < last ? f0 : last)];
        const QuatPos& b = s.frames[static_cast<std::size_t>(f1 < last ? f1 : last)];
        s.bakedMatrix = lerp(a, b, blend);
        if (s.target->getActive()) s.target->matrix = s.bakedMatrix;
    }
    currentPos = p;
}

AnimationPlayerSet* AnimationPlayer::getSetByNode(Node* node) {
    for (AnimationPlayerSet& s : sets)
        if (s.target == node) return s.isActive ? &s : nullptr;
    return nullptr;
}

void AnimationPlayer::activateNodes(Node* node) {
    for (AnimationPlayerSet& s : sets) s.isActive = false;
    for (AnimationPlayerSet& s : sets)
        if (s.target == node) s.isActive = true;
    for (const auto& c : node->nodes) activateNodesRec(c.get());
}

void AnimationPlayer::activateNodesRec(Node* node) {
    for (AnimationPlayerSet& s : sets)
        if (s.target == node) s.isActive = true;
    for (const auto& c : node->nodes) activateNodesRec(c.get());
}

} // namespace oac::render
