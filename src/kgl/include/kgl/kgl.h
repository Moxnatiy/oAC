#pragma once

// kgl — acs.exe's own Direct3D 11 layer (docs/functions/kgl.md) — over
// SDL_GPU. The functions keep the original's names and arguments; the
// handles are our types. What a call does is the original's (each
// function names its address); how it reaches the GPU is SDL_GPU's:
//
// * shaders are the original's own .fxo programs, translated to MSL by
//   kgl/msl.h and compiled when first created;
// * the blend, depth and cull states are the original's fixed tables;
// * a dynamic vertex buffer's WRITE_DISCARD map becomes an upload that
//   cycles the buffer (SDL_GPU's renaming), so draws before and after it
//   see their own data, as in D3D11;
// * every draw binds a pipeline from a cache keyed by the shader pair, the
//   vertex layout, the states, the primitive and the target formats.
//
// A frame: kglBeginFrame(command buffer, swapchain texture) … draws …
// kglEndFrame(); the caller submits the command buffer. The active targets
// persist across frames, as the output merger's do; the first frame starts
// on the screen and its depth buffer.

#include <SDL3/SDL_gpu.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace oac::kgl {

struct KGLShader;
struct KGLCBuffer;
struct KGLTexture;
struct KGLSampler;
struct KGLVertexBuffer;
struct KGLIndexBuffer;
struct KGLRenderTarget;
struct KGLCubeMap;

// kglInit's part that is ours: the device, the swapchain's format, the
// video settings' antialiasing samples (the cull state 0's multisample
// flag, initCullStates 0x14001b0a0). False when the screen depth target
// cannot be made.
bool kglInit(SDL_GPUDevice* device, SDL_GPUTextureFormat screenFormat, int aaSamples, std::string* error = nullptr);
void kglShutdown();

// The frame: the screen is the render target, its depth buffer the depth
// target (initDX11 0x14001a590), both cleared on demand.
bool kglBeginFrame(SDL_GPUCommandBuffer* commands, SDL_GPUTexture* screen, std::uint32_t width, std::uint32_t height);
void kglEndFrame();

// ---- shaders (KGLShader.cpp) ----------------------------------------
// kglCreateShader(name) (0x140019c50): <name>_meta.ini, _vs.fxo, _ps.fxo.
KGLShader* kglCreateShader(const std::filesystem::path& name);
void kglDestroyShader(KGLShader* s);
void kglSetShader(KGLShader* s);
// kglShaderGetParam (0x140019e60): 0 isAlphaTested, 1 ilType, else −1.
int kglShaderGetParam(KGLShader* s, unsigned param);

struct ShaderVarDesc {
    std::string name, cBufferName;
    unsigned cBufferSlot = 0, size = 0, offset = 0;
};
struct ShaderCBufferDesc {
    std::string name;
    unsigned size = 0, slot = 0;
};
struct ShaderTextureDesc {
    std::string name;
    int slot = 0;
};
unsigned kglShaderGetVarsCount(KGLShader* s);
ShaderVarDesc kglShaderGetVarDescAtIndex(KGLShader* s, unsigned i);
unsigned kglShaderGetCBuffersCount(KGLShader* s);
ShaderCBufferDesc kglShaderGetCBufferDescAtIndex(KGLShader* s, unsigned i);
unsigned kglShaderGetTexturesCount(KGLShader* s);
ShaderTextureDesc kglShaderGetTextureDescAtIndex(KGLShader* s, unsigned i);

// ---- constant buffers (KGLCBuffer.cpp) --------------------------------
KGLCBuffer* kglCreateCBuffer(unsigned size);
void kglDestroyCBuffer(KGLCBuffer* cb);
// kglCBufferMap (0x140019bb0): the whole buffer replaced.
void kglCBufferMap(KGLCBuffer* cb, const void* data, unsigned size);
// kglCBufferBind (0x140019bf0): to the vertex and the pixel stage's slot.
void kglCBufferBind(KGLCBuffer* cb, unsigned slot);

// ---- textures and samplers (KGLTexture.cpp) ---------------------------
KGLTexture* kglCreateTextureFromFile(const std::filesystem::path& path);
// kglCreateTextureFromBuffer (0x140019210): an image file in memory.
KGLTexture* kglCreateTextureFromBuffer(const void* data, unsigned size);
// kglCreateTextureFromBufferWithFormat (0x1400191a0): raw pixels; format
// 1 R8G8B8A8_UNORM, 2 R32G32B32A32_FLOAT.
KGLTexture* kglCreateTextureFromBufferWithFormat(const void* data, unsigned format, unsigned width, unsigned height);
void kglDestroyTexture(KGLTexture* t);
unsigned kglTextureGetWidth(KGLTexture* t);
unsigned kglTextureGetHeight(KGLTexture* t);
// kglSetTexture (0x140019380): the pixel stage's slot; null unbinds.
void kglSetTexture(unsigned slot, KGLTexture* t);
// kglCreateSampler (0x140018be0): filter 0 anisotropic, 1 linear, 2 point,
// 3 comparison (LESS); address 1 clamp, else wrap.
KGLSampler* kglCreateSampler(unsigned filter, unsigned address, unsigned maxAnisotropy, float mipLodBias);
void kglDestroySampler(KGLSampler* s);
void kglSetSamplerPS(KGLSampler* s, unsigned slot);

// ---- buffers (KGLVertexBuffer.cpp, KGLIndexBuffer.cpp) ----------------
KGLVertexBuffer* kglCreateVertexBuffer(unsigned size, unsigned stride, const void* data);
KGLVertexBuffer* kglCreateDynamicVertexBuffer(unsigned size, unsigned stride, const void* data);
void kglDestroyVertexBuffer(KGLVertexBuffer* vb);
// kglVertexBufferMap (0x14001a090): WRITE_DISCARD, `size` bytes from 0.
void kglVertexBufferMap(KGLVertexBuffer* vb, const void* data, unsigned size);
// KGLVertexBuffer::mapNoOverWrite (0x140023ec0): `size` bytes at `offset`.
void kglVertexBufferMapNoOverwrite(KGLVertexBuffer* vb, const void* data, unsigned offset, unsigned size);
void kglSetVertexBuffer(KGLVertexBuffer* vb);
// kglCreateIndexBuffer (0x14001a120): `bytes` of 16-bit indices.
KGLIndexBuffer* kglCreateIndexBuffer(unsigned bytes, const std::uint16_t* indices);
void kglDestroyIndexBuffer(KGLIndexBuffer* ib);
void kglSetIndexBuffer(KGLIndexBuffer* ib);

// ---- render targets (KGLRenderTarget.cpp) -----------------------------
// kglCreateRenderTarget(w, h, format, samples, mips) (0x1400196e0): format
// 0 R8G8B8A8_UNORM, 1 R16G16B16A16_FLOAT, 2 R32_FLOAT, 3 R16_FLOAT, 4
// R32_TYPELESS; prints "Creating render target %d %d".
KGLRenderTarget* kglCreateRenderTarget(int width, int height, unsigned format, int samples, int mips);
// kglCreateRenderTargetDepth(w, h, samples, mips) (0x1400197a0): a depth
// buffer the shaders can read (D32_FLOAT / R32_FLOAT).
KGLRenderTarget* kglCreateRenderTargetDepth(int width, int height, int samples, int mips);
void kglDestroyRenderTarget(KGLRenderTarget* rt);
// The screen's targets (initDX11, createDepthBuffer).
KGLRenderTarget* kglGetScreenRenderTarget();
KGLRenderTarget* kglGetScreenDepthTarget();
// kglSetRenderTarget (0x140018d20): the colour target, the depth target
// kept; null: no colour target.
void kglSetRenderTarget(KGLRenderTarget* rt);
// kglSetRenderTargets (0x140018e40): colour and depth (either null).
void kglSetRenderTargets(KGLRenderTarget* rt, KGLRenderTarget* depth);
// kglRenderTargetClear (0x140018d90): the target's colour and depth views.
void kglRenderTargetClear(KGLRenderTarget* rt, const float* rgba, float depth);
// kglResolveRenderTarget(src, dst, format) (0x140019650): the multisampled
// `src` into the single-sampled `dst` — ResolveSubresource's destination is
// the second argument (docs/functions/kgl.md).
void kglResolveRenderTarget(KGLRenderTarget* src, KGLRenderTarget* dst, unsigned format);
// kglSetTextureRT (0x140018ec0): the target's shader view at a pixel slot.
void kglSetTextureRT(unsigned slot, KGLRenderTarget* rt);
// kglCreateTextureFromRT (0x140018a90): a texture over the target's view,
// not owning it.
KGLTexture* kglCreateTextureFromRT(KGLRenderTarget* rt);
unsigned kglRenderTargetGetWidth(KGLRenderTarget* rt);
unsigned kglRenderTargetGetHeight(KGLRenderTarget* rt);

// ---- cube maps (KGLCubeMap.cpp; docs/functions/kgl.md "Cube maps") -----
// kglCreateCubeMap(size, format, mips) (0x140018a30; KGLCubeMap ctor
// 0x140023530): a D16 depth buffer of `mips` levels, a cube of `mips`
// levels — format 1 R16G16B16A16_FLOAT, anything else R8G8B8A8_UNORM —
// with a target view per face and a cube view.
KGLCubeMap* kglCreateCubeMap(unsigned size, unsigned format, unsigned mips);
// kglDestroyCubeMap (0x140018b00).
void kglDestroyCubeMap(KGLCubeMap* c);
// kglCubeMapBeginFace(c, face) (0x140018b30): face's target with the cube's
// depth buffer, the viewport size × size.
void kglCubeMapBeginFace(KGLCubeMap* c, unsigned face);
// kglCubeMapEndFace (0x140017870): nothing (a bare RET).
void kglCubeMapEndFace(KGLCubeMap* c);
// kglCubeMapGenerateMips(c, level) (0x140019310): the mip chain from level
// 0, when the cube has more than one level and `level` is 0xffffffff.
void kglCubeMapGenerateMips(KGLCubeMap* c, unsigned level);
// kglSetTextureCubeMap(c, slot) (0x1400192c0): the cube view at a pixel
// slot (null: none).
void kglSetTextureCubeMap(KGLCubeMap* c, unsigned slot);

// ---- state and drawing (kgl.cpp) --------------------------------------
void kglSetPrimitiveType(unsigned type); // 0 triangles, 1 lines, 2 line strip, 3 triangle strip
void kglSetBlendState(unsigned i);       // 0..3
void kglSetDepthState(unsigned i);       // 0..3
void kglSetCullState(unsigned i);        // 0..5
void kglSetDefaultState();
void kglSetViewport(float x, float y, float width, float height);
void kglClearColor(const float* rgba);
void kglClearDepth(float depth);
void kglDraw(unsigned count, unsigned start);
void kglDrawIndexed(unsigned count, unsigned start, int baseVertex);

} // namespace oac::kgl
