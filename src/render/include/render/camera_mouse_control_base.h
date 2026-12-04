#pragma once

// KunosSim CameraMouseControlBase (acs.pdb, 0x40): a free camera driven by
// the arrow keys and the mouse — the base of ksGame's CameraMouseControl
// (docs/functions/KunosSim.md, "CameraMouseControlBase"). The OS calls it
// makes (GetAsyncKeyState, GetCursorPos) are seams the program fills.

#include "render/camera.h"

#include <cstdint>
#include <functional>

namespace oac::render {

class CameraMouseControlBase {
public:
    // GetAsyncKeyState(vk) != 0 — down now (or pressed since the last call).
    using AsyncKeyStateFn = std::function<bool(int vk)>;
    // GetCursorPos: the cursor in screen pixels.
    using CursorPosFn = std::function<void(std::int32_t& x, std::int32_t& y)>;

    // CameraMouseControlBase::CameraMouseControlBase (0x14020fc20).
    explicit CameraMouseControlBase(Camera* camera);
    virtual ~CameraMouseControlBase() = default; // 0x14020fc70

    // getCamera (0x14020fcb0): target.
    Camera* getCamera() const { return target; }
    // update (0x14020ff30): stepKeyboard(dt, moveSpeed), then
    // mouseLook(dt, 0).
    void update(float dt);
    // mouseLook (0x14020fcc0); its two floats are not read.
    void mouseLook(float dt, float unused);
    // stepKeyboard (0x14020fe00).
    void stepKeyboard(float dt, float speed);

    // The seams; null reads as "up" / (0, 0).
    AsyncKeyStateFn getAsyncKeyState;
    CursorPosFn getCursorPos;

    float MOVE_SPEED = 0.0f;              // +0x8
    float MOVE_SPEED_SHIFT = 0.0f;        // +0xc
    float MOVE_SPEED_CTRL = 0.0f;         // +0x10
    float mouseRotationSpeed = 0.0f;      // +0x14
    float moveSpeed = 0.0f;               // +0x18
    bool isVertialStrafeActive = false;   // +0x1c (acs.pdb's spelling)
    bool useRightButtonForMouseLook = false; // +0x1d
    float moveSpeedShift = 0.0f;          // +0x20
    float moveSpeedCtrl = 0.0f;           // +0x24
    Camera* target = nullptr;             // +0x28
    std::int32_t lastMousePoint[2] = {0, 0}; // +0x30: pair<long, long>
    bool lastMouseDown = false;           // +0x38

private:
    bool keyDown(int vk) const { return getAsyncKeyState && getAsyncKeyState(vk); }
};

} // namespace oac::render
