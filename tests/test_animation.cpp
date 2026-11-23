// The .ksanim reader (model/ksanim.h), Animation::load, AnimationPlayer::
// setCurrentPos's frame choice and the identity cases of the DirectXMath
// ports, on synthetic files (docs/functions/KunosSim.md, "Animations").
// Bit-exactness against acs.exe is tools/frustum_oracle's job.

#include "check.h"
#include "core/xm_quat.h"
#include "model/ksanim.h"
#include "render/animation.h"

#include <cstring>
#include <filesystem>
#include <fstream>

using namespace oac;
namespace fs = std::filesystem;

namespace {

template <class T> void put(std::vector<std::uint8_t>& b, const T& v) {
    const auto* p = reinterpret_cast<const std::uint8_t*>(&v);
    b.insert(b.end(), p, p + sizeof(T));
}

core::mat44f translation(float x) {
    core::mat44f m;
    m.M41 = x;
    return m;
}

} // namespace

int main() {
    // Version 1: one set of three matrices (a translation moving in x), one
    // set of two identical frames.
    std::vector<std::uint8_t> v1;
    put(v1, std::uint32_t{1});
    put(v1, std::int32_t{2});
    put(v1, std::int32_t{4});
    v1.insert(v1.end(), {'D', 'O', 'O', 'R'});
    put(v1, std::int32_t{3});
    for (float x : {0.0f, 1.0f, 2.0f}) put(v1, translation(x));
    put(v1, std::int32_t{4});
    v1.insert(v1.end(), {'S', 'T', 'I', 'L'});
    put(v1, std::int32_t{2});
    put(v1, translation(5.0f));
    put(v1, translation(5.0f));
    const auto r1 = model::parseKsAnim(v1);
    CHECK(r1.file && r1.endOffset == v1.size() && r1.file->version == 1 && r1.file->sets.size() == 2);
    CHECK(r1.file->sets[0].targetName == "DOOR" && r1.file->sets[0].matrices.size() == 3);
    // Short by one byte: an error, and where it stopped.
    const auto rs = model::parseKsAnim(std::span(v1.data(), v1.size() - 1));
    CHECK(!rs.file && !rs.error.empty());

    // Version 2: quatpos frames read as they are.
    std::vector<std::uint8_t> v2;
    put(v2, std::uint32_t{2});
    put(v2, std::int32_t{1});
    put(v2, std::int32_t{1});
    v2.push_back('A');
    put(v2, std::int32_t{1});
    const model::KsAnimQuatPos qp{{0, 0, 0, 1}, {1, 2, 3}, {1, 1, 1}};
    put(v2, qp);
    const auto r2 = model::parseKsAnim(v2);
    CHECK(r2.file && r2.file->sets[0].frames.size() == 1 && r2.file->sets[0].frames[0].pos.y == 2.0f);

    // quatpos(identity-with-translation): the unit quaternion, scale 1.
    const render::QuatPos q = render::quatPosFromMatrix(translation(3.0f));
    CHECK(q.quat.x == 0.0f && q.quat.y == 0.0f && q.quat.z == 0.0f && q.quat.w == 1.0f);
    CHECK(q.pos.x == 3.0f && q.scale.x == 1.0f && q.scale.y == 1.0f && q.scale.z == 1.0f);
    // The slerp of two equal quaternions at t = 0 is the first exactly
    // (cos ≥ 1 − ε: the weights (1 − t, t)).
    const core::vec4f s = core::xmQuaternionSlerp(q.quat, q.quat, 0.0f);
    CHECK(s.x == 0.0f && s.w == 1.0f);
    const core::mat44f id = core::xmMatrixRotationQuaternion({0, 0, 0, 1});
    CHECK(id.M11 == 1.0f && id.M22 == 1.0f && id.M33 == 1.0f && id.M12 == 0.0f && id.M44 == 1.0f);
    // setScale keeps a zero row and scales a unit one.
    core::mat44f sm;
    sm.M21 = sm.M22 = sm.M23 = 0.0f;
    render::setScale(sm, {2.0f, 3.0f, 4.0f});
    CHECK(sm.M11 == 2.0f && sm.M21 == 0.0f && sm.M22 == 0.0f && sm.M33 == 4.0f);

    // Animation::load and the player on a tiny node tree.
    const fs::path root = fs::temp_directory_path() / "oac_test_animation";
    fs::create_directories(root);
    std::ofstream(root / "a.ksanim", std::ios::binary).write(reinterpret_cast<const char*>(v1.data()),
                                                               static_cast<std::streamsize>(v1.size()));
    render::Animation anim;
    anim.load(root, "a.ksanim");
    CHECK(anim.sets.size() == 2 && anim.sets[0].isAnimated && !anim.sets[1].isAnimated);
    render::Node body("BODY");
    auto doorNode = std::make_unique<render::Node>("DOOR");
    render::Node* door = doorNode.get();
    body.addChild(std::move(doorNode));
    body.addChild(std::make_unique<render::Node>("STIL"));
    render::AnimationPlayer only(anim, &body, render::AnimationAddingMode::eOnlyAnimated);
    render::AnimationPlayer all(anim, &body, render::AnimationAddingMode::eAllNodes);
    CHECK(only.sets.size() == 1 && all.sets.size() == 2 && only.currentPos == -1.0f);
    // pos 0: frame 0. pos 0.5: f = 1.5 → frames 1, 2, blend 0.5. pos 1:
    // the last frame (f0 ≥ n − 1).
    only.setCurrentPos(0.0f);
    CHECK(door->matrix.M41 == 0.0f && only.currentPos == 0.0f);
    only.setCurrentPos(0.5f);
    CHECK(door->matrix.M41 == 1.5f);
    only.setCurrentPos(1.5f);
    CHECK(door->matrix.M41 == 2.0f && only.currentPos == 1.0f);
    // The same position again changes nothing unless forced.
    door->matrix.M41 = 9.0f;
    only.setCurrentPos(1.0f);
    CHECK(door->matrix.M41 == 9.0f);
    only.setCurrentPos(1.0f, true);
    CHECK(door->matrix.M41 == 2.0f);
    // An inactive node keeps its matrix; the set's bakedMatrix still moves.
    door->setActive(false);
    door->matrix.M41 = 7.0f;
    only.setCurrentPos(0.0f);
    CHECK(door->matrix.M41 == 7.0f && only.sets[0].bakedMatrix.M41 == 0.0f);
    // A missing file: no sets.
    render::Animation none;
    none.load(root, "missing.ksanim");
    CHECK(none.sets.empty());
    fs::remove_all(root);
    return CHECK_RESULT();
}
