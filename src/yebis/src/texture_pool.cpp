#include "yebis/texture_pool.h"

namespace oac::yebis {

bool TexturePool::canBeShared(const RenderTexture& t, std::uint32_t width, std::uint32_t height, d3d::Format format,
                              std::uint32_t flags, std::uint32_t mask) {
    return t.usedWidth() == width && t.usedHeight() == height && t.param().format == format &&
           (t.param().flags & mask) == (flags & mask);
}

std::vector<RenderTexture*> TexturePool::allocate(int n, std::uint32_t width, std::uint32_t height,
                                                  d3d::Format format, bool shareable, std::uint32_t flags,
                                                  std::uint32_t mask) {
    std::vector<RenderTexture*> out(static_cast<std::size_t>(n > 0 ? n : 0), nullptr);
    if (n <= 0) return out;
    std::size_t found = 0;
    if (shareable) {
        for (const Reference& r : refs_) {
            const RenderTexture& t = *r.texture;
            if (t.shareable() && canBeShared(t, width, height, format, flags, mask)) {
                out[found++] = r.texture;
                if (found >= out.size()) break;
            }
        }
    }
    for (auto& slot : out) {
        if (slot == nullptr) {
            owned_.push_back(std::make_unique<RenderTexture>());
            RenderTexture* t = owned_.back().get();
            t->setShareable(shareable);
            t->initialize({flags, width, height, format, 1, 0, 0, 0});
            if (device_) t->initializeDevice(*device_);
            refs_.push_back({true, t});
            slot = t;
        } else {
            slot->addReference();
        }
    }
    return out;
}

void TexturePool::post(RenderTexture* t, bool front) {
    if (front) refs_.push_front({false, t});
    else refs_.push_back({false, t});
    t->addReference();
}

bool TexturePool::initializeDevice(GPUDevice& device) {
    device_ = &device;
    bool ok = true;
    for (const Reference& r : refs_)
        if (r.owned && !r.texture->initializeDevice(device)) ok = false;
    return ok;
}

} // namespace oac::yebis
