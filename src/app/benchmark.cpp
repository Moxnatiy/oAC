#include "benchmark.h"

#include "config/ini.h"
#include "vfs/car_data.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

namespace oac::app {

std::optional<BenchmarkView> loadBenchmarkView(const std::filesystem::path& root, const std::filesystem::path& acr,
                                               int frame, const std::filesystem::path& onboardIni,
                                               const std::set<std::int32_t>& dlcKeys, std::string* error) {
    std::ifstream file(acr, std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(file), {}};
    auto parsed = replay::parseAcr(bytes);
    if (!parsed.replay) {
        *error = acr.string() + ": " + parsed.error;
        return std::nullopt;
    }
    BenchmarkView v{std::move(*parsed.replay), {}};
    if (v.replay.cars.empty() || frame < 0 || static_cast<std::size_t>(frame) >= v.replay.cars[0].frames.size()) {
        *error = "no such car 0 frame";
        return std::nullopt;
    }
    const replay::Car& car = v.replay.cars[0];
    // Sim::getFocusedCarIndex: car 0 is assumed focused — which car the
    // benchmark focuses is not read (the original's screenshot names
    // mercedes_sls_gt3, car 0's model).
    const auto data = vfs::CarData::open(root / "content" / "cars" / car.model, dlcKeys);
    const auto bytesIni = data.read("car.ini");
    if (!bytesIni) {
        *error = "no car.ini for " + car.model;
        return std::nullopt;
    }
    const config::Ini carIni = config::Ini::parse(std::string(bytesIni->begin(), bytesIni->end()), "car.ini");
    const config::Ini* ini = &carIni;
    if (ini->getFloat("BASIC", "GRAPHICS_PITCH_ROTATION").value_or(0.0f) != 0.0f) {
        *error = "GRAPHICS_PITCH_ROTATION is not ported";
        return std::nullopt;
    }
    gfx::OnBoardInputs in;
    // The replay's pose (ReplayRecorder::getPhysicsState 0x14015d850):
    // createFromEuler of the frame's worldOrientation / worldTranslation; the
    // blend between frames and createFromEulerSafe's clamp are not ported.
    const replay::ReplayFrameV15& f = car.frames[static_cast<std::size_t>(frame)];
    const core::vec3f e{replay::halfToFloat(f.worldOrientation[0]), replay::halfToFloat(f.worldOrientation[1]),
                        replay::halfToFloat(f.worldOrientation[2])};
    const core::mat44f world = replay::fromEuler(e, f.worldTranslation);
    in.bodyMatrix = gfx::makeBodyMatrix(world, ini->getVector3("BASIC", "GRAPHICS_OFFSET").value_or(core::vec3f{}));
    in.driverEyesPosition = ini->getVector3("GRAPHICS", "DRIVEREYES").value_or(core::vec3f{});
    // ON_BOARD_PITCH_ANGLE in degrees · 0.017453292 (0x3c8ef998). The
    // user's cfg/cars/<car>/view.ini can override it and DRIVEREYES — absent
    // in the measured bottle.
    in.pitchRad = ini->getFloat("GRAPHICS", "ON_BOARD_PITCH_ANGLE").value_or(0.0f) * 0.017453292f;
    if (!onboardIni.empty()) {
        if (const auto ob = config::Ini::load(onboardIni.string())) {
            const float fov = ob->getFloat("MODE", "FOV").value_or(0.0f);
            in.fov = fov == 0.0f ? 54.0f : fov;
            in.worldAligned = ob->getInt("MODE", "IS_WORLD_ALIGNED").value_or(0) != 0;
        }
    }
    v.camera = gfx::onBoardCamera(in);
    std::printf("benchmark: car 0 %s frame %d, eyes at %.3f %.3f %.3f, fov %.1f, pitch %.4f rad\n", car.model.c_str(), frame,
                v.camera.matrix.M41, v.camera.matrix.M42, v.camera.matrix.M43, in.fov, in.pitchRad);
    return v;
}

} // namespace oac::app
