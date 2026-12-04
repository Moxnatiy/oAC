#include "gfx/device.h"

namespace oac::gfx {

bool desktopSize(int& width, int& height) {
    if (!SDL_Init(SDL_INIT_VIDEO)) return false;
    const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    if (mode == nullptr) return false;
    width = mode->w;
    height = mode->h;
    return true;
}

Device::~Device() {
    if (gpu_ != nullptr && depth_ != nullptr) SDL_ReleaseGPUTexture(gpu_, depth_);
    if (gpu_ != nullptr) {
        if (window_ != nullptr) SDL_ReleaseWindowFromGPUDevice(gpu_, window_);
        SDL_DestroyGPUDevice(gpu_);
    }
    if (window_ != nullptr) SDL_DestroyWindow(window_);
    SDL_Quit();
}

std::unique_ptr<Device> Device::create(const WindowDesc& desc, std::string* error) {
    auto fail = [error](std::string message) -> std::unique_ptr<Device> {
        if (error) *error = std::move(message) + ": " + SDL_GetError();
        return nullptr;
    };

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) return fail("SDL_Init");

    auto device = std::unique_ptr<Device>(new Device());
    SDL_WindowFlags flags = desc.highPixelDensity ? SDL_WINDOW_HIGH_PIXEL_DENSITY : 0;
    if (desc.resizable) flags |= SDL_WINDOW_RESIZABLE;
    if (desc.fullscreen) flags |= SDL_WINDOW_FULLSCREEN;
    device->window_ = SDL_CreateWindow(desc.title.c_str(), desc.width, desc.height, flags);
    if (device->window_ == nullptr) return fail("SDL_CreateWindow");

    const SDL_GPUShaderFormat formats = SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL;
    device->gpu_ = SDL_CreateGPUDevice(formats, desc.debugDevice, nullptr);
    if (device->gpu_ == nullptr) return fail("SDL_CreateGPUDevice");
    if (!SDL_ClaimWindowForGPUDevice(device->gpu_, device->window_)) return fail("SDL_ClaimWindowForGPUDevice");

    const char* driver = SDL_GetGPUDeviceDriver(device->gpu_);
    device->driver_ = driver != nullptr ? driver : "unknown";
    return device;
}

bool Device::pumpEvents() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_EVENT_QUIT:
            quit_ = true;
            break;
        case SDL_EVENT_MOUSE_MOTION:
            mouseDeltaX_ += event.motion.xrel;
            mouseDeltaY_ += event.motion.yrel;
            mouseEvents_.push_back({MouseEvent::Kind::Move, event.motion.x, event.motion.y, 0});
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            mouseEvents_.push_back({event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? MouseEvent::Kind::Down : MouseEvent::Kind::Up,
                                    event.button.x, event.button.y, event.button.button});
            break;
        case SDL_EVENT_KEY_DOWN:
            if (event.key.key == SDLK_ESCAPE) quit_ = true;
            keyDowns_.push_back(event.key.scancode);
            break;
        default:
            break;
        }
    }
    return !quit_;
}

void Device::takeMouseDelta(float& dx, float& dy) {
    dx = mouseDeltaX_;
    dy = mouseDeltaY_;
    mouseDeltaX_ = 0.0f;
    mouseDeltaY_ = 0.0f;
}

std::vector<SDL_Scancode> Device::takeKeyDowns() {
    std::vector<SDL_Scancode> keys;
    keys.swap(keyDowns_);
    return keys;
}

std::vector<Device::MouseEvent> Device::takeMouseEvents() {
    std::vector<MouseEvent> events;
    events.swap(mouseEvents_);
    return events;
}

bool Device::cursorVisible() const {
    return SDL_CursorVisible() && (window_ == nullptr || !SDL_GetWindowRelativeMouseMode(window_));
}

void Device::windowSize(int& width, int& height) const {
    width = height = 0;
    if (window_ != nullptr) SDL_GetWindowSize(window_, &width, &height);
}

bool Device::isKeyDown(SDL_Scancode code) const {
    const bool* keys = SDL_GetKeyboardState(nullptr);
    return keys != nullptr && keys[code];
}

void Device::cursorPosition(int& x, int& y) const {
    float fx = 0.0f, fy = 0.0f;
    SDL_GetGlobalMouseState(&fx, &fy);
    x = static_cast<int>(fx);
    y = static_cast<int>(fy);
}

bool Device::isMouseButtonDown(int button) const {
    return (SDL_GetGlobalMouseState(nullptr, nullptr) & SDL_BUTTON_MASK(button)) != 0;
}

bool Device::hasFocus() const {
    return window_ != nullptr && (SDL_GetWindowFlags(window_) & SDL_WINDOW_INPUT_FOCUS) != 0;
}

void Device::setRelativeMouse(bool enabled) {
    if (window_ != nullptr) SDL_SetWindowRelativeMouseMode(window_, enabled);
}

std::optional<Frame> Device::beginFrame() {
    Frame frame;
    frame.commands = SDL_AcquireGPUCommandBuffer(gpu_);
    if (frame.commands == nullptr) return std::nullopt;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(frame.commands, window_, &frame.swapchain, &frame.width, &frame.height) ||
        frame.swapchain == nullptr) {
        // The buffer has to be handed back even when there is nothing to draw.
        SDL_SubmitGPUCommandBuffer(frame.commands);
        return std::nullopt;
    }
    return frame;
}

void Device::submit(const Frame& frame) { SDL_SubmitGPUCommandBuffer(frame.commands); }

bool Device::submitAndSave(const Frame& frame, const char* path, std::string* error) {
    auto fail = [&](const char* what) {
        if (error) *error = std::string(what) + ": " + SDL_GetError();
        return false;
    };

    SDL_GPUTransferBufferCreateInfo transferInfo{};
    transferInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    transferInfo.size = frame.width * frame.height * 4;
    SDL_GPUTransferBuffer* transfer = SDL_CreateGPUTransferBuffer(gpu_, &transferInfo);
    if (transfer == nullptr) {
        SDL_SubmitGPUCommandBuffer(frame.commands);
        return fail("transfer buffer");
    }

    SDL_GPUTextureRegion region{};
    region.texture = frame.swapchain;
    region.w = frame.width;
    region.h = frame.height;
    region.d = 1;
    SDL_GPUTextureTransferInfo destination{};
    destination.transfer_buffer = transfer;
    destination.pixels_per_row = frame.width;
    destination.rows_per_layer = frame.height;

    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(frame.commands);
    SDL_DownloadFromGPUTexture(copy, &region, &destination);
    SDL_EndGPUCopyPass(copy);

    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(frame.commands);
    if (fence == nullptr) {
        SDL_ReleaseGPUTransferBuffer(gpu_, transfer);
        return fail("fence");
    }
    SDL_WaitForGPUFences(gpu_, true, &fence, 1);
    SDL_ReleaseGPUFence(gpu_, fence);

    void* pixels = SDL_MapGPUTransferBuffer(gpu_, transfer, false);
    if (pixels == nullptr) {
        SDL_ReleaseGPUTransferBuffer(gpu_, transfer);
        return fail("mapping the screenshot");
    }
    SDL_PixelFormat pixelFormat = SDL_PIXELFORMAT_ARGB8888; // B8G8R8A8 in little-endian order
    const auto format = colorFormat();
    if (format == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM || format == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB) {
        pixelFormat = SDL_PIXELFORMAT_ABGR8888;
    }
    SDL_Surface* surface = SDL_CreateSurfaceFrom(static_cast<int>(frame.width), static_cast<int>(frame.height), pixelFormat, pixels,
                                                 static_cast<int>(frame.width * 4));
    const bool ok = surface != nullptr && SDL_SaveBMP(surface, path);
    const std::string saveError = ok ? std::string{} : SDL_GetError();
    if (surface != nullptr) SDL_DestroySurface(surface);
    SDL_UnmapGPUTransferBuffer(gpu_, transfer);
    SDL_ReleaseGPUTransferBuffer(gpu_, transfer);
    if (!ok && error) *error = "saving the screenshot: " + saveError;
    return ok;
}

SDL_GPUTextureFormat Device::colorFormat() const { return SDL_GetGPUSwapchainTextureFormat(gpu_, window_); }

SDL_GPUTexture* Device::acquireDepthTarget(Uint32 width, Uint32 height) {
    if (depth_ != nullptr && depthWidth_ == width && depthHeight_ == height) return depth_;
    if (depth_ != nullptr) {
        SDL_ReleaseGPUTexture(gpu_, depth_);
        depth_ = nullptr;
    }
    if (depthFormat_ == SDL_GPU_TEXTUREFORMAT_INVALID) {
        for (const SDL_GPUTextureFormat candidate : {SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREFORMAT_D24_UNORM}) {
            if (SDL_GPUTextureSupportsFormat(gpu_, candidate, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) {
                depthFormat_ = candidate;
                break;
            }
        }
        if (depthFormat_ == SDL_GPU_TEXTUREFORMAT_INVALID) return nullptr;
    }
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = depthFormat_;
    info.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    info.width = width;
    info.height = height;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    info.sample_count = SDL_GPU_SAMPLECOUNT_1;
    depth_ = SDL_CreateGPUTexture(gpu_, &info);
    depthWidth_ = width;
    depthHeight_ = height;
    return depth_;
}

} // namespace oac::gfx
