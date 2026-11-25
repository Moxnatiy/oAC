#include "track_avatar.h"

#include "core/math.h"
#include "replay/acr.h"

#include <cstdio>

namespace oac::app {

namespace {

// rand() · 3.0518509e-05f (0x1404a6860 / __real@38000100).
constexpr float kRandScale = 3.05185094e-05f;

// One component in [−r, r] (initDynamicObjects 0x1401c9f4d.., ksRandVec3f):
// ((float)rand() · k) · (r − (−r)) + (−r).
float randRange(float r, core::CrtRandom& rand) {
    const float lo = -r;
    const float x = static_cast<float>(rand.rand()) * kRandScale;
    return x * (r - lo) + lo;
}

} // namespace

core::vec3f ksRandVec3f(const core::vec3f& range, core::CrtRandom& rand) {
    const float z = randRange(range.z, rand);
    const float y = randRange(range.y, rand);
    const float x = randRange(range.x, rand);
    return {x, y, z};
}

TrackAvatar::TrackAvatar(std::filesystem::path root, std::string name, std::string cfg)
    : unixName(std::move(name)), config(std::move(cfg)), root_(std::move(root)) {}

std::optional<std::vector<physics::TrackModelDef>> TrackAvatar::modelDefs() const {
    return physics::trackModelDefs(root_, unixName, config);
}

void TrackAvatar::applyModelTransform(render::Node& child, const physics::TrackModelDef& d) {
    // 0.017453f (0x3c8ef998); the zero test on the scaled angles (COMISS
    // against 0 each, 0x1401c955a..).
    const core::vec3f rot{d.rotationDeg.x * 0.0174530004f, d.rotationDeg.y * 0.0174530004f, d.rotationDeg.z * 0.0174530004f};
    if (rot.x != 0.0f || rot.y != 0.0f || rot.z != 0.0f) {
        const core::mat44f euler = replay::fromEuler(rot, core::vec3f{});
        child.matrix = core::mulXM(euler, child.matrix);
    }
    child.matrix.M41 = d.position.x;
    child.matrix.M42 = d.position.y;
    child.matrix.M43 = d.position.z;
}

void TrackAvatar::drawDynamicObjects(core::CrtRandom& rand) {
    const auto ini = config::Ini::load((root_ / physics::trackModelsIni(unixName, config)).string());
    if (!ini) return;
    for (int n = 0;; ++n) {
        const std::string s = "DYNAMIC_OBJECT_" + std::to_string(n);
        if (!ini->hasSection(s)) break;
        const int probability = ini->getInt(s, "PROBABILITY").value_or(0);
        // ((float)rand() · k) · 100.0f (0x1404abb78) < (float)PROBABILITY
        // (COMISS / JNC: equal or greater skips).
        const float roll = static_cast<float>(rand.rand()) * kRandScale * 100.0f;
        if (!(roll < static_cast<float>(probability))) continue;
        // MULT {a, b}: count = (int)(((float)rand() · k) · ((b + 1.0f) − a) + a)
        // (CVTTSS2SI, 0x1401c9c1f).
        const auto mult = ini->getFloat2(s, "MULT").value_or(std::array<float, 2>{0.0f, 0.0f});
        const float a = mult[0];
        const float span = (mult[1] + 1.0f) - a;
        const int count = static_cast<int>(static_cast<float>(rand.rand()) * kRandScale * span + a);
        for (int k = 0; k < count; ++k) {
            DynamicTrackObject o;
            o.file = "content/tracks/" + unixName + "/" + ini->getString(s, "FILE");
            // KN5IO::load(FILE) comes here in the original; its node is
            // attached by loadDynamicObjects (no draw in between).
            if (ini->getString(s, "POS_MODE") == "RANDOM") {
                const core::vec3f centre = ini->getVector3(s, "RND_POS_CENTER").value_or(core::vec3f{});
                o.pos_range = ini->getVector3(s, "RND_POS_RANGE").value_or(core::vec3f{});
                // Drawn z, y, x; ((rnd + centre) for z and y, centre + rnd for
                // x — the same sum).
                const float z = randRange(o.pos_range.z, rand);
                const float y = randRange(o.pos_range.y, rand);
                const float x = randRange(o.pos_range.x, rand);
                o.pos = {centre.x + x, y + centre.y, z + centre.z};
            }
            if (ini->getString(s, "VEL_MODE") == "RANDOM") {
                const core::vec3f base = ini->getVector3(s, "RND_VEL_BASE").value_or(core::vec3f{});
                const core::vec3f range = ini->getVector3(s, "RND_VEL_RANGE").value_or(core::vec3f{});
                const float z = randRange(range.z, rand);
                const float y = randRange(range.y, rand);
                const float x = randRange(range.x, rand);
                o.vel = {base.x + x, y + base.y, z + base.z};
            }
            o.org_pos = o.pos;
            // Online (sim->client): pos += handshakeServerTimeS · vel — not
            // ported.
            dynamicObjects.push_back(std::move(o));
        }
    }
}

void TrackAvatar::updateDynamicObjects(float dt) {
    for (DynamicTrackObject& o : dynamicObjects) {
        o.pos.x = dt * o.vel.x + o.pos.x;
        o.pos.y = dt * o.vel.y + o.pos.y;
        o.pos.z = dt * o.vel.z + o.pos.z;
        if (o.node) {
            o.node->matrix.M41 = o.pos.x;
            o.node->matrix.M42 = o.pos.y;
            o.node->matrix.M43 = o.pos.z;
        }
    }
}

void TrackAvatar::readTrackData() {
    const std::filesystem::path data = root_ / getDataFolder() / "data";
    // data/data.ini: [POSITION] present → LATITUDE, LONGITUDE (getFloat,
    // widened to double), GMT (getInt), NORD_OFFSET; else the warning.
    const auto dataIni = config::Ini::load((data / "data.ini").string());
    if (dataIni && dataIni->hasSection("POSITION")) {
        trackLocation.latitude = static_cast<double>(dataIni->getFloat("POSITION", "LATITUDE").value_or(0.0f));
        trackLocation.longitude = static_cast<double>(dataIni->getFloat("POSITION", "LONGITUDE").value_or(0.0f));
        trackLocation.gmt = dataIni->getInt("POSITION", "GMT").value_or(0);
        trackLocation.nordOffset = static_cast<double>(dataIni->getFloat("POSITION", "NORD_OFFSET").value_or(0.0f));
    } else {
        std::printf("WARNING: TRACK :: NO POSITION DATA FOUND\n");
    }
    // data/sections.ini: [SECTION_n] from 0 while present — IN, OUT, TEXT.
    if (const auto sections = config::Ini::load((data / "sections.ini").string())) {
        for (int n = 0; sections->hasSection("SECTION_" + std::to_string(n)); ++n) {
            const std::string s = "SECTION_" + std::to_string(n);
            SectorDescription d;
            d.in = sections->getFloat(s, "IN").value_or(0.0f);
            d.out = sections->getFloat(s, "OUT").value_or(0.0f);
            d.text = sections->getString(s, "TEXT");
            sectorDescriptions.push_back(std::move(d));
        }
    }
}

void TrackAvatar::setTrackLength(float length) {
    infoLength = length;
    std::printf("TRACK LENGTH: %f\n", static_cast<double>(length));
}

std::string TrackAvatar::getSectorDescription(float npos) const {
    for (const SectorDescription& d : sectorDescriptions)
        if (d.in < npos && npos < d.out) return d.text;
    return "";
}

} // namespace oac::app
