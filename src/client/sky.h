#pragma once

// ---------------------------------------------------------------------------
// CustomSky image mode. Earlier builds hand-built a raw GX2 texture (crash #1),
// then used the game texture path but still crashed: it submitted the sky
// geometry with NO shader bound and in the wrong primitive mode. The Wii U GPU
// hangs on a textured buffer submit without a shader, so this version mirrors
// the title's own renderSky exactly, the way OpenDiamond / OpenLame do:
//
//   SetupDefaultShaderForDrawTexture()   <-- the missing piece that crashed
//   set sky GL state  ->  push matrix (-200 / x400)
//   bind texture      ->  builder.begin(QUADS) x6 faces  ->  end
//   pop matrix        ->  restore GL state
//
// SD file: sd:/wiiu/vibeclient/sky/sky.png  (an ordinary PNG, decoded by the
// game's own BufferedImage loader). The whole image is mapped onto each cube
// face. Drop a new sky.png to change the sky.
//
// The texture id belongs to one Minecraft instance; if the world/instance
// changes we drop it and rebuild so a stale id is never bound. Fail-safe: if
// the file is missing or any step is off, draw() returns false and the vanilla
// sky is drawn instead.
// ---------------------------------------------------------------------------

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <malloc.h>

#include "trace.h"

namespace cl {
namespace sky {

// Diagnostic: each stage writes one line to sd:/wiiu/vibeclient_log.txt. The
// LAST "sky ..." line in that file is the step that crashed (the line after it
// never got written). Remove once CustomSky is confirmed stable.
inline void T(const char* s, long n = 0x7fffffffL) {
    char buf[64];
    if (n == 0x7fffffffL)
        snprintf(buf, sizeof(buf), "%s", s);
    else
        snprintf(buf, sizeof(buf), "%s%ld", s, n);
    cl::traceWrite(buf);
}

// --- game functions (RPX), addresses shared with OpenDiamond / OpenLame
// BufferedImage::BufferedImage(nullptr, u8* bytes, u32 len) 0x03029A40 (PNG)
// BufferedImage::~ / dispose(bool)                          0x03029B44
// GlStateManager::genTexture() -> int                       0x03124EF8
// Textures::loadTexture(BufferedImage*, int id)             0x0338F694
// Textures::bind(int id)                                    0x0338EE78
// Textures::releaseTexture(int id)                          0x03390CD4
// Minecraft::textures is at Minecraft + 0x100.

inline int   g_texId = 0;
inline bool  g_tried = false;
inline bool  g_ready = false;
inline void* g_owner = nullptr; // the Minecraft instance the texture belongs to

inline void* texturesOf(mc::Minecraft* mc) {
    if (!game::valid(mc)) return nullptr;
    void* t = *(void**) ((char*) mc + 0x100);
    return game::valid(t) ? t : nullptr;
}

// DMA-aligned read (the BufferedImage PNG decoder expects a 0x40-aligned
// buffer, like OpenLame's memalign(0x40) reader). Returns a memalign'd buffer
// the caller frees.
inline uint8_t* readFile(const char* path, uint32_t* out_sz) {
    FILE* f = fopen(path, "rb");
    if (!f) return nullptr;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 8 || sz > 32 * 1024 * 1024) { fclose(f); return nullptr; }
    uint8_t* buf = (uint8_t*) memalign(0x40, (size_t) sz);
    if (!buf) { fclose(f); return nullptr; }
    size_t rd = fread(buf, 1, (size_t) sz, f);
    fclose(f);
    if (rd != (size_t) sz) { free(buf); return nullptr; }
    *out_sz = (uint32_t) sz;
    return buf;
}

// Build the texture from the SD PNG using the game's own loader. Runs inside
// the renderSky hook (GL context live), so genTexture / loadTexture are valid.
inline void load() {
    g_tried = true;
    T("sky load: enter");
    mc::Minecraft* mc = game::minecraft();
    void*          tx = texturesOf(mc);
    if (!tx) { g_tried = false; T("sky load: no textures yet"); return; } // retry next frame

    T("sky load: read file");
    uint32_t sz  = 0;
    uint8_t* buf = readFile("fs:/vol/external01/wiiu/vibeclient/sky/sky.png", &sz);
    if (!buf) { T("sky load: file missing/unreadable"); return; } // no file -> vanilla sky
    T("sky load: file bytes=", (long) sz);

    T("sky load: decode png");
    void* img = code::Func<void*, 0x03029A40, void*, uint8_t*, uint32_t>()(nullptr, buf, sz); // decode PNG
    if (!game::valid(img)) { free(buf); T("sky load: decode failed"); return; }
    T("sky load: img w=", (long) code::Func<int, 0x03029C60, void*>()(img));
    T("sky load: img h=", (long) code::Func<int, 0x03029C68, void*>()(img));

    T("sky load: genTexture");
    int texId = code::Func<int, 0x03124EF8>()(); // GlStateManager::genTexture
    T("sky load: texId=", (long) texId);
    if (texId != 0) {
        T("sky load: loadTexture");
        code::Func<void, 0x0338F694, void*, void*, int>()(tx, img, texId); // Textures::loadTexture
        T("sky load: clamp params");
        // clamp to edge so the cube seams don't bleed (GL_TEXTURE_WRAP_S/T)
        mc::GlStateManager::bindTexture(texId);
        mc::GlStateManager::texParameteri(0x2802, 0x812F);
        mc::GlStateManager::texParameteri(0x2803, 0x812F);
        g_texId = texId;
        g_owner = (void*) mc;
        g_ready = true;
    }
    T("sky load: dispose img");
    code::Func<void, 0x03029B44, void*, bool>()(img, true); // BufferedImage dispose
    free(buf);
    T("sky load: done");
}

inline void unload() {
    if (g_ready && g_texId) {
        void* tx = texturesOf(game::minecraft());
        if (tx) code::Func<void, 0x03390CD4, void*, int>()(tx, g_texId); // releaseTexture
    }
    g_texId = 0;
    g_ready = false;
    g_tried = false;
    g_owner = nullptr;
}

// One cube face = one QUAD. Corner UVs are 0.001 / 0.999 (OpenLame) so the
// clamp doesn't sample past the edge. The whole image maps onto every face.
struct V { float x, y, z, u, v; };
inline const V FACES[24] = {
    {0, 0, 0, 1, 1}, {1, 0, 0, 0, 1}, {1, 1, 0, 0, 0}, {0, 1, 0, 1, 0}, // north
    {0, 0, 0, 0, 1}, {0, 1, 0, 0, 0}, {0, 1, 1, 1, 0}, {0, 0, 1, 1, 1}, // west
    {0, 0, 1, 0, 1}, {1, 0, 1, 1, 1}, {1, 1, 1, 1, 0}, {0, 1, 1, 0, 0}, // south
    {1, 0, 0, 1, 1}, {1, 1, 0, 1, 0}, {1, 1, 1, 0, 0}, {1, 0, 1, 0, 1}, // east
    {0, 1, 0, 1, 1}, {1, 1, 0, 0, 1}, {1, 1, 1, 0, 0}, {0, 1, 1, 1, 0}, // up
    {0, 0, 0, 1, 0}, {1, 0, 0, 0, 0}, {1, 0, 1, 0, 1}, {0, 0, 1, 1, 1}, // down
};

// Draw the custom skybox in place of the vanilla sky. Returns true if it drew
// (so the hook can skip the real renderSky), false if not ready (vanilla sky).
inline bool draw() {
    mc::Minecraft* mc = game::minecraft();
    if (!game::valid(mc)) return false;

    // instance changed (new world) -> the old texture id is meaningless
    if (g_ready && (void*) mc != g_owner) unload();
    if (!g_ready && !g_tried) load();
    if (!g_ready) return false;

    void* tx = texturesOf(mc);
    if (!tx) return false;
    mc::BufferBuilder* b = cl::draw::builder();
    if (!cl::game::valid(b)) return false;

    static bool first = true;
    bool        t     = first; // only trace the first frame, not every frame

    // --- same setup the title's renderSky does (shader FIRST, or the GPU hangs)
    if (t) T("sky draw: shader");
    mc::GlStateManager::setupDefaultShaderForDrawTexture();
    if (t) T("sky draw: gl state");
    mc::GlStateManager::disableLighting();
    mc::GlStateManager::disableFog();
    mc::GlStateManager::disableDepthTest();
    mc::GlStateManager::disableCull();
    mc::GlStateManager::enableTexture();
    mc::GlStateManager::enableBlend();
    mc::GlStateManager::blendFunc(MC_GL_SRC_ALPHA, MC_GL_ONE_MINUS_SRC_ALPHA);
    mc::GlStateManager::color4f(1, 1, 1, 1);
    mc::GlStateManager::depthMask(false);

    if (t) T("sky draw: matrix");
    mc::GlStateManager::pushMatrix();
    mc::GlStateManager::translatef(-200.0f, -200.0f, -200.0f);
    mc::GlStateManager::scalef(400.0f, 400.0f, 400.0f);

    if (t) T("sky draw: bind tex");
    code::Func<void, 0x0338EE78, void*, int>()(tx, g_texId); // Textures::bind

    if (t) T("sky draw: build faces");
    for (int f = 0; f < 6; f++) {
        b->begin(MC_GL_QUADS);
        for (int i = 0; i < 4; i++) {
            const V& p = FACES[f * 4 + i];
            b->vertexUV(p.x, p.y, p.z, p.u, p.v);
        }
        b->end();
    }

    if (t) T("sky draw: restore");
    mc::GlStateManager::popMatrix();

    // --- restore the state renderSky expects on return
    mc::GlStateManager::depthMask(true);
    mc::GlStateManager::enableAlphaTest();
    mc::GlStateManager::alphaFunc(0x204, 0.1f);
    mc::GlStateManager::enableBlend();
    mc::GlStateManager::blendFunc(MC_GL_SRC_ALPHA, MC_GL_ONE_MINUS_SRC_ALPHA);
    mc::GlStateManager::enableCull();
    mc::GlStateManager::enableDepthTest();
    mc::GlStateManager::depthFunc(0x203);
    mc::GlStateManager::enableFog();
    mc::GlStateManager::enableLighting();
    mc::GlStateManager::color4f(1, 1, 1, 1);
    if (t) { T("sky draw: done (first frame ok)"); first = false; }
    return true;
}

} // namespace sky
} // namespace cl
