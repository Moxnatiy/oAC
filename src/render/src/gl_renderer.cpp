#include "render/gl_renderer.h"

#include "core/transform.h"
#include "render/graphics_manager.h"

#include <cstdio>

namespace oac::render {

GLRenderer::GLRenderer(GraphicsManager* graphics_, unsigned maxVertices_, bool fullScreenQuad)
    : graphics(graphics_), maxVertices(maxVertices_) {
    tempBuffer.assign(maxVertices_, MeshVertex{});
    // 0x1401fdfe0: sizes 6, 12, 24, … — each min(n, maxVertices), the next
    // twice it — while n ≤ maxVertices (one at least); then maxVertices
    // when the last is smaller. 44 (0x2c) bytes a vertex.
    for (unsigned n = 6; n <= maxVertices_ || buffers.empty();) {
        const unsigned count = n < maxVertices_ ? n : maxVertices_;
        buffers.emplace_back(static_cast<int>(count), kgl::kglCreateDynamicVertexBuffer(count * 0x2c, 0x2c, nullptr));
        n = count * 2;
    }
    if (static_cast<unsigned>(buffers.back().first) < maxVertices_) {
        buffers.emplace_back(static_cast<int>(maxVertices_), kgl::kglCreateDynamicVertexBuffer(maxVertices_ * 0x2c, 0x2c, nullptr));
    }
    primitive = eTriangles;
    useTexture = false;
    (void)fullScreenQuad; // initFullScreenQuad (0x1401feb30) is not ported
}

GLRenderer::~GLRenderer() {
    for (auto& b : buffers) kgl::kglDestroyVertexBuffer(b.second);
}

void GLRenderer::begin(eGLPrimitiveType p, Shader* s) {
    primitive = p;
    shader = s;
    currentIndex = 0;
    tempCounter = 0;
    useTexture = false;
}

void GLRenderer::texCoord2f(float u, float v) {
    texCoord[0] = u;
    texCoord[1] = v;
    useTexture = true;
}

MeshVertex GLRenderer::current(float x, float y, float z) const {
    MeshVertex v;
    v.pos = {x, y, z};
    v.normal = {color.x, color.y, color.z};
    v.texCoord[0] = texCoord[0];
    v.texCoord[1] = texCoord[1];
    // tangent.y and .z keep what the slot held (the array is zeroed once).
    return v;
}

void GLRenderer::vertex3f(float x, float y, float z) {
    if (maxVertices <= static_cast<unsigned>(currentIndex)) {
        std::printf("ERROR! GLRenderer::vertex3f currentIndex> %u\n", static_cast<unsigned>(currentIndex));
        return;
    }
    auto put = [&](const MeshVertex& v) {
        MeshVertex& d = tempBuffer[static_cast<std::size_t>(currentIndex)];
        d.pos = v.pos;
        d.normal = v.normal;
        d.texCoord[0] = v.texCoord[0];
        d.texCoord[1] = v.texCoord[1];
        d.tangent.x = v.tangent.x;
        ++currentIndex;
    };
    if (primitive >= eLines && primitive < eQuads) {
        MeshVertex v = current(x, y, z);
        v.tangent.x = color.w;
        put(v);
        return;
    }
    if (primitive != eQuads) return;
    if (tempCounter == 3) {
        // The fourth corner: (0, 1, 2), (0, 2, this one) — the kept three
        // copied whole (their tangent.y, .z too: zero).
        auto copy = [&](const MeshVertex& v) {
            tempBuffer[static_cast<std::size_t>(currentIndex)] = v;
            ++currentIndex;
        };
        copy(tempVertices[0]);
        copy(tempVertices[1]);
        copy(tempVertices[2]);
        copy(tempVertices[0]);
        copy(tempVertices[2]);
        MeshVertex v = current(x, y, z);
        v.tangent.x = color.w;
        put(v);
        tempCounter = 0;
        return;
    }
    MeshVertex& t = tempVertices[tempCounter];
    t.pos = {x, y, z};
    t.normal = {color.x, color.y, color.z};
    t.texCoord[0] = texCoord[0];
    t.texCoord[1] = texCoord[1];
    t.tangent.x = color.w;
    ++tempCounter;
}

void GLRenderer::end() {
    if (maxVertices < static_cast<unsigned>(currentIndex)) maxVertices = static_cast<unsigned>(currentIndex);
    kgl::KGLVertexBuffer* vb = nullptr;
    for (auto& b : buffers) {
        if (currentIndex <= b.first && b.second != nullptr) {
            vb = b.second;
            break;
        }
    }
    if (vb == nullptr) {
        std::printf("ERROR: Could not find suitable buffer for %d vertices in %d buffers\n", currentIndex, static_cast<int>(buffers.size()));
        for (auto& b : buffers) std::printf("BUFFER: %d v\n", b.first);
        // The original goes on with a null buffer; not followed here.
        return;
    }
    kgl::kglVertexBufferMap(vb, tempBuffer.data(), static_cast<unsigned>(currentIndex) * 0x2c);
    kgl::kglSetVertexBuffer(vb);
    Shader* s = shader;
    if (s == nullptr) {
        if (!useTexture) {
            if (glShader == nullptr) glShader = graphics->getShader("GL");
            s = glShader;
        } else {
            if (glShaderTex == nullptr) glShaderTex = graphics->getShader("GLTextured");
            s = glShaderTex;
        }
    }
    if (s == nullptr) return; // ShaderManager printed the missing program
    graphics->setShader(s);
    graphics->commitShaderChanges();
    // kgl's primitive: eLines → 1 (line list), eLinesStrip → 2 (strip),
    // eTriangles and eQuads → 0 (triangle list); nothing drawn with fewer
    // than 1, 1, 3, 4 vertices.
    unsigned kglPrim = 0;
    switch (primitive) {
    case eLines:
        if (currentIndex < 1) return;
        kglPrim = 1;
        break;
    case eLinesStrip:
        if (currentIndex < 1) return;
        kglPrim = 2;
        break;
    case eTriangles:
        if (currentIndex < 3) return;
        kglPrim = 0;
        break;
    case eQuads:
        if (currentIndex < 4) return;
        kglPrim = 0;
        break;
    }
    kgl::kglSetPrimitiveType(kglPrim);
    kgl::kglDraw(static_cast<unsigned>(currentIndex), 0);
    kgl::kglSetPrimitiveType(0);
}

void GLRenderer::quad(float x, float y, float w, float h, bool textured, Shader* s) {
    primitive = eQuads;
    currentIndex = 0;
    tempCounter = 0;
    useTexture = false;
    shader = s;
    if (textured) texCoord2f(0.0f, 0.0f);
    vertex3f(x, y, 0.0f);
    if (textured) texCoord2f(0.0f, 1.0f);
    vertex3f(x, y + h, 0.0f);
    if (textured) texCoord2f(1.0f, 1.0f);
    vertex3f(x + w, y + h, 0.0f);
    if (textured) texCoord2f(1.0f, 0.0f);
    vertex3f(x + w, y, 0.0f);
    end();
}

void GLRenderer::quadCentred(float cx, float cy, float w, float h, bool textured, Shader* s) {
    primitive = eQuads;
    currentIndex = 0;
    tempCounter = 0;
    const float hh = h * 0.5f; // 0x3f000000
    useTexture = false;
    shader = s;
    const float hw = w * 0.5f;
    if (textured) texCoord2f(0.0f, 0.0f);
    const float top = cy - hh;
    const float left = cx - hw;
    vertex3f(left, top, 0.0f);
    if (textured) texCoord2f(0.0f, 1.0f);
    const float bottom = cy + hh;
    vertex3f(left, bottom, 0.0f);
    if (textured) texCoord2f(1.0f, 1.0f);
    const float right = cx + hw;
    vertex3f(right, bottom, 0.0f);
    if (textured) texCoord2f(1.0f, 0.0f);
    vertex3f(right, top, 0.0f);
    end();
}

void GLRenderer::quadCentredRotated(float cx, float cy, float w, float h, float angle, bool textured, Shader* s) {
    const float hw = w * 0.5f; // 0x3f000000
    const float hh = h * 0.5f;
    const core::mat44f saved = graphics->getWorldMatrix();
    // createFromAxisAngle((0, 0, 1), angle) · translation(cx, cy, 0), then
    // · the current world (two XMMatrixMultiply calls, in the decompiler's
    // order; the operands are not confirmed in the disassembly).
    const core::mat44f r = core::createFromAxisAngle({0.0f, 0.0f, 1.0f}, angle);
    core::mat44f t;
    t.M41 = cx;
    t.M42 = cy;
    graphics->setWorldMatrix(core::mul(core::mul(r, t), saved));
    primitive = eQuads;
    currentIndex = 0;
    tempCounter = 0;
    useTexture = false;
    shader = s;
    if (textured) texCoord2f(0.0f, 0.0f);
    vertex3f(-hw, -hh, 0.0f);
    if (textured) texCoord2f(0.0f, 1.0f);
    vertex3f(-hw, hh, 0.0f);
    if (textured) texCoord2f(1.0f, 1.0f);
    vertex3f(hw, hh, 0.0f);
    if (textured) texCoord2f(1.0f, 0.0f);
    vertex3f(hw, -hh, 0.0f);
    end();
    graphics->setWorldMatrix(saved);
}

} // namespace oac::render
