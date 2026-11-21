#pragma once

// KunosSim's GLRenderer (acs.pdb, 0x110 bytes): immediate-mode drawing —
// begin, colour, texture coordinate, vertices, end — into dynamic kgl
// vertex buffers, drawn with the GL / GLTextured programs
// (docs/functions/KunosSim.md).

#include "core/math.h"
#include "kgl/kgl.h"

#include <utility>
#include <vector>

namespace oac::render {

class GraphicsManager;
class Shader;

// eGLPrimitiveType (acs.pdb).
enum eGLPrimitiveType { eLines = 0, eLinesStrip = 1, eTriangles = 2, eQuads = 3 };

// MeshVertex (acs.pdb, 0x2c bytes): GLRenderer puts the colour's rgb in
// the normal and its alpha in tangent.x (vertex3f 0x1401ffc20).
struct MeshVertex {
    core::vec3f pos;      // 0x0
    core::vec3f normal;   // 0xc
    float texCoord[2]{};  // 0x18
    core::vec3f tangent;  // 0x20
};
static_assert(sizeof(MeshVertex) == 0x2c);

class GLRenderer {
public:
    // GLRenderer(graphics, maxVertices, fullScreenQuad) (0x1401fdfe0): a
    // vertex array of maxVertices; dynamic buffers of 6, 12, 24, … vertices
    // (each twice the last, while ≤ maxVertices), then one of maxVertices
    // when the last is smaller. The full-screen quad (initFullScreenQuad
    // 0x1401feb30) is not ported: `fullScreenQuad` must be false.
    GLRenderer(GraphicsManager* graphics, unsigned maxVertices, bool fullScreenQuad);
    ~GLRenderer();
    GLRenderer(const GLRenderer&) = delete;
    GLRenderer& operator=(const GLRenderer&) = delete;

    // begin(primitive, shader) (0x1401fe800): no vertices, no texture.
    void begin(eGLPrimitiveType primitive, Shader* shader = nullptr);
    // color3f (0x1401fe820): alpha 1. color4f (0x1401fe840, 0x1401fe850).
    void color3f(float r, float g, float b) { color = {r, g, b, 1.0f}; }
    void color4f(float r, float g, float b, float a) { color = {r, g, b, a}; }
    // texCoord2f (0x1401ffbf0): textured from now on.
    void texCoord2f(float u, float v);
    // vertex3f (0x1401ffc20): one vertex in the current colour and texture
    // coordinate; for eQuads every fourth closes a quad as two triangles
    // (0, 1, 2), (0, 2, 3). Past maxVertices: an error print, nothing kept.
    void vertex3f(float x, float y, float z);
    // end() (0x1401fe870): the vertices into the first buffer big enough,
    // the shader (begin's, else GL or GLTextured by useTexture), the system
    // buffers committed, then drawn as lines, a line strip or triangles —
    // nothing when there are too few vertices for one.
    void end();

    // quad(x, y, w, h, textured, shader) (0x1401ff420): corners (x, y),
    // (x, y + h), (x + w, y + h), (x + w, y), texture (0,0) (0,1) (1,1)
    // (1,0) when textured; drawn.
    void quad(float x, float y, float w, float h, bool textured, Shader* shader = nullptr);
    // quadCentred(cx, cy, w, h, textured, shader) (0x1401ff540).
    void quadCentred(float cx, float cy, float w, float h, bool textured, Shader* shader = nullptr);
    // quadCentredRotated(cx, cy, w, h, angle, textured, shader)
    // (0x1401ff6b0): the world matrix becomes rotation about z ·
    // translation (cx, cy) · the current world for the quad (±w/2, ±h/2),
    // then is put back.
    void quadCentredRotated(float cx, float cy, float w, float h, float angle, bool textured, Shader* shader = nullptr);

    std::vector<std::pair<int, kgl::KGLVertexBuffer*>> buffers; // 0x8: (vertex count, buffer)
    int currentIndex = 0;                                      // 0x20
    GraphicsManager* graphics = nullptr;                       // 0x28
    eGLPrimitiveType primitive = eTriangles;                   // 0x30
    struct {
        float x = 0, y = 0, z = 0, w = 0;
    } color;                                                   // 0x34
    bool useTexture = false;                                   // 0x44
    float texCoord[2]{};                                       // 0x48
    Shader* shader = nullptr;                                  // 0x50
    void* fullQuadIB = nullptr;                                // 0x58: not ported
    void* fullQuadVB = nullptr;                                // 0x60: not ported
    Shader* glShader = nullptr;                                // 0x68
    Shader* glShaderTex = nullptr;                             // 0x70
    unsigned tempCounter = 0;                                  // 0x78
    MeshVertex tempVertices[3]{};                              // 0x7c
    std::vector<MeshVertex> tempBuffer;                        // 0x100
    unsigned maxVertices = 0;                                  // 0x108

private:
    MeshVertex current(float x, float y, float z) const;
};

} // namespace oac::render
