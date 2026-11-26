// src/render without a GPU (docs/functions/KunosSim.md, "The renderer over
// kgl"): GLRenderer's buffers and its quad expansion, GraphicsManager's
// system constant buffers, matrices and state caching. kgl runs without a
// device here: its buffers and samplers are not made, nothing is drawn.
// The pixels are checked by openasetto against the original's captures.

#include "check.h"
#include "kscommon/path.h"
#include "render/gl_renderer.h"
#include "render/graphics_manager.h"
#include "render/pvs_processor.h"
#include "render/scene.h"

#include <memory>

#include <cmath>
#include <cstring>

using namespace oac;
using namespace oac::render;

namespace {

float at(const CBuffer& cb, int offset) {
    float f = 0.0f;
    cb.get(&f, offset, 4);
    return f;
}

} // namespace

int main() {
    VideoSettings video;
    video.width = 1512;
    video.height = 982;
    GraphicsManager gm(video, RendererFlags{}, "/nonexistent");

    // GLRenderer's buffers: 6, 12, 24, … ≤ max, then max (0x1401fdfe0).
    {
        CHECK(gm.getGL() != nullptr && gm.getGL()->buffers.size() == 4);
        const auto& b = gm.getGL()->buffers;
        CHECK(b[0].first == 6 && b[1].first == 12 && b[2].first == 24 && b[3].first == 32);
        GLRenderer r24(&gm, 24, false);
        CHECK(r24.buffers.size() == 3 && r24.buffers[2].first == 24);
        GLRenderer r5(&gm, 5, false);
        CHECK(r5.buffers.size() == 1 && r5.buffers[0].first == 5);
        GLRenderer* made = gm.createGLRenderer(100);
        CHECK(gm.glRenderers.size() == 1 && gm.glRenderers[0] == made && made->buffers.back().first == 100);
    }

    // vertex3f: a quad's fourth corner closes (0, 1, 2), (0, 2, 3); the
    // colour's rgb in the normal, its alpha in tangent.x (0x1401ffc20).
    {
        GLRenderer gl(&gm, 32, false);
        gl.begin(eQuads);
        gl.color4f(0.1f, 0.2f, 0.3f, 0.4f);
        gl.vertex3f(0, 0, 0);
        gl.vertex3f(0, 10, 0);
        gl.vertex3f(20, 10, 0);
        CHECK(gl.currentIndex == 0 && gl.tempCounter == 3);
        gl.vertex3f(20, 0, 0);
        CHECK(gl.currentIndex == 6 && gl.tempCounter == 0);
        const float xs[6] = {0, 0, 20, 0, 20, 20}, ys[6] = {0, 10, 10, 0, 10, 0};
        for (int i = 0; i < 6; ++i) {
            const MeshVertex& v = gl.tempBuffer[static_cast<std::size_t>(i)];
            CHECK(v.pos.x == xs[i] && v.pos.y == ys[i]);
            CHECK(v.normal.x == 0.1f && v.normal.y == 0.2f && v.normal.z == 0.3f && v.tangent.x == 0.4f);
        }
        CHECK(!gl.useTexture);
        gl.texCoord2f(1.0f, 0.5f);
        CHECK(gl.useTexture);

        // Lines keep their vertices as given; past maxVertices nothing is kept.
        GLRenderer small(&gm, 2, false);
        small.begin(eLines);
        small.vertex3f(1, 2, 0);
        small.vertex3f(3, 4, 0);
        small.vertex3f(5, 6, 0);
        CHECK(small.currentIndex == 2 && small.tempBuffer[1].pos.x == 3.0f);

        // quad(): textured corners (0,0) (0,1) (1,1) (1,0), drawn by end().
        gl.quad(10, 20, 30, 40, true);
        CHECK(gl.currentIndex == 6 && gl.useTexture && gl.primitive == eQuads);
        CHECK(gl.tempBuffer[2].pos.x == 40.0f && gl.tempBuffer[2].pos.y == 60.0f);
        CHECK(gl.tempBuffer[2].texCoord[0] == 1.0f && gl.tempBuffer[2].texCoord[1] == 1.0f);
        CHECK(gl.tempBuffer[5].texCoord[0] == 1.0f && gl.tempBuffer[5].texCoord[1] == 0.0f);
    }

    // initCBuffers (0x140202d20): the four system buffers and cbLighting's
    // defaults.
    {
        const SystemCBuffers& s = gm.sysBuffers;
        CHECK(s.cbCamera.slot == 0 && s.cbCamera.size == 0xe0 && s.cbCamera.isSystem);
        CHECK(s.cbPerObject.slot == 1 && s.cbPerObject.size == 0x40);
        CHECK(s.cbLighting.slot == 2 && s.cbLighting.size == 0xa0);
        CHECK(s.cbShadowMap.slot == 3 && s.cbShadowMap.size == 0xd0);
        CHECK(at(s.cbLighting, 0x00) == 1.0f / std::sqrt(2.0f) && at(s.cbLighting, 0x04) == -at(s.cbLighting, 0x00));
        CHECK(at(s.cbLighting, 0x50) == 2.0f && at(s.cbLighting, 0x84) == 10000.0f && at(s.cbLighting, 0x8c) == 500.0f);
        CHECK(gm.getCBuffer("cbShadowMaps") == &gm.sysBuffers.cbShadowMap && gm.getCBuffer("cbShadowMap") == nullptr);
        CHECK(gm.getCBuffer("cbPerObject") == &gm.sysBuffers.cbPerObject);
    }

    // commit: a touched buffer is uploaded and untouched after.
    {
        CBuffer& cam = gm.sysBuffers.cbCamera;
        cam.commit();
        CHECK(!cam.touched);
        const float one = 1.0f;
        cam.set(&one, 0xd0, 4);
        CHECK(cam.touched && at(cam, 0xd0) == 1.0f);
        gm.commitShaderChanges();
        CHECK(!cam.touched && !gm.sysBuffers.cbLighting.touched);
    }

    // setScreenSpaceMode (0x1402048e0): the projection transposed at
    // cbCamera 0x40; view and world identity; 0x80 the inverse's transpose.
    {
        gm.setScreenSpaceMode();
        const CBuffer& cam = gm.sysBuffers.cbCamera;
        const float W = 1512.0f, H = 982.0f;
        CHECK(at(cam, 0x40) == 2.0f / W);         // M11
        CHECK(at(cam, 0x40 + 0x0c) == -1.0f);      // M41 (W / −W), transposed: row 0, column 3
        CHECK(at(cam, 0x40 + 0x14) == 2.0f / -H);  // M22
        CHECK(at(cam, 0x40 + 0x1c) == 1.0f);       // M42 (H / H)
        CHECK(at(cam, 0x40 + 0x28) == -0.5f);      // M33
        CHECK(at(cam, 0x40 + 0x2c) == 0.5f);       // M43
        CHECK(at(cam, 0x00) == 1.0f && at(cam, 0x14) == 1.0f && at(cam, 0x04) == 0.0f);
        CHECK(at(gm.sysBuffers.cbPerObject, 0x00) == 1.0f && at(gm.sysBuffers.cbPerObject, 0x3c) == 1.0f);
        // (inverse(P))ᵀ: pixel x = (clip x + 1) · W/2, so P⁻¹.M11 = W/2 and
        // P⁻¹.M41 = W/2, stored transposed: 0x80 and 0x80 + 0x0c.
        CHECK(std::fabs(at(cam, 0x80) - W / 2.0f) < 1e-3f);
        CHECK(std::fabs(at(cam, 0x80 + 0x0c) - W / 2.0f) < 1e-3f);
        CHECK(gm.getProjectionMatrix().M22 == 2.0f / -H);
    }

    // setViewport (0x140204ff0): cbLighting 0x54 = 1/w, 0x58 = 1/h.
    {
        gm.setViewport(0, 0, 800, 600);
        CHECK(at(gm.sysBuffers.cbLighting, 0x54) == 1.0f / 800.0f && at(gm.sysBuffers.cbLighting, 0x58) == 1.0f / 600.0f);
        CHECK(gm.sysBuffers.cbLighting.touched);
    }

    // The state cache: reset, the overrideNoMS cull, textures forgotten.
    {
        gm.resetRenderStates();
        CHECK(gm.state.cullMode == eCullFront && gm.state.blendMode == eOpaque && gm.state.depthState == eDepthNormal);
        gm.setBlendMode(eAlphaBlend);
        gm.setDepthMode(eDepthOff);
        CHECK(gm.state.blendMode == eAlphaBlend && gm.state.depthState == eDepthOff);
        gm.state.overrideNoMS = true;
        gm.setCullMode(eCullFront);
        CHECK(gm.state.cullMode == eCullFrontNoMS);
        auto* fake = reinterpret_cast<kgl::KGLTexture*>(&gm); // only compared, never used
        gm.setTexture(0, fake);
        CHECK(gm.state.textures[0] == fake);
        gm.resetRenderStates();
        CHECK(gm.state.textures[0] == nullptr && !gm.state.overrideNoMS && gm.state.shader == nullptr);
    }

    // ShaderManager: no program files → null, with the original's print.
    CHECK(gm.getShader("GL") == nullptr);

    // The scene graph's CPU side (render/scene.h): CameraMeshFilter's pass
    // rules and LOD range, the world-matrix traversal (a mesh keeps its
    // parent's), a material's resource lookup.
    {
        Mesh opaqueMesh("o"), transparentMesh("t");
        transparentMesh.isTransparent = true;
        core::mat44f id;
        CameraMeshFilter op(nullptr, Opaque, 0), tr(nullptr, Transparent, 0), sh(nullptr, Shadowgen, 0);
        CHECK(op.isVisible(opaqueMesh, id) && !op.isVisible(transparentMesh, id));
        CHECK(!tr.isVisible(opaqueMesh, id) && tr.isVisible(transparentMesh, id));
        CHECK(sh.isVisible(opaqueMesh, id)); // Renderable(name) makes a caster (0x14021c260)
        opaqueMesh.castShadows = false;
        CHECK(!sh.isVisible(opaqueMesh, id));
        opaqueMesh.castShadows = true;
        opaqueMesh.layer = 1;
        CHECK(!op.isVisible(opaqueMesh, id));
        opaqueMesh.layer = 0;
        // LOD: the camera 10 m away, fov 80 → factor 1; lodIN 5, lodOUT 20.
        CameraLod cam{{0, 0, 10}, 80.0f, 1.0f};
        CameraMeshFilter lod(&cam, Opaque, 0);
        opaqueMesh.lodIN = 5.0f;
        opaqueMesh.lodOUT = 20.0f;
        CHECK(lod.isVisible(opaqueMesh, id));
        opaqueMesh.lodOUT = 8.0f;
        CHECK(!lod.isVisible(opaqueMesh, id));
        opaqueMesh.lodIN = 11.0f;
        opaqueMesh.lodOUT = 20.0f;
        CHECK(!lod.isVisible(opaqueMesh, id));

        auto root = std::make_unique<Node>("root");
        root->matrix.M41 = 2.0f;
        auto child = std::make_unique<Node>("child");
        child->matrix.M42 = 3.0f;
        auto mesh = std::make_unique<Mesh>("mesh");
        Mesh* meshPtr = mesh.get();
        child->addChild(std::move(mesh));
        Node* childPtr = child.get();
        root->addChild(std::move(child));
        traverseWorldMatrices(*root);
        CHECK(childPtr->matrixWS.M41 == 2.0f && childPtr->matrixWS.M42 == 3.0f);
        CHECK(meshPtr->matrixWS.M41 == 0.0f && meshPtr->matrixWS.M42 == 0.0f); // untouched: needsMatrixWS 0, no children

        Material m("m", &gm);
        m.resources.push_back({5, nullptr, "", "txDiffuse"});
        CHECK(m.getResourceIndex("txDiffuse") == 0 && m.getResourceIndex("txNormal") == -1);
    }

    // BoundingFrustum (bit-exact against acs.exe: tools/frustum_oracle):
    // a camera at the origin looking down −z sees a sphere in front, not
    // one behind; sphere::transform keeps the radius when a scale is 1.
    {
        core::mat44f proj;
        proj.M33 = 100.0f / (0.1f - 100.0f);
        proj.M34 = -1.0f;
        proj.M43 = 0.1f * 100.0f / (0.1f - 100.0f);
        proj.M44 = 0.0f;
        const BoundingFrustum f(proj);
        CHECK(f.intersect({{0, 0, -10}, 1}) && !f.intersect({{0, 0, 10}, 1}) && !f.intersect({{0, 0, -200}, 1}));
        core::mat44f m;
        m.M11 = 2.0f; // scales (2, 1, 1): one is 1 → the radius is kept
        CHECK(transformSphere({{1, 0, 0}, 3}, m).radius == 3.0f && transformSphere({{1, 0, 0}, 3}, m).center.x == 2.0f);
        m.M22 = 3.0f;
        m.M33 = 0.5f; // scales (2, 3, 0.5): the largest
        CHECK(transformSphere({{0, 0, 0}, 3}, m).radius == 9.0f);
    }

    // PvsProcessor::compareDrawCalls: shader, material, modes, buffers by
    // pointer, then a call without a matrix before one with.
    {
        PvsProcessor::DrawCall a, b;
        CHECK(!PvsProcessor::compareDrawCalls(a, b));
        b.hasMatrix = true;
        CHECK(PvsProcessor::compareDrawCalls(a, b) && !PvsProcessor::compareDrawCalls(b, a));
        a.blendMode = eAlphaBlend; // modes before the matrix
        CHECK(PvsProcessor::compareDrawCalls(b, a));
        // begin sets meshCount 0: end over nothing (1.16.4 never submits).
        PvsProcessor p;
        p.begin(nullptr, nullptr, nullptr, PvsRenderMode::Classic, nullptr, nullptr);
        p.end();
        CHECK(p.meshCount() == 0 && p.drawCallCount() == 0);
    }

    // Path::getPath / getFileName (0x140231bc0, 0x140230910): the last '/'
    // or '\\' splits; none, the whole string for both.
    {
        CHECK(ks::Path::getPath("content/cars/x/x.kn5") == "content/cars/x");
        CHECK(ks::Path::getFileName("content/cars/x\\skins/a.dds") == "a.dds");
        CHECK(ks::Path::getPath("a.dds") == "a.dds" && ks::Path::getFileName("a.dds") == "a.dds");
        // ResourceStore::getTexture: a missing file gives an empty Texture
        // and stores nothing.
        ResourceStore store(std::filesystem::temp_directory_path());
        const Texture t = store.getTexture("content/cars/x::missing.dds");
        CHECK(t.kid == nullptr && t.fileName.empty() && store.size() == 0);
    }

    return CHECK_RESULT();
}
