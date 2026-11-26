// The mirrors' CPU parts: Trigger::ignoreSubsequentTrue (0x14023b3a0) and
// keepSteady (0x14023b3c0) — VirtualMirrorRenderer's F11 —, and
// Node::getNodeChild<Mesh> (0x1400e5d50) — CarMirrorManager's search —, on a
// synthetic node tree. The render passes need a GPU: measured on frames
// (docs/functions/acs.md "The mirrors").

#include "car_mirror_manager.h"
#include "check.h"
#include "kscommon/trigger.h"

#include <memory>

using namespace oac;

int main() {
    // ignoreSubsequentTrue: true on the press only; a release re-arms it.
    ks::Trigger t;
    CHECK(!t.ignoreSubsequentTrue(false));
    CHECK(t.ignoreSubsequentTrue(true));
    CHECK(!t.ignoreSubsequentTrue(true));
    CHECK(!t.ignoreSubsequentTrue(true));
    CHECK(!t.ignoreSubsequentTrue(false));
    CHECK(t.ignoreSubsequentTrue(true));

    // keepSteady: the first true starts the accumulator; it then runs until
    // it reaches the limit, whatever v is.
    ks::Trigger k;
    k.accumulatorLimit = 0.25f;
    CHECK(!k.keepSteady(0.1f, false));
    CHECK(k.keepSteady(0.1f, true));  // accumulator 0.1
    CHECK(k.keepSteady(0.1f, false)); // 0.2
    CHECK(k.keepSteady(0.1f, false)); // 0.3 ≥ 0.25 → 0
    CHECK(k.accumulator == 0.0f);
    CHECK(!k.keepSteady(0.1f, false));

    // getNodeChild<Mesh>: the first child of that name that is a Mesh, depth
    // first; a plain Node of the name is passed over but searched.
    render::Node root("ROOT");
    auto a = std::make_unique<render::Node>("MIRROR"); // a Node, not a Mesh
    auto inner = std::make_unique<render::Mesh>("MIRROR");
    render::Mesh* innerPtr = inner.get();
    a->addChild(std::move(inner));
    root.addChild(std::move(a));
    auto later = std::make_unique<render::Mesh>("MIRROR");
    root.addChild(std::move(later));
    CHECK(app::getNodeChildMesh(root, "MIRROR", true) == innerPtr);
    CHECK(app::getNodeChildMesh(root, "MIRROR", false) == root.nodes[1].get());
    CHECK(app::getNodeChildMesh(root, "NONE", true) == nullptr);
    return CHECK_RESULT();
}
