#include "render/camera_mouse_control_base.h"

#include "core/xm_inverse.h"

namespace oac::render {

CameraMouseControlBase::CameraMouseControlBase(Camera* camera) : target(camera) {
    // CameraMouseControlBase::CameraMouseControlBase (0x14020fc20): the
    // immediates 0x40a00000, 0x3d4ccccd, 0x42480000, 0x3c23d70a; the word
    // 0x100 at +0x1c (isVertialStrafeActive false, useRightButtonForMouseLook
    // true); the three speeds copied from the three constants.
    MOVE_SPEED = 5.0f;
    MOVE_SPEED_SHIFT = 0.0500000007f;
    MOVE_SPEED_CTRL = 50.0f;
    isVertialStrafeActive = false;
    useRightButtonForMouseLook = true;
    lastMousePoint[0] = lastMousePoint[1] = 0;
    mouseRotationSpeed = 0.00999999978f;
    lastMouseDown = false;
    moveSpeed = MOVE_SPEED;
    moveSpeedShift = MOVE_SPEED_SHIFT;
    moveSpeedCtrl = MOVE_SPEED_CTRL;
}

void CameraMouseControlBase::update(float dt) {
    // CameraMouseControlBase::update (0x14020ff30).
    stepKeyboard(dt, moveSpeed);
    mouseLook(dt, 0.0f);
}

void CameraMouseControlBase::mouseLook(float, float) {
    // CameraMouseControlBase::mouseLook (0x14020fcc0): GetCursorPos, then
    // GetAsyncKeyState(VK_RBUTTON 2, or VK_LBUTTON 1 when
    // !useRightButtonForMouseLook).
    std::int32_t cursor[2] = {0, 0};
    if (getCursorPos) getCursorPos(cursor[0], cursor[1]);
    const bool down = keyDown(useRightButtonForMouseLook ? 2 : 1);
    if (down && lastMouseDown) {
        // The pitch: −(((float)(y − lastY) · mouseRotationSpeed) · fov ·
        // 0.0166666675 (0x3c888889 at 0x1404abae8)), the sign by XORPS
        // with 0x1414197a0. The subtraction is 32-bit integer, then
        // CVTDQ2PS.
        const float dy = static_cast<float>(static_cast<std::int32_t>(
            static_cast<std::uint32_t>(cursor[1]) - static_cast<std::uint32_t>(lastMousePoint[1])));
        target->rotatePitch(-(dy * mouseRotationSpeed * target->fov * 0.0166666675f));
        // The heading: (float)(lastX − x) · mouseRotationSpeed · fov ·
        // 0.0166666675, about the inverse's row 2 (XMMatrixInverse
        // 0x14006c280 of the matrix the pitch left: its XMM1, x y z) —
        // the world's up in the camera's frame.
        const float dx = static_cast<float>(static_cast<std::int32_t>(
            static_cast<std::uint32_t>(lastMousePoint[0]) - static_cast<std::uint32_t>(cursor[0])));
        const float heading = dx * mouseRotationSpeed * target->fov * 0.0166666675f;
        float determinant = 0.0f;
        const core::mat44f inv = core::xmMatrixInverse(target->matrix, &determinant);
        target->rotateOnAxis({inv.M21, inv.M22, inv.M23}, heading);
    }
    lastMouseDown = down;
    lastMousePoint[0] = cursor[0];
    lastMousePoint[1] = cursor[1];
}

void CameraMouseControlBase::stepKeyboard(float dt, float speed) {
    // CameraMouseControlBase::stepKeyboard (0x14020fe00): VK_SHIFT (0x10)
    // multiplies the speed by moveSpeedShift, VK_CONTROL (0x11) by
    // moveSpeedCtrl; each move is dt · speed, negated (XORPS) for the
    // opposite key.
    if (keyDown(0x10)) speed = speed * moveSpeedShift;
    if (keyDown(0x11)) speed = speed * moveSpeedCtrl;
    if (isVertialStrafeActive) {
        if (keyDown(0x22)) target->moveUpWorld(-(dt * speed)); // VK_NEXT
        if (keyDown(0x21)) target->moveUpWorld(dt * speed);    // VK_PRIOR
    }
    if (keyDown(0x26)) target->moveForward(dt * speed);    // VK_UP
    if (keyDown(0x28)) target->moveForward(-(dt * speed)); // VK_DOWN
    if (keyDown(0x25)) target->moveRight(-(dt * speed));   // VK_LEFT
    if (keyDown(0x27)) target->moveRight(dt * speed);      // VK_RIGHT
}

} // namespace oac::render
