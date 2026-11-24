#include "car_lod_manager.h"

#include <cmath>
#include <cstdio>

namespace oac::app {

namespace {

// The name tables loadLod walks (the same std::wstring arrays as
// SuspensionAvatar's: wheelNames 0x141517cb0, susNames 0x141517d30,
// discNames): LF, RF, LR, RR.
const char* const kWheel[4] = {"WHEEL_LF", "WHEEL_RF", "WHEEL_LR", "WHEEL_RR"};
const char* const kSus[4] = {"SUSP_LF", "SUSP_RF", "SUSP_LR", "SUSP_RR"};
const char* const kDisc[4] = {"DISC_LF", "DISC_RF", "DISC_LR", "DISC_RR"};

void setActive(render::Node* n, bool a) {
    if (n) n->isActive = a;
}

} // namespace

void printMatrix(const core::mat44f& m) {
    std::printf("|%f %f %f %f|\n", static_cast<double>(m.M11), static_cast<double>(m.M21), static_cast<double>(m.M31),
                static_cast<double>(m.M41));
    std::printf("|%f %f %f %f|\n", static_cast<double>(m.M12), static_cast<double>(m.M22), static_cast<double>(m.M32),
                static_cast<double>(m.M42));
    std::printf("|%f %f %f %f|\n", static_cast<double>(m.M13), static_cast<double>(m.M23), static_cast<double>(m.M33),
                static_cast<double>(m.M43));
    std::printf("|%f %f %f %f|\n", static_cast<double>(m.M14), static_cast<double>(m.M24), static_cast<double>(m.M34),
                static_cast<double>(m.M44));
}

CarLodManager::CarLodManager(const config::Ini* ini) {
    if (!ini) {
        cockpitHRDistance = 2.0f;
        return;
    }
    // getFloat on a missing key: kept at 0 here (the original's stof of "").
    cockpitHRDistance = ini->getFloat("COCKPIT_HR", "DISTANCE_SWITCH").value_or(0.0f);
    if (cockpitHRDistance == 0.0f) cockpitHRDistance = 2.0f;
    driverHRDistance = 15.0f;
    if (ini->hasKey("DRIVER_HR", "DISTANCE_SWITCH"))
        driverHRDistance = ini->getFloat("DRIVER_HR", "DISTANCE_SWITCH").value_or(0.0f);
    for (int i = 0;; ++i) {
        const std::string sec = "LOD_" + std::to_string(i);
        if (!ini->hasSection(sec)) break;
        CarLodDef d;
        d.filename = ini->getString(sec, "FILE");
        // The record starts as {in 0, out 10000 (0x461c4000)}; IN and OUT
        // are read unconditionally — what getFloat gives for a missing key
        // is not established here, so the start values are kept then.
        d.in = ini->getFloat(sec, "IN").value_or(d.in);
        d.out = ini->getFloat(sec, "OUT").value_or(d.out);
        d.index = i;
        lods.push_back(std::move(d));
    }
}

void CarLodManager::loadLod(CarLodDef& def, std::unique_ptr<render::Node> model, render::Node& bodyTransform,
                            render::Node& steerTransform, core::mat44f& orgSteerMatrix, const std::string& path) {
    render::Node* m = model.get();
    def.nodes.push_back(m);
    bodyTransform.addChild(std::move(model));
    std::printf("INIT LOD:%d\n", def.index);
    for (int i = 0; i < 4; ++i) {
        if (render::Node* n = m->findChildByName(kWheel[i], true)) def.nodes.push_back(n);
        if (render::Node* n = m->findChildByName(kSus[i], true)) def.nodes.push_back(n);
        if (render::Node* n = m->findChildByName(kDisc[i], true)) def.nodes.push_back(n);
    }
    if (render::Node* n = m->findChildByName("REAR_AXLE", true)) def.nodes.push_back(n);
    // Move `n` under steerTransform (Node::addChild: removed from its parent
    // first).
    auto reparent = [&](render::Node* n) {
        if (n->parent) steerTransform.addChild(n->parent->removeChild(n));
    };
    if (def.index == 0) {
        if (render::Node* s = m->findChildByName("STEER_HR", true)) {
            const core::mat44f w = s->getWorldMatrix();
            steerTransform.matrix = w;
            orgSteerMatrix = w;
            printMatrix(orgSteerMatrix);
            s->matrix = core::mat44f{};
            def.nodes.push_back(s);
            reparent(s);
            def.steerHR = s;
        } else {
            std::printf("ERROR: CANNOT FIND STEER_HR IN FILE: %s\n", path.c_str());
        }
    }
    if (render::Node* s = m->findChildByName("STEER_LR", true)) {
        printMatrix(s->getWorldMatrix());
        s->matrix = core::mat44f{};
        def.nodes.push_back(s);
        reparent(s);
        def.steerLR = s;
    }
    def.cockpitHR = m->findChildByName("COCKPIT_HR", true);
    def.cockpitLR = m->findChildByName("COCKPIT_LR", true);
}

bool CarLodManager::updateLodVisibility(const core::vec3f& cam, float fov, const core::mat44f& body, bool trackMode) {
    // lodDistDivisor (0x141516e80, .data): 1.0; · 10.0f (0x41200000) in eTrack.
    const float divisor = trackMode ? 1.0f * 10.0f : 1.0f;
    const float dy = cam.y - body.M42;
    const float dx = cam.x - body.M41;
    const float dz = cam.z - body.M43;
    const float s = dy * dy + dx * dx + dz * dz;
    const float dist = s != 0.0f ? std::sqrt(s) : 0.0f;
    currentLod = -1;
    // (dist · fov · 0.016666668f (0x3c888889)) / divisor, left to right.
    const float d = (dist * fov * 0.0166666675f) / divisor;
    bool driverHR = false;
    for (CarLodDef& l : lods) {
        const bool on = !(d < l.in || l.out <= d);
        if (on) currentLod = l.index;
        for (render::Node* n : l.nodes) n->isActive = on;
        if (cockpitHRDistance <= d && d != cockpitHRDistance) {
            // Far: the LR cockpit (the HR hidden when both exist).
            if (l.cockpitHR && l.cockpitLR) setActive(l.cockpitHR, false);
            setActive(l.cockpitLR, true);
            if (l.steerHR && l.steerLR) {
                l.steerHR->isActive = false;
                l.steerLR->isActive = true;
            }
        } else {
            // Near: the HR cockpit (the LR hidden when both exist).
            setActive(l.cockpitHR, true);
            if (l.cockpitHR && l.cockpitLR) l.cockpitLR->isActive = false;
            else setActive(l.cockpitLR, true);
            if (l.steerHR && l.steerLR) {
                l.steerHR->isActive = true;
                l.steerLR->isActive = false;
            }
        }
        driverHR = d < driverHRDistance || d == driverHRDistance;
    }
    return driverHR;
}

} // namespace oac::app
