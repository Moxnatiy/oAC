// The controls' readers and the car cameras: INIReader::getHex as the
// keyboard provider reads controls.ini, CarAvatar::initCameraCar and
// CameraCarManager (docs/functions/ksPhysicsAC.md "The controls",
// ksACCamera.md "CameraCarManager"), on synthetic files.

#include "camera_car_manager.h"
#include "check.h"
#include "physics/keyboard_car_control.h"
#include "virtual_keys.h"

#include <cmath>

using namespace oac;

int main() {
    // getHex: "" (missing) → −1; "0x20 ; comment" → 0x20; "-1" → −1;
    // a value with no hex digits → the failed extraction's 0.
    {
        const auto ini = config::Ini::parse("[GEARUP]\nKEY=0x20 ; SPACE KEY\n[GEARDN]\nKEY=0xA2; LeftCtrl\n"
                                            "[KERS]\nKEY=-1\n[TCUP]\nKEY=\n[X]\nKEY=zz\n");
        CHECK(physics::iniGetHex(ini, "GEARUP", "KEY") == 0x20);
        CHECK(physics::iniGetHex(ini, "GEARDN", "KEY") == 0xa2);
        CHECK(physics::iniGetHex(ini, "KERS", "KEY") == -1);
        CHECK(physics::iniGetHex(ini, "TCUP", "KEY") == -1);
        CHECK(physics::iniGetHex(ini, "NOPE", "KEY") == -1);
        CHECK(physics::iniGetHex(ini, "X", "KEY") == 0);
    }
    // initCameraCar: CAMERA_0..2 (a gap ends the count), defaults for FOV
    // and EXPOSURE ≤ 0, the matrix rows side, up, −forward, position.
    {
        const auto ini = config::Ini::parse("[CAMERA_0]\nPOSITION=0,1,2\nFORWARD=0,0,2\nUP=0,3,0\nFOV=56\nEXPOSURE=35\n"
                                            "[CAMERA_1]\nPOSITION=1,1,1\nFORWARD=0,0,1\nUP=0,1,0\nFOV=0\nEXPOSURE=-1\n"
                                            "EXTERNAL_SOUND=0\n"
                                            "[CAMERA_3]\nPOSITION=9,9,9\nFORWARD=0,0,1\nUP=0,1,0\n");
        const auto cams = app::initCameraCar(ini);
        CHECK(cams.size() == 2);
        if (cams.size() == 2) {
            const auto& m = cams[0].matrix;
            // forward (0,0,1), up (0,1,0): side = forward × up = (−1, 0, 0).
            CHECK(m.M11 == -1.0f && m.M12 == 0.0f && m.M13 == 0.0f && m.M14 == 0.0f);
            CHECK(m.M21 == 0.0f && m.M22 == 1.0f && m.M23 == 0.0f);
            CHECK(m.M31 == -0.0f && m.M32 == -0.0f && m.M33 == -1.0f);
            CHECK(m.M41 == 0.0f && m.M42 == 1.0f && m.M43 == 2.0f && m.M44 == 1.0f);
            CHECK(cams[0].fov == 56.0f && cams[0].exposure == 35.0f && cams[0].externalSound);
            CHECK(cams[1].fov == 60.0f && cams[1].exposure == 40.0f && !cams[1].externalSound);
        }
        CHECK(app::initCameraCar(std::nullopt).empty());
        // At most 6.
        std::string many;
        for (int i = 0; i < 8; ++i) many += "[CAMERA_" + std::to_string(i) + "]\nPOSITION=0,0,0\nFORWARD=0,0,1\nUP=0,1,0\n";
        CHECK(app::initCameraCar(config::Ini::parse(many)).size() == 6);
    }
    // CameraCarManager: nextCamera wraps, setCurrentCamera ignores an
    // index out of range, update = definition · body.
    {
        std::vector<app::CameraCarDefinition> cams(3);
        for (int i = 0; i < 3; ++i) {
            cams[static_cast<std::size_t>(i)].matrix.M41 = static_cast<float>(i);
            cams[static_cast<std::size_t>(i)].fov = 50.0f + static_cast<float>(i);
        }
        app::CameraCarManager m;
        m.nextCamera(cams);
        m.nextCamera(cams);
        CHECK(m.currentCameraIndex == 2);
        m.nextCamera(cams);
        CHECK(m.currentCameraIndex == 0);
        m.setCurrentCamera(5, cams);
        CHECK(m.currentCameraIndex == 0);
        m.setCurrentCamera(1, cams);
        core::mat44f body;
        body.M41 = 10.0f;
        body.M42 = 20.0f;
        const auto out = m.update(cams, body, 0.16f, 0.55f);
        CHECK(out.has_value());
        if (out) {
            CHECK(out->matrix.M41 == 11.0f && out->matrix.M42 == 20.0f);
            CHECK(out->fov == 51.0f && out->minExposure == 0.16f && out->maxExposure == 0.55f);
            CHECK(out->splits[0] == 1.29999995f && out->splits[3] == 500.0f);
        }
        cams.resize(1);
        (void)m.update(cams, body, 0.0f, 1.0f);
        CHECK(m.currentCameraIndex == 0);
        CHECK(!m.update({}, body, 0.0f, 1.0f).has_value());
    }
    // The virtual keys of the user's controls.ini.
    {
        CHECK(app::scancodeFromVirtualKey(0x26) == SDL_SCANCODE_UP);
        CHECK(app::scancodeFromVirtualKey(0x28) == SDL_SCANCODE_DOWN);
        CHECK(app::scancodeFromVirtualKey(0x25) == SDL_SCANCODE_LEFT);
        CHECK(app::scancodeFromVirtualKey(0x27) == SDL_SCANCODE_RIGHT);
        CHECK(app::scancodeFromVirtualKey(0x20) == SDL_SCANCODE_SPACE);
        CHECK(app::scancodeFromVirtualKey(0xa2) == SDL_SCANCODE_LCTRL);
        CHECK(app::scancodeFromVirtualKey('L') == SDL_SCANCODE_L);
        CHECK(app::scancodeFromVirtualKey(0x75) == SDL_SCANCODE_F6);
        CHECK(app::scancodeFromVirtualKey(1) == SDL_SCANCODE_UNKNOWN);
    }
    return CHECK_RESULT();
}
