// TrackAvatar (TrackAvatar.obj): the models ini rule for layouts
// (init3D 0x1401c8740), the dynamic objects' draws and motion
// (initDynamicObjects 0x1401c9840, updateDynamicObjects 0x1401ccb30), the
// sections (the ctor, getSectorDescription 0x1401c80c0) and the models'
// POSITION / ROTATION, on a synthetic content/tracks/<track> folder.

#include "check.h"
#include "track_avatar.h"

#include <filesystem>
#include <fstream>

using namespace oac;
namespace fs = std::filesystem;

int main() {
    const fs::path root = fs::temp_directory_path() / "oac_test_track_avatar";
    fs::remove_all(root);
    const fs::path track = root / "content/tracks/t";
    fs::create_directories(track / "lay/data");
    fs::create_directories(track / "data");
    std::ofstream(track / "models_lay.ini") << "[MODEL_0]\nFILE=a.kn5\nPOSITION=1,2,3\nROTATION=90,0,0\n"
                                               "[DYNAMIC_OBJECT_0]\nPROBABILITY=100\nMULT=2,2\nFILE=b.kn5\nPOS_MODE=RANDOM\n"
                                               "RND_POS_CENTER=10,20,30\nRND_POS_RANGE=1,2,3\nVEL_MODE=RANDOM\n"
                                               "RND_VEL_BASE=0,0,0\nRND_VEL_RANGE=2,0,2\n"
                                               "[DYNAMIC_OBJECT_1]\nPROBABILITY=0\nMULT=1,1\nFILE=c.kn5\n";
    std::ofstream(track / "lay/data/sections.ini") << "[SECTION_0]\nIN=0.1\nOUT=0.2\nTEXT=Curva 1\n[SECTION_1]\nIN=0.5\nOUT=0.6\nTEXT=Two\n";

    // The layout's paths.
    CHECK(physics::trackModelsIni("t", "lay") == "content/tracks/t/models_lay.ini");
    CHECK(physics::trackModelsIni("t", "") == "content/tracks/t/models.ini");
    CHECK(physics::trackDataFolder("t", "lay") == "content/tracks/t/lay");
    // Without models.ini and without a layout: the lone <track>.kn5; with a
    // layout and no models_<layout>.ini: the critical error.
    {
        app::TrackAvatar none(root, "t", "");
        const auto defs = none.modelDefs();
        CHECK(defs && defs->size() == 1 && (*defs)[0].file == "content/tracks/t/t.kn5");
        app::TrackAvatar missing(root, "t", "other");
        CHECK(!missing.modelDefs());
    }

    app::TrackAvatar a(root, "t", "lay");
    const auto defs = a.modelDefs();
    CHECK(defs && defs->size() == 1 && (*defs)[0].file == "content/tracks/t/a.kn5");
    CHECK((*defs)[0].position.y == 2.0f && (*defs)[0].rotationDeg.x == 90.0f);
    // POSITION into M41..M43; ROTATION 90° about the euler's x (createFromEuler's
    // Ry(−e.x)) turns the node's +z.
    render::Node n("n");
    app::TrackAvatar::applyModelTransform(n, (*defs)[0]);
    CHECK(n.matrix.M41 == 1.0f && n.matrix.M42 == 2.0f && n.matrix.M43 == 3.0f);
    CHECK(n.matrix.M11 < 1e-3f && n.matrix.M11 > -1e-3f);

    // The draws, against the C runtime's sequence by hand: object 0 rolls
    // (100 % ), draws its count (MULT 2..2 → 2), then per copy z, y, x of
    // the position and of the velocity; object 1 rolls and is skipped.
    core::CrtRandom rng, ref;
    a.drawDynamicObjects(rng);
    CHECK(a.dynamicObjects.size() == 2);
    const float k = 3.05185094e-05f;
    auto range = [&](float r) {
        const float lo = -r;
        return static_cast<float>(ref.rand()) * k * (r - lo) + lo;
    };
    ref.rand(); // the probability roll
    ref.rand(); // the count
    for (int c = 0; c < 2; ++c) {
        const float pz = range(3.0f), py = range(2.0f), px = range(1.0f);
        const float vz = range(2.0f), vy = range(0.0f), vx = range(2.0f);
        const app::DynamicTrackObject& o = a.dynamicObjects[static_cast<std::size_t>(c)];
        CHECK(o.pos.x == 10.0f + px && o.pos.y == py + 20.0f && o.pos.z == pz + 30.0f);
        CHECK(o.vel.x == 0.0f + vx && o.vel.y == vy + 0.0f && o.vel.z == vz + 0.0f);
        CHECK(o.org_pos.x == o.pos.x && o.file == "content/tracks/t/b.kn5");
    }
    ref.rand(); // object 1's roll
    CHECK(rng.seed() == ref.seed());

    // The motion: pos = dt · vel + pos, into the node's translation.
    render::Node obj("obj");
    a.dynamicObjects[0].node = &obj;
    const core::vec3f p0 = a.dynamicObjects[0].pos, v0 = a.dynamicObjects[0].vel;
    a.updateDynamicObjects(0.5f);
    CHECK(obj.matrix.M41 == 0.5f * v0.x + p0.x && obj.matrix.M43 == 0.5f * v0.z + p0.z);

    // The sections: the layout's data folder, strict bounds.
    a.readTrackData();
    CHECK(a.sectorDescriptions.size() == 2);
    CHECK(a.getSectorDescription(0.15f) == "Curva 1");
    CHECK(a.getSectorDescription(0.1f).empty());
    CHECK(a.getSectorDescription(0.55f) == "Two");
    CHECK(a.getSectorDescription(0.9f).empty());

    // ksRandVec3f: z, y, x.
    core::CrtRandom r1, r2;
    const core::vec3f v = app::ksRandVec3f({1.0f, 2.0f, 3.0f}, r1);
    const float z = static_cast<float>(r2.rand()) * k * (3.0f - -3.0f) + -3.0f;
    r2.rand();
    const float x = static_cast<float>(r2.rand()) * k * (1.0f - -1.0f) + -1.0f;
    CHECK(v.z == z && v.x == x);

    fs::remove_all(root);
    return CHECK_RESULT();
}
