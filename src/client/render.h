#pragma once

// ---------------------------------------------------------------------------
// Drawing through the game's own renderer (GlStateManager / Tesselator /
// Font), the same way CodeLib's DrawHelper does it.
// 2D uses a 640x360 virtual screen. 3D uses world coordinates.
// ---------------------------------------------------------------------------

namespace cl {
namespace draw {

constexpr float SW = 640.0f;
constexpr float SH = 360.0f;

inline mc::Font* font() {
    mc::Minecraft* m = game::minecraft();
    if (!m || !game::valid(m->defaultFonts)) return nullptr;
    return m->defaultFonts;
}

inline mc::BufferBuilder* builder() {
    mc::Tesselator* t = mc::Tesselator::getInstance();
    if (!game::valid(t)) return nullptr;
    mc::BufferBuilder* b = t->getBuilder();
    return game::valid(b) ? b : nullptr;
}

// ---------------------------------------------------------------------- 2D

inline void begin2D() {
    mc::GlStateManager::matrixMode(MC_GL_PROJECTION);
    mc::GlStateManager::pushMatrix();
    mc::GlStateManager::loadIdentity();
    mc::GlStateManager::ortho(0.0, SW, SH, 0.0, -1.0, 3000.0);
    mc::GlStateManager::matrixMode(MC_GL_MODELVIEW);
    mc::GlStateManager::pushMatrix();
    mc::GlStateManager::loadIdentity();
    mc::GlStateManager::disableCull();
    mc::GlStateManager::disableLighting();
    mc::GlStateManager::disableDepthTest();
    mc::GlStateManager::disableFog();
    mc::GlStateManager::enableBlend();
    mc::GlStateManager::blendFunc(MC_GL_SRC_ALPHA, MC_GL_ONE_MINUS_SRC_ALPHA);
    mc::GlStateManager::color4f(1, 1, 1, 1);
}

// restoreDepth: only when drawing from inside the 3D pass. The UI pass runs
// without depth testing (like CodeLib's DrawHelper, which never re-enables it).
inline void end2D(bool restoreDepth) {
    mc::GlStateManager::matrixMode(MC_GL_PROJECTION);
    mc::GlStateManager::popMatrix();
    mc::GlStateManager::matrixMode(MC_GL_MODELVIEW);
    mc::GlStateManager::popMatrix();
    mc::GlStateManager::enableTexture();
    if (restoreDepth) mc::GlStateManager::enableDepthTest();
    mc::GlStateManager::color4f(1, 1, 1, 1);
}

// Filled rectangle, color 0xAARRGGBB
inline void rect(float x, float y, float w, float h, uint32_t argb) {
    mc::BufferBuilder* b = builder();
    if (!b || w <= 0 || h <= 0) return;
    int rgb = (int) (argb & 0xFFFFFF);
    int a   = (int) (argb >> 24);
    mc::GlStateManager::disableTexture();
    // mode 0 = triangle list (CodeLib's drawRoundedBox batches many this way)
    b->begin(0);
    b->color(rgb, a);
    b->vertex(x, y, 0.0f);
    b->vertex(x + w, y, 0.0f);
    b->vertex(x, y + h, 0.0f);
    b->vertex(x + w, y + h, 0.0f);
    b->vertex(x + w, y, 0.0f);
    b->vertex(x, y + h, 0.0f);
    b->end();
}

inline void outline(float x, float y, float w, float h, float t, uint32_t argb) {
    rect(x, y, w, t, argb);
    rect(x, y + h - t, w, t, argb);
    rect(x, y + t, t, h - 2 * t, argb);
    rect(x + w - t, y + t, t, h - 2 * t, argb);
}

inline WStr g_textBuf;

inline void text(const char* s, float x, float y, uint32_t argb, float scale = 1.0f, bool shadow = true) {
    mc::Font* f = font();
    if (!f || !s) return;
    g_textBuf.set(s);
    mc::GlStateManager::enableTexture();
    mc::GlStateManager::pushMatrix();
    mc::GlStateManager::translatef(x, y, 0.0f);
    mc::GlStateManager::scalef(scale, scale, 1.0f);
    if (shadow) f->drawShadow(g_textBuf.ws(), 0, 0, argb);
    else        f->draw(g_textBuf.ws(), 0, 0, argb);
    mc::GlStateManager::popMatrix();
}

inline float textWidth(const char* s, float scale = 1.0f) {
    mc::Font* f = font();
    if (!f || !s) return 0;
    g_textBuf.set(s);
    return (float) f->width(g_textBuf.ws()) * scale;
}

inline void textCentered(const char* s, float cx, float y, uint32_t argb, float scale = 1.0f) {
    text(s, cx - textWidth(s, scale) / 2.0f, y, argb, scale);
}

inline void textRight(const char* s, float rightX, float y, uint32_t argb, float scale = 1.0f) {
    text(s, rightX - textWidth(s, scale), y, argb, scale);
}

// ---------------------------------------------------------------------- 3D

inline void begin3D(bool throughWalls) {
    mc::GlStateManager::disableCull();
    mc::GlStateManager::disableLighting();
    mc::GlStateManager::disableTexture();
    mc::GlStateManager::disableFog();
    mc::GlStateManager::enableBlend();
    mc::GlStateManager::blendFunc(MC_GL_SRC_ALPHA, MC_GL_ONE_MINUS_SRC_ALPHA);
    mc::GlStateManager::color4f(1, 1, 1, 1);
    if (throughWalls) mc::GlStateManager::disableDepthTest();
    else              mc::GlStateManager::enableDepthTest();
}

inline void end3D() {
    mc::GlStateManager::enableDepthTest();
    mc::GlStateManager::enableTexture();
    mc::GlStateManager::disableBlend();
    mc::GlStateManager::enableCull();
    mc::GlStateManager::lineWidth(1.0f);
    mc::GlStateManager::color4f(1, 1, 1, 1);
}

// Vertices in world coordinates (BufferBuilder subtracts the camera position)
inline void wv(mc::BufferBuilder* b, double x, double y, double z) {
    b->vertex((float) x, (float) y, (float) z, true);
}

inline void boxOutline(double x1, double y1, double z1, double x2, double y2, double z2, uint32_t rgb, int alpha, float width = 2.0f) {
    mc::BufferBuilder* b = builder();
    if (!b) return;
    mc::GlStateManager::lineWidth(width);
    b->begin(MC_GL_LINES);
    b->color((int) rgb, alpha);
    // bottom
    wv(b, x1, y1, z1); wv(b, x2, y1, z1);
    wv(b, x2, y1, z1); wv(b, x2, y1, z2);
    wv(b, x2, y1, z2); wv(b, x1, y1, z2);
    wv(b, x1, y1, z2); wv(b, x1, y1, z1);
    // top
    wv(b, x1, y2, z1); wv(b, x2, y2, z1);
    wv(b, x2, y2, z1); wv(b, x2, y2, z2);
    wv(b, x2, y2, z2); wv(b, x1, y2, z2);
    wv(b, x1, y2, z2); wv(b, x1, y2, z1);
    // sides
    wv(b, x1, y1, z1); wv(b, x1, y2, z1);
    wv(b, x2, y1, z1); wv(b, x2, y2, z1);
    wv(b, x2, y1, z2); wv(b, x2, y2, z2);
    wv(b, x1, y1, z2); wv(b, x1, y2, z2);
    b->end();
}

inline void boxFilled(double x1, double y1, double z1, double x2, double y2, double z2, uint32_t rgb, int alpha) {
    xf::GUI::DrawHelper::DisplayBox3D((float) x1, (float) y1, (float) z1,
                                      (float) (x2 - x1), (float) (y2 - y1), (float) (z2 - z1),
                                      (int) rgb, alpha, true);
}

inline void line(double x1, double y1, double z1, double x2, double y2, double z2, uint32_t rgb, int alpha, float width = 1.5f) {
    mc::BufferBuilder* b = builder();
    if (!b) return;
    mc::GlStateManager::lineWidth(width);
    b->begin(MC_GL_LINES);
    b->color((int) rgb, alpha);
    wv(b, x1, y1, z1);
    wv(b, x2, y2, z2);
    b->end();
}

} // namespace draw
} // namespace cl
