#pragma once

// A d3d::Device that draws nothing and writes every call as the oracle's
// recording device writes it (tools/yebis_oracle/fake_d3d11.cpp): our YEBIS
// run on it gives a log to compare line by line with the original's.
// Capability answers are the oracle's: every format supports everything.

#include "yebis/d3d.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace oac::yebis::d3d {

class Recorder : public Device {
public:
    Object* createBlendState(const BlendDesc& d) override;
    Object* createDepthStencilState(const DepthStencilDesc& d) override;
    Object* createRasterizerState(const RasterizerDesc& d) override;
    Object* createSamplerState(const SamplerDesc& d) override;
    std::uint32_t checkFormatSupport(Format f) override;
    void omSetRenderTargets(std::uint32_t n, RenderTargetView* const* rtv, DepthStencilView* dsv) override;
    void omGetRenderTargets(std::uint32_t n, RenderTargetView** rtv, DepthStencilView** dsv) override;
    void rsSetViewports(std::uint32_t n, const Viewport* v) override;
    void clearRenderTargetView(RenderTargetView* v, const float colour[4]) override;
    void clearDepthStencilView(DepthStencilView* v, std::uint32_t flags, float depth, std::uint8_t stencil) override;
    void rsGetViewports(std::uint32_t* n, Viewport* v) override;
    Texture2D* createTexture2D(const Texture2DDesc& d, const SubresourceData* init) override;
    ShaderResourceView* createShaderResourceView(Resource* r, const SrvDesc* d) override;
    RenderTargetView* createRenderTargetView(Resource* r, const RtvDesc* d) override;
    DepthStencilView* createDepthStencilView(Resource* r, const DsvDesc* d) override;
    Buffer* createBuffer(const BufferDesc& d, const void* init) override;
    void updateSubresource(Resource* r, std::uint32_t sub, const Box* box, const void* data, std::uint32_t rowPitch,
                           std::uint32_t depthPitch) override;

    // Every blob written to the log, in order (the oracle's <log>.blobs).
    const std::vector<std::vector<unsigned char>>& blobs() const { return blobs_; }

    // The application's objects (not in the log; named as the oracle
    // script names them).
    Texture2D* appTexture2D(const std::string& name, const Texture2DDesc& d);
    RenderTargetView* appRenderTargetView(const std::string& name, Texture2D* t);
    // As the oracle's appSRV: TEXTURE2D, most detailed mip 0, one level.
    ShaderResourceView* appShaderResourceView(const std::string& name, Texture2D* t, Format format);
    // The application's viewport, set before YEBIS runs (not in the log).
    void appViewport(const Viewport& v);

    const std::vector<std::string>& lines() const { return lines_; }
    std::string nameOf(const Object* o) const;

private:
    template <class T> T* made(const char* kind);
    std::string blob(const void* data, std::size_t size);
    std::vector<std::vector<unsigned char>> blobs_;
    std::vector<std::unique_ptr<Object>> objects_;
    std::map<const Object*, std::string> names_;
    std::map<std::string, int> counts_;
    std::vector<std::string> lines_;
    RenderTargetView* rtv_[8] = {};
    DepthStencilView* dsv_ = nullptr;
    Viewport viewports_[16] = {};
    std::uint32_t viewportCount_ = 0;
};

} // namespace oac::yebis::d3d
