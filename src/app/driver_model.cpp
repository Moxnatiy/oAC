#include "driver_model.h"

#include "core/crt.h"
#include "core/file.h"
#include "core/transform.h"
#include "model/knh.h"

#include <cmath>
#include <cstdio>
#include <system_error>

namespace oac::app {

namespace {

bool fileExists(const std::filesystem::path& p) {
    std::error_code ec;
    return std::filesystem::is_regular_file(p, ec);
}

bool folderExists(const std::filesystem::path& p) {
    std::error_code ec;
    return std::filesystem::is_directory(p, ec);
}

// The game's paths use `\` inside the ini values; the install is read with `/`.
std::string slashes(std::string s) {
    for (char& c : s)
        if (c == '\\') c = '/';
    return s;
}

// DriverModel::loadDriverSkin (0x1400fb260)(io, ini, section, key): when the
// key exists, folder = "content/texture/driver_" + key + value (the value
// starts with `\`: driver_SUIT\sparco\white); added when it exists; then,
// whether or not it did, from its last `\` the prefix + "_nm"
// (driver_SUIT\sparco\_nm), added when it exists.
void loadDriverSkin(const std::filesystem::path& root, const config::Ini& ini, const std::string& section,
                    const std::string& key, std::vector<std::string>& out) {
    if (!ini.hasKey(section, key)) return;
    const std::string folder = "content/texture/driver_" + key + ini.getString(section, key);
    if (folderExists(root / slashes(folder))) out.push_back(slashes(folder));
    const auto slash = folder.rfind('\\');
    if (slash == std::string::npos) return;
    const std::string nm = folder.substr(0, slash + 1) + "_nm";
    if (folderExists(root / slashes(nm))) out.push_back(slashes(nm));
}

} // namespace

std::vector<std::string> driverSkinFolders(const DriverModelFiles& f) {
    // The section is driver3d.ini [MODEL] NAME. Car 0: Documents' cfg/
    // driverskin.ini when it exists and has that section — SUIT, GLOVES,
    // HELMET. Otherwise content/cars/<car>/skins/<skin>/skin.ini (openINI)
    // with that section — the same three. Neither: the car skin's folder
    // itself.
    std::vector<std::string> out;
    if (!f.driver3d) return out;
    const std::string section = f.driver3d->getString("MODEL", "NAME");
    bool done = false;
    if (f.car0) {
        if (const auto ds = config::Ini::load((f.documents / "cfg" / "driverskin.ini").string()); ds && ds->hasSection(section)) {
            for (const char* k : {"SUIT", "GLOVES", "HELMET"}) loadDriverSkin(f.root, *ds, section, k, out);
            done = true;
        }
    }
    const std::string skinDir = "content/cars/" + f.unixName + "/skins/" + f.skin;
    if (!done) {
        if (const auto si = config::Ini::load((f.root / skinDir / "skin.ini").string()); si && si->hasSection(section)) {
            for (const char* k : {"SUIT", "GLOVES", "HELMET"}) loadDriverSkin(f.root, *si, section, k, out);
            done = true;
        }
    }
    if (!done) out.push_back(skinDir);
    return out;
}

std::optional<std::string> DriverModel::modelPath(const DriverModelFiles& f, bool isHR) {
    // The ctor: content/cars/<car>/driver_base_pos.knh must exist (else the
    // older driver system — not ported); [MODEL] NAME → content/driver/
    // <NAME>.kn5 for the HR driver, <NAME>_B.kn5 for the LR one (log.txt:
    // driver_no_HANS.kn5 first — initDriver's HR — then driver_no_HANS_B.kn5).
    if (!f.driver3d) return std::nullopt;
    if (!fileExists(f.root / "content" / "cars" / f.unixName / "driver_base_pos.knh")) return std::nullopt;
    const std::string name = f.driver3d->getString("MODEL", "NAME");
    return "content/driver/" + name + (isHR ? "" : "_B") + ".kn5";
}

DriverModel::DriverModel(const DriverModelFiles& f, bool hr, std::unique_ptr<render::Node> root, render::Node& bodyTransform)
    : isHR(hr) {
    driverRoot = root.get();
    // drivetrain.ini [GEARBOX] CHANGE_DN_TIME (ms) · 0.001f (0x3a83126f).
    if (f.drivetrain) {
        if (const auto v = f.drivetrain->getFloat("GEARBOX", "CHANGE_DN_TIME"))
            gearChangeTimer = static_cast<double>(*v * 0.00100000005f);
    }
    const config::Ini* ini = f.driver3d;
    if (ini) {
        if (ini->hasKey("HEADER", "VERSION"))
            driverIniVersion = static_cast<unsigned short>(ini->getInt("HEADER", "VERSION").value_or(1));
        shiftHandsInverted = 0 < ini->getInt("SHIFT_ANIMATION", "INVERT_SHIFTING_HANDS").value_or(0);
        if (ini->hasSection("HEAD_ANIMATION")) {
            headAnimationMult = ini->getFloat("HEAD_ANIMATION", "SPEED").value_or(headAnimationMult);
            // MAX_DEGREES · 0.017453f (0x3c8ef998).
            headMaxRAD = ini->getFloat("HEAD_ANIMATION", "MAX_DEGREES").value_or(0.0f) * 0.0174530004f;
        }
    }
    // "USING DEFAULT DRIVER SYSTEM" (driver_base_pos.knh exists — the
    // caller checked it with modelPath), the per-skin texture folders
    // (loadDriverSkin, content/texture/driver_*: not ported — the driver
    // keeps its kn5's textures), the model compiled, then the .knh.
    const std::filesystem::path knh = f.root / "content" / "cars" / f.unixName / "driver_base_pos.knh";
    if (const auto bytes = core::readFile(knh)) {
        const model::KnhResult r = model::parseKnh(*bytes);
        if (r.file) {
            // loadDriverBasePos (0x1400fb0a0): each name looked up from the
            // root (findChildByName(name, 1)), its matrix overwritten.
            for (const model::KnhEntry& e : r.file->entries) {
                if (render::Node* n = driverRoot->findChildByName(model::knhTargetName(e.name, isHR), true)) n->matrix = e.matrix;
            }
        } else {
            std::printf("ERROR: %s: %s\n", knh.string().c_str(), r.error.c_str());
        }
    }
    // content/cars/<car>/animations/steer.ksanim (hard-coded) over the
    // driver's root, eAllNodes; [STEER_ANIMATION] LOCK → animationLock.
    const std::string steerPath = "content/cars/" + f.unixName + "/animations/steer.ksanim";
    if (fileExists(f.root / steerPath)) {
        steerAnimation = std::make_unique<render::Animation>();
        steerAnimation->load(f.root, steerPath);
        steerPlayer = std::make_unique<render::AnimationPlayer>(*steerAnimation, driverRoot, render::AnimationAddingMode::eAllNodes);
        if (ini) animationLock = ini->getFloat("STEER_ANIMATION", "LOCK").value_or(0.0f);
    }
    // The shift animations (shift.ksanim, or the shift_up / shift_dw pair
    // with the FINGERS nodes) and the [SHIFT_ANIMATION] timings: not
    // ported (animateHShifter / animatePaddles are not read).
    if (ini) preLoadRPM = ini->getInt("SHIFT_ANIMATION", "PRELOAD_RPM").value_or(0);
    // DRIVER:RIG_Nek → neckNode; its matrix is the rest pose (nextRestMatrix).
    neckNode = driverRoot->findChildByName("DRIVER:RIG_Nek", true);
    if (neckNode) nextRestMatrix = neckNode->matrix;
    if (ini) {
        // [HIDE_OBJECT_0..] NAME until the first missing section; the
        // whole subtree of each into headHideNodes.
        for (int i = 0;; ++i) {
            const std::string sec = "HIDE_OBJECT_" + std::to_string(i);
            if (!ini->hasSection(sec)) break;
            if (render::Node* n = driverRoot->findChildByName(ini->getString(sec, "NAME"), true)) addNodeHierarchyToHeadHide(n);
        }
        // [HEAD_MOVEMENT]: FILTER / 0.016666668f (0x3c888889,
        // filterToLerpDeltaK), PITCH_MAX_DEG, YAW_MAX_DEG, ROLL_MAX_DEG,
        // MAX_G; without the section the default filter is divided too.
        if (ini->hasSection("HEAD_MOVEMENT")) {
            headMovement.filter = ini->getFloat("HEAD_MOVEMENT", "FILTER").value_or(0.0f) / 0.0166666675f;
            headMovement.pitchMaxDeg = ini->getFloat("HEAD_MOVEMENT", "PITCH_MAX_DEG").value_or(0.0f);
            headMovement.yawMaxDeg = ini->getFloat("HEAD_MOVEMENT", "YAW_MAX_DEG").value_or(0.0f);
            headMovement.rollMaxDeg = ini->getFloat("HEAD_MOVEMENT", "ROLL_MAX_DEG").value_or(0.0f);
            headMovement.maxG = ini->getFloat("HEAD_MOVEMENT", "MAX_G").value_or(0.0f);
        } else {
            headMovement.filter = headMovement.filter / 0.0166666675f;
        }
    } else {
        headMovement.filter = headMovement.filter / 0.0166666675f;
    }
    // A version-1 ini's degrees · 0.66666669f (0x3f2aaaab).
    if (driverIniVersion < 2) {
        headMovement.pitchMaxDeg = headMovement.pitchMaxDeg * 0.666666687f;
        headMovement.yawMaxDeg = headMovement.yawMaxDeg * 0.666666687f;
        headMovement.rollMaxDeg = headMovement.rollMaxDeg * 0.666666687f;
    }
    // The console's hideHead and head* variables: not ported.
    // system/cfg/assetto_corsa.ini [DRIVER] HIDE (or Sim::isVrRoom — false
    // here): the root inactive; forceHidden read back from it.
    if (f.acIni && f.acIni->hasSection("DRIVER")) {
        const bool hide = f.acIni->getInt("DRIVER", "HIDE").value_or(0) != 0;
        driverRoot->isActive = !hide;
        forceHidden = !driverRoot->isActive;
    }
    // CarAvatar::initDriver: under bodyTransform (Node::addChild).
    bodyTransform.addChild(std::move(root));
}

void DriverModel::addNodeHierarchyToHeadHide(render::Node* n) {
    // addNodeHierarchyToHeadHide (0x1400fa790): an RTTI cast to Renderable.
    if (auto* r = dynamic_cast<render::Renderable*>(n)) headHideNodes.push_back(r);
    for (auto& c : n->nodes) addNodeHierarchyToHeadHide(c.get());
}

void DriverModel::update(float dt, float graphicSteerDeg, const core::mat44f& carWorld, const core::mat44f& cameraWorld,
                         bool onBoard, const core::vec3f& accG) {
    // dt' = dt (a replay's timeMult not ported); 0 when animations are off.
    const float dtScaled = animationEnabled ? dt : 0.0f;
    // Beyond 200 m (dy² + dx² + dz² > 40000 (0x471c4000)) nothing more.
    const float dy = carWorld.M42 - cameraWorld.M42;
    const float dx = carWorld.M41 - cameraWorld.M41;
    const float dz = carWorld.M43 - cameraWorld.M43;
    if (40000.0f < dy * dy + dx * dx + dz * dz) return;
    if (steerPlayer) {
        if (!lockAnimation) {
            // x = deg · (−1.0f / animationLock); outside [−1, 1] fmodf(x, 1);
            // (x + 1) · 0.5f.
            float x = graphicSteerDeg * (-1.0f / animationLock);
            if (x < -1.0f || 1.0f < x) x = std::fmod(x, 1.0f);
            steerPlayer->setCurrentPos((x + 1.0f) * 0.5f, false);
        } else if (steerPlayer->getCurrentPos() != 0.0f) {
            steerPlayer->setCurrentPos(0.5f, false);
        }
    }
    // The gear changes and the shift animations: not ported.
    // The head's meshes visible unless the camera is on board (0 with
    // debugHideHeadMode) — Renderable::isVisible (+0xe1). The pro view:
    // not ported.
    const bool visible = debugHideHeadMode ? false : !onBoard;
    for (render::Renderable* r : headHideNodes) r->isVisible = visible;
    if (neckNode && !lockAnimation) updateHeadMovement(dt, dtScaled, accG);
}

void DriverModel::updateHeadMovement(float dt, float dtScaled, const core::vec3f& accG) {
    // (Read from the disassembly, 0x1400fb9a0..0x1400fbd33.) k = filter ·
    // dt: above 1 (or NaN) 1, below 0 0; localAcc += (accG − localAcc) · k.
    const float kf = headMovement.filter * dt;
    const float k = (kf <= 1.0f) ? (kf < 0.0f ? 0.0f : kf) : 1.0f;
    localAcc.x = (accG.x - localAcc.x) * k + localAcc.x;
    localAcc.y = (accG.y - localAcc.y) * k + localAcc.y;
    localAcc.z = (accG.z - localAcc.z) * k + localAcc.z;
    // c = clamp(a, −maxG (XOR −0.0), maxG): above maxG (or NaN) maxG;
    // inv = 1.0f / maxG (the one DIVSS, 0x1400fbad5); angle = ((inv · c) ·
    // maxDeg) · 0.017453f (0x3c8ef998), the products left to right.
    const float maxG = headMovement.maxG;
    auto clampG = [maxG](float a) { return (a <= maxG) ? (a < -maxG ? -maxG : a) : maxG; };
    const float inv = 1.0f / maxG;
    const float sx = inv * clampG(localAcc.x);
    const float sz = inv * clampG(localAcc.z);
    const core::mat44f roll = core::createFromAxisAngle({0.0f, 0.0f, 1.0f}, sx * headMovement.rollMaxDeg * 0.0174530004f);
    const core::mat44f pitch = core::createFromAxisAngle({1.0f, 0.0f, 0.0f}, sz * headMovement.pitchMaxDeg * 0.0174530004f);
    const core::mat44f yaw = core::createFromAxisAngle({0.0f, 1.0f, 0.0f}, sx * headMovement.yawMaxDeg * 0.0174530004f);
    // headAnimationTime towards 0 by headAnimationMult · dt': |t| ≤ step → 0,
    // else t − sign(t) · step (sign: t ≤ 0 → (0 ≤ t → 0, else −1), else 1).
    const float step = headAnimationMult * dtScaled;
    const float t = headAnimationTime;
    if (std::fabs(t) <= step) {
        headAnimationTime = 0.0f;
    } else {
        const float sign = t <= 0.0f ? (0.0f <= t ? 0.0f : -1.0f) : 1.0f;
        headAnimationTime = t - sign * step;
    }
    const core::mat44f headAnim = core::createFromAxisAngle({0.0f, 1.0f, 0.0f}, headAnimationTime);
    // XMMatrixMultiply four times (0x1400fbc68, …cb5, …cea, …d33), each M1
    // the previous result: ((roll · pitch) · yaw) · headAnim, then ·
    // nextRestMatrix — each written to the neck as it comes (the last stays).
    neckNode->matrix = core::mulXM(core::mulXM(core::mulXM(core::mulXM(roll, pitch), yaw), headAnim), nextRestMatrix);
}

core::vec3f DriverModel::getEyesPosition() const {
    if (!neckNode) return {};
    return neckNode->localToWorld({0.0f, 0.129999995f, 0.140000001f});
}

} // namespace oac::app
