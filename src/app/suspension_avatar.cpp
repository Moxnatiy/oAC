#include "suspension_avatar.h"

#include "physics/car.h"

#include <cmath>
#include <cstdio>
#include <memory>

namespace oac::app {

namespace {

// The name tables (`wheelNames`, `susNames`, `discNames` — std::wstring
// arrays filled by their dynamic initializers from the literals at
// 0x1404b6ce8.., 0x1404c0dd8.., 0x1404ad478..): LF, RF, LR, RR.
const char* const kWheelNames[4] = {"WHEEL_LF", "WHEEL_RF", "WHEEL_LR", "WHEEL_RR"};
const char* const kSusNames[4] = {"SUSP_LF", "SUSP_RF", "SUSP_LR", "SUSP_RR"};
const char* const kDiscNames[4] = {"DISC_LF", "DISC_RF", "DISC_LR", "DISC_RR"};

render::Node* newChild(render::Node& parent, const char* name) {
    auto n = std::make_unique<render::Node>(name);
    render::Node* out = n.get();
    parent.addChild(std::move(n)); // vtable +8
    return out;
}

// Node::addChild (0x14020dd80): a child with a parent is first removed
// from it (vtable +0x20), then pushed back and its parent set.
void moveUnder(render::Node& parent, render::Node& child) {
    if (child.parent != nullptr) parent.addChild(child.parent->removeChild(&child));
}

// The node's matrix: identity with the translation (x, 0, 0) — the stores
// at +0x8..+0x44 (0x3f800000 on the diagonal), then +0x38 = x, +0x3c,
// +0x40 = 0.
void setOffset(render::Node& n, float x) {
    n.matrix = core::mat44f{};
    n.matrix.M41 = x;
    n.matrix.M42 = 0.0f;
    n.matrix.M43 = 0.0f;
}

} // namespace

float getNodeRadius(const render::Node& node, float r) {
    if (const auto* mesh = dynamic_cast<const render::Mesh*>(&node)) {
        float m = 0.0f;
        for (const auto& v : mesh->vertices) {
            const float y = std::fabs(v.pos[1]); // +4 of each 0x2c vertex
            if (m < y) m = y;
        }
        if (!(m <= r)) r = m;
    }
    for (const auto& c : node.nodes) r = getNodeRadius(*c, r);
    return r;
}

SuspensionAvatar::SuspensionAvatar(render::Node& carNode) : carNode_(carNode) {
    for (int i = 0; i < 4; ++i) {
        wheelTransforms_[i] = newChild(carNode_, "WHEEL_TR");
        susTransforms_[i] = newChild(carNode_, "SUS_TRANSFORM");
        discTransforms_[i] = newChild(carNode_, "DISC_TRANSFORM");
    }
}

void SuspensionAvatar::addModel(render::Node& model, const config::Ini* ini) {
    // getFloat: a missing key (or file) is 0.
    auto offset = [&](const char* key) {
        return ini ? ini->getFloat("GRAPHICS_OFFSETS", key).value_or(0.0f) : 0.0f;
    };
    for (int i = 0; i < 4; ++i) {
        if (render::Node* n = model.findChildByName(kWheelNames[i], true)) {
            setOffset(*n, offset(kWheelNames[i]));
            moveUnder(*wheelTransforms_[i], *n);
        }
        if (render::Node* n = model.findChildByName(kSusNames[i], true)) {
            setOffset(*n, offset(kSusNames[i]));
            moveUnder(*susTransforms_[i], *n);
        }
        if (render::Node* n = model.findChildByName(kDiscNames[i], true)) {
            setOffset(*n, offset(kWheelNames[i])); // the wheel's key (0x1401b35b4)
            moveUnder(*discTransforms_[i], *n);
        }
    }
    if (render::Node* axle = model.findChildByName("REAR_AXLE", true)) {
        if (rearAxle_ == nullptr) rearAxle_ = newChild(carNode_, "REAR_AXLE_TRANSFORM");
        axle->matrix = core::mat44f{};
        moveUnder(*rearAxle_, *axle);
    }
    if (!isGraphicsRadiusInitialized_) {
        graphicsRadius_[0] = getNodeRadius(*wheelTransforms_[0], 0.0f);
        graphicsRadius_[1] = getNodeRadius(*wheelTransforms_[2], 0.0f);
        std::printf("GRAPHICS RADIUS: %f %f\n", static_cast<double>(graphicsRadius_[0]),
                    static_cast<double>(graphicsRadius_[1]));
        isGraphicsRadiusInitialized_ = true;
    }
}

void SuspensionAvatar::update(const physics::Car& car) {
    for (int i = 0; i < 4; ++i) {
        const core::mat44f tyre = car.physicsStateTyreMatrix(i);
        if (wheelTransforms_[i]) wheelTransforms_[i]->matrix = tyre;
        if (susTransforms_[i]) susTransforms_[i]->matrix = car.physicsStateSuspensionMatrix(i);
        if (discTransforms_[i]) discTransforms_[i]->matrix = tyre;
    }
    if (rearAxle_ != nullptr) {
        const core::mat44f s2 = car.physicsStateSuspensionMatrix(2);
        const core::mat44f s3 = car.physicsStateSuspensionMatrix(3);
        rearAxle_->matrix = s2;
        rearAxle_->matrix.M41 = (s2.M41 + s3.M41) * 0.5f; // 0.5 (__real_3f000000)
        rearAxle_->matrix.M42 = (s2.M42 + s3.M42) * 0.5f;
        rearAxle_->matrix.M43 = (s2.M43 + s3.M43) * 0.5f;
    }
}

} // namespace oac::app
