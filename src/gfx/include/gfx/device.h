#pragma once

// The window plus the GPU device (SDL_GPU: Metal on macOS, Vulkan/D3D12
// elsewhere). Taken from OpenBattlefield2's gfx::Device (the maintainer's own
// MIT code), without its game-specific input.

#include <SDL3/SDL.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oac::gfx {

struct WindowDesc {
    std::string title = "OpenAsetto";
    int width = 1280;
    int height = 720;
    bool resizable = true;
    bool fullscreen = false;
    bool debugDevice = false; // the GPU backend's validation layer
    // false: the swapchain has width × height pixels and the system scales it
    // to the display, as the original's D3D11 back buffer is under CrossOver.
    bool highPixelDensity = true;
};

// The desktop's resolution (the primary display's current mode), in the
// units SDL creates windows in. false when there is no display.
bool desktopSize(int& width, int& height);

struct Color {
    float r = 0.0f, g = 0.0f, b = 0.0f, a = 1.0f;
};

// A frame ready to record commands into; lives from beginFrame() to submit().
struct Frame {
    SDL_GPUCommandBuffer* commands = nullptr;
    SDL_GPUTexture* swapchain = nullptr;
    Uint32 width = 0;
    Uint32 height = 0;
};

class Device {
public:
    ~Device();
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    static std::unique_ptr<Device> create(const WindowDesc& desc, std::string* error = nullptr);

    // false once the window is closed or Esc is pressed.
    bool pumpEvents();

    // Mouse movement accumulated since the last call, in pixels.
    void takeMouseDelta(float& dx, float& dy);
    // The mouse's moves and button presses since the last call, in order,
    // in window coordinates (SDL's: points, y down). `button`: SDL's
    // (1 left, 2 middle, 3 right); 0 for a move.
    struct MouseEvent {
        enum class Kind { Move, Down, Up } kind = Kind::Move;
        float x = 0.0f, y = 0.0f;
        int button = 0;
    };
    std::vector<MouseEvent> takeMouseEvents();
    // The key presses since the last call, in order, the OS's auto-repeats
    // included (WM_KEYDOWN arrives for each).
    std::vector<SDL_Scancode> takeKeyDowns();
    bool cursorVisible() const;
    // The window's size in SDL's window coordinates.
    void windowSize(int& width, int& height) const;
    bool isKeyDown(SDL_Scancode code) const;
    // GetCursorPos's analogue: the cursor on the desktop (SDL's global
    // coordinates — points on macOS, where Windows gives pixels), truncated.
    void cursorPosition(int& x, int& y) const;
    // A mouse button held now (SDL's: 1 left, 2 middle, 3 right).
    bool isMouseButtonDown(int button) const;
    // RenderWindow::hasFocus's analogue: the window has the input focus.
    bool hasFocus() const;
    void setRelativeMouse(bool enabled);

    // nullopt: the frame is skipped (window minimised, swapchain unavailable).
    std::optional<Frame> beginFrame();
    void submit(const Frame& frame);
    // Downloads the swapchain, submits, waits and saves a BMP. Replaces submit().
    bool submitAndSave(const Frame& frame, const char* path, std::string* error = nullptr);

    // A depth buffer the size of the swapchain, recreated on resize.
    SDL_GPUTexture* acquireDepthTarget(Uint32 width, Uint32 height);
    SDL_GPUTextureFormat colorFormat() const;
    SDL_GPUTextureFormat depthFormat() const { return depthFormat_; }

    std::string_view driver() const { return driver_; }
    SDL_Window* window() const { return window_; }
    SDL_GPUDevice* gpu() const { return gpu_; }

private:
    Device() = default;

    SDL_Window* window_ = nullptr;
    SDL_GPUDevice* gpu_ = nullptr;
    std::string driver_;
    bool quit_ = false;
    float mouseDeltaX_ = 0.0f;
    float mouseDeltaY_ = 0.0f;
    std::vector<MouseEvent> mouseEvents_;
    std::vector<SDL_Scancode> keyDowns_;

    SDL_GPUTexture* depth_ = nullptr;
    SDL_GPUTextureFormat depthFormat_ = SDL_GPU_TEXTUREFORMAT_INVALID;
    Uint32 depthWidth_ = 0, depthHeight_ = 0;
};

} // namespace oac::gfx
