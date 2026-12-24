#pragma once

// ---------------------------------------------------------------- Client

namespace cl {
namespace mods {

using namespace game;

// ------------------------------------------------------------------ ClickGUI
inline const char* const GUI_BINDS[] = {"Minus+Up", "L3+R3", "Hold Minus"};
struct ClickGUI : Module {
    EnumSetting bind{this, "Bind", 0, GUI_BINDS, 3};
    BoolSetting touch{this, "Touch", true};
    BoolSetting descriptions{this, "Descriptions", true};
    FloatSetting scale{this, "Text Size", 0.7f, 0.5f, 1.0f, 0.05f, 2};
    BoolSetting  animations{this, "Animations", true};
    BoolSetting  dim{this, "Dim World", true};
    BoolSetting  blur{this, "Frosted Backdrop", true}; // frosted/darkened world behind the menu
    ClickGUI() : Module("ClickGUI", CAT_SETTINGS, "This menu. A toggle, X settings, Y reset, ZL search.", false, true, false) {}
};

// -------------------------------------------------------------------- Colors
inline const char* const ACCENTS[] = {"Magenta", "Purple", "Blue", "Cyan", "Green", "Orange", "Red", "Rainbow"};
inline const char* const THEMES[]  = {"Default", "Christmas"};
struct Colors : Module {
    EnumSetting theme{this, "Theme", 0, THEMES, 2};
    EnumSetting accent{this, "Accent", 1, ACCENTS, 8};
    IntSetting  background{this, "Background", 70, 20, 100, 10, "%"};
    BoolSetting snow{this, "Snow", true}; // falling snow in the menu (always on for Christmas)
    Colors() : Module("Colors", CAT_SETTINGS, "Theme, accent colour and menu background.", false, true, false) {}
};

// -------------------------------------------------------------------- Config
struct Config : Module {
    ActionSetting save{this, "Save Now"};
    ActionSetting reset{this, "Reset All"};
    Config() : Module("Config", CAT_SETTINGS, "Settings are saved when you close the menu and when you quit.", false, true, false) {}
    void onPostTick(mc::LocalPlayer*) override;
};

// ----------------------------------------------------------------------- HUD
struct HUD : Module {
    BoolSetting watermark{this, "Watermark", true};
    BoolSetting arrayList{this, "ArrayList", true};
    BoolSetting coords{this, "Coordinates", true};
    BoolSetting direction{this, "Direction", true};
    HUD() : Module("HUD", CAT_SETTINGS, "Watermark, active modules and coordinates on screen.") { enabled = true; }
    void onRender2D() override;
};

inline ClickGUI g_clickGui;
inline Colors   g_colors;
inline Config   g_config;
inline HUD      g_hud;

} // namespace mods

// --------------------------------------------------------------------- colors

inline uint32_t hsvToRgb(float h, float s, float v) {
    h        = fmodf(h, 1.0f) * 6.0f;
    int   i  = (int) h;
    float f  = h - i;
    float p  = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
    float r, g, b;
    switch (i % 6) {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }
    return ((uint32_t) (r * 255) << 16) | ((uint32_t) (g * 255) << 8) | (uint32_t) (b * 255);
}

inline uint32_t lerpRGB(uint32_t a, uint32_t b, float t) {
    t        = t < 0 ? 0 : (t > 1 ? 1 : t);
    int ar = (a >> 16) & 255, ag = (a >> 8) & 255, ab = a & 255;
    int br = (b >> 16) & 255, bg = (b >> 8) & 255, bb = b & 255;
    return ((uint32_t) (ar + (int) ((br - ar) * t)) << 16) | ((uint32_t) (ag + (int) ((bg - ag) * t)) << 8) |
           (uint32_t) (ab + (int) ((bb - ab) * t));
}

inline bool christmasMode() { return mods::g_colors.theme.value == 1; }
inline bool snowOn() { return christmasMode() || mods::g_colors.snow.value; }

// Classic Christmas palette: red primary, green secondary, white highlights.
constexpr uint32_t XMAS_RED   = 0xCB2B2B;
constexpr uint32_t XMAS_GREEN = 0x2E8B3D;
constexpr uint32_t XMAS_WHITE = 0xF2F2F2;

inline uint32_t accentRGB() {
    if (christmasMode()) return XMAS_RED; // stable festive red
    static const uint32_t cols[] = {0xB0167F, 0x7A2BD6, 0x2D6CDF, 0x1FB5C9, 0x2FB34A, 0xE07A1F, 0xD12B2B};
    int a = mods::g_colors.accent;
    if (a == 7) return hsvToRgb((float) (nowMs() % 4000) / 4000.0f, 0.75f, 0.9f);
    return cols[clampi(a, 0, 6)];
}

// A second, contrasting accent (festive green under the Christmas theme).
inline uint32_t accent2RGB() {
    if (christmasMode()) return XMAS_GREEN;
    return accentRGB();
}

inline uint32_t accent(uint8_t alpha = 0xFF) { return ((uint32_t) alpha << 24) | accentRGB(); }

inline uint32_t bgColor() {
    uint32_t a = (uint32_t) (mods::g_colors.background * 255 / 100);
    return (a << 24) | 0x101010;
}

namespace mods {

// ----------------------------------------------------------- Config actions
inline void Config::onPostTick(mc::LocalPlayer*) {
    if (save.take()) {
        g_saveRequested = true;
        notify("VibeClient: settings saved");
    }
    if (reset.take()) {
        for (int i = 0; i < g_moduleCount; i++) {
            Module* m = g_modules[i];
            for (int j = 0; j < m->settingCount; j++) m->settings[j]->reset();
            if (m->toggleable) m->enabled = (m == &g_hud);
        }
        g_saveRequested = true;
        notify("VibeClient: settings reset");
    }
}

// ------------------------------------------------------------------ HUD draw
inline const char* facingName(float yawDeg, const char*& axis) {
    int f = ((int) floorf(yawDeg / 90.0f + 0.5f)) & 3;
    static const char* names[] = {"South", "West", "North", "East"};
    static const char* axes[]  = {"+Z", "-X", "-Z", "+X"};
    axis = axes[f];
    return names[f];
}

inline void HUD::onRender2D() {
    float s = 0.75f;
    char line[96];
    uint32_t acc = accent();

    // ----------------------------------------------------------- logo (top-left)
    if (watermark) {
        float ls = 0.95f;                                   // logo scale
        float vW = draw::textWidth("Vibe", ls);
        float lW = draw::textWidth("VibeClient", ls);
        float lh = 8 * ls;
        // two-tone wordmark: "Vibe" white, "Client" accent
        draw::text("Vibe", 6, 4, 0xFFFFFFFF, ls);
        draw::text("Client", 6 + vW, 4, acc, ls);
        // accent underline that eases in with a moving highlight
        draw::rect(6, 4 + lh + 1.5f, lW, 1.2f, (0xC0u << 24) | (accentRGB() & 0xFFFFFF));
        // host / client pill
        const char* tag = isHost() ? "HOST" : "CLIENT";
        float ts = 0.55f, tw = draw::textWidth(tag, ts);
        float px = 6 + lW + 5, pw = tw + 7, ph = lh - 1;
        draw::rect(px, 4.5f, pw, ph, acc);
        draw::text(tag, px + 3.5f, 4.5f + (ph - 8 * ts) / 2 + 0.5f, 0xFF111111, ts);
    }

    // ----------------------------------------------------- ArrayList (top-right)
    if (arrayList && !gui::isOpen()) {
        Module* list[MAX_MODULES];
        float   widths[MAX_MODULES];
        int     n = 0;
        for (int i = 0; i < g_moduleCount; i++) {
            Module* m = g_modules[i];
            if (!m->enabled || !m->toggleable || m->cat == CAT_CLIENT || m->cat == CAT_SETTINGS) continue;
            char info[32], full[96];
            m->info(info, sizeof(info));
            fmt(full, sizeof(full), info[0] ? "%s %s" : "%s", m->name, info);
            list[n]   = m;
            widths[n] = draw::textWidth(full, s);
            n++;
        }
        for (int i = 1; i < n; i++)
            for (int j = i; j > 0 && widths[j] > widths[j - 1]; j--) {
                float tw = widths[j]; widths[j] = widths[j - 1]; widths[j - 1] = tw;
                Module* tm = list[j]; list[j] = list[j - 1]; list[j - 1] = tm;
            }
        float rh = 8 * s + 3;
        float y  = 4;
        for (int i = 0; i < n; i++) {
            char info[32];
            list[i]->info(info, sizeof(info));
            float    x   = draw::SW - 6 - widths[i];
            uint32_t ac  = christmasMode() ? ((i & 1) ? accent2RGB() : accentRGB()) : accentRGB();
            draw::rect(x - 5, y, widths[i] + 9, rh, 0x96121216);        // soft dark bg
            draw::rect(draw::SW - 1.5f, y, 1.5f, rh, 0xFF000000 | ac);  // accent right bar
            float ty = y + (rh - 8 * s) / 2;
            draw::text(list[i]->name, x, ty, 0xFFFFFFFF, s);
            if (info[0]) {
                float nw = draw::textWidth(list[i]->name, s) + draw::textWidth(" ", s);
                draw::text(info, x + nw, ty, 0xFF000000 | ac, s);
            }
            y += rh + 1;
        }
    }

    // -------------------------------------------------- coords / facing (bot-left)
    const Snapshot& sn = snap();
    float by = draw::SH - 13;
    if ((direction || coords) && sn.valid) {
        if (direction) {
            const char* axis;
            const char* name = facingName(sn.yaw, axis);
            fmt(line, sizeof(line), "%s %s", name, axis);
            draw::rect(4, by - 1, draw::textWidth(line, s) + 6, 8 * s + 3, 0x8A121216);
            draw::rect(4, by - 1, 1.5f, 8 * s + 3, acc);
            draw::text(line, 8, by + 1, 0xFFFFFFFF, s);
            by -= 9 + 2;
        }
        if (coords) {
            fmt(line, sizeof(line), "XYZ %d %d %d", floorToInt(sn.px), floorToInt(sn.py), floorToInt(sn.pz));
            draw::rect(4, by - 1, draw::textWidth(line, s) + 6, 8 * s + 3, 0x8A121216);
            draw::rect(4, by - 1, 1.5f, 8 * s + 3, acc);
            draw::text(line, 8, by + 1, 0xFFFFFFFF, s);
        }
    }
}

} // namespace mods
} // namespace cl
