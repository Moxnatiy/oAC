// CameraMouseControlBase (src/render) and CameraMouseControl (src/app) on
// synthetic keys and cursor positions: the ctor's speeds, the keys' moves
// and their modifiers, the mouse look's first press, the listener velocity.

#include "check.h"

#include "camera_mouse_control.h"
#include "ksgame/game.h"
#include "render/camera_mouse_control_base.h"

#include <cmath>
#include <set>

using namespace oac;

namespace {
std::set<int> g_down;
std::int32_t g_cursor[2] = {0, 0};

void wire(render::CameraMouseControlBase& b) {
    b.getAsyncKeyState = [](int vk) { return g_down.count(vk) != 0; };
    b.getCursorPos = [](std::int32_t& x, std::int32_t& y) {
        x = g_cursor[0];
        y = g_cursor[1];
    };
}

render::Camera identityCamera() {
    render::Camera c;
    c.fov = 60.0f;
    c.matrix = core::mat44f{};
    return c;
}
} // namespace

int main() {
    // The ctor's constants (0x14020fc20).
    {
        render::Camera cam = identityCamera();
        render::CameraMouseControlBase b(&cam);
        CHECK(b.MOVE_SPEED == 5.0f && b.moveSpeed == 5.0f);
        CHECK(b.moveSpeedShift == 0.0500000007f && b.moveSpeedCtrl == 50.0f);
        CHECK(b.mouseRotationSpeed == 0.00999999978f);
        CHECK(!b.isVertialStrafeActive && b.useRightButtonForMouseLook && !b.lastMouseDown);
        CHECK(b.getCamera() == &cam);
    }
    // stepKeyboard: Up moves along −row 3, Shift scales by 0.05; Right
    // along row 1; PgUp only with isVertialStrafeActive, and on the world's
    // y alone.
    {
        render::Camera cam = identityCamera();
        cam.matrix.M31 = 0.0f;
        cam.matrix.M33 = 1.0f; // looking along −z
        render::CameraMouseControlBase b(&cam);
        wire(b);
        g_down = {0x26};
        b.stepKeyboard(0.5f, 4.0f);
        CHECK(cam.matrix.M43 == -2.0f && cam.matrix.M41 == 0.0f);
        g_down = {0x26, 0x10};
        b.stepKeyboard(0.5f, 4.0f);
        CHECK(cam.matrix.M43 == -2.0f + -(0.5f * (4.0f * 0.0500000007f)));
        g_down = {0x27};
        b.stepKeyboard(1.0f, 3.0f);
        CHECK(cam.matrix.M41 == 3.0f);
        g_down = {0x21};
        b.stepKeyboard(1.0f, 1.0f);
        CHECK(cam.matrix.M42 == 0.0f);
        b.isVertialStrafeActive = true;
        b.stepKeyboard(1.0f, 1.0f);
        CHECK(cam.matrix.M42 == 1.0f);
    }
    // mouseLook: nothing on the first frame the button is down (no last
    // press); the next frame's moves rotate; the button up stops it.
    {
        render::Camera cam = identityCamera();
        render::CameraMouseControlBase b(&cam);
        wire(b);
        g_down = {2};
        g_cursor[0] = 100;
        g_cursor[1] = 100;
        b.mouseLook(0.0f, 0.0f);
        CHECK(cam.matrix.M11 == 1.0f && cam.matrix.M33 == 1.0f);
        CHECK(b.lastMouseDown && b.lastMousePoint[0] == 100);
        g_cursor[0] = 90; // heading: (100 − 90) · 0.01 · 60 / 60 = 0.1 rad
        b.mouseLook(0.0f, 0.0f);
        CHECK(std::fabs(cam.matrix.M11 - std::cos(0.1f)) < 1e-5f);
        CHECK(std::fabs(cam.matrix.M22 - 1.0f) < 1e-6f && std::fabs(cam.matrix.M23) < 1e-6f); // no pitch
        g_down.clear();
        const float m11 = cam.matrix.M11;
        g_cursor[0] = 0;
        b.mouseLook(0.0f, 0.0f);
        CHECK(cam.matrix.M11 == m11 && !b.lastMouseDown);
    }
    // CameraMouseControl: moveSpeed 25; the velocity zero on the first
    // update, then (1/dt) · the move.
    {
        render::Camera cam = identityCamera();
        cam.matrix.M31 = 0.0f;
        cam.matrix.M33 = 1.0f;
        ksgame::Game game;
        app::CameraMouseControl mc(u"MOUSE", &cam, &game, "/nonexistent");
        wire(mc.base);
        CHECK(mc.base.moveSpeed == 25.0f && mc.distanceScale == 0.0f);
        g_down = {0x26};
        g_cursor[0] = g_cursor[1] = 0;
        mc.update(0.5f);
        CHECK(mc.initialized && mc.listenerVelocity.z == 0.0f && cam.matrix.M43 == -12.5f);
        mc.update(0.5f);
        CHECK(cam.matrix.M43 == -25.0f && mc.listenerVelocity.z == 2.0f * -12.5f);
    }
    return CHECK_RESULT();
}
