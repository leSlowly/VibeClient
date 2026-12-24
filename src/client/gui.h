#pragma once

// ---------------------------------------------------------------------------
// ClickGUI: a gamepad-friendly sidebar + panel menu. Left column = categories,
// right panel = the selected category's modules. Built for the GamePad: big
// rows, one category at a time, clear focus.
//
//   Category list (left):
//     D-Pad up / down        choose a category
//     A  or  D-Pad right     step into the module list
//     L / R                  previous / next category
//     B                      close
//   Module list (right):
//     D-Pad up / down        choose a module / setting
//     A                      toggle the module / run a setting action
//     X                      open / close a module's settings
//     D-Pad left  or  B      back to the category list
//     D-Pad left / right     change the selected setting's value
//     Y                      reset the selected setting
//     L / R                  previous / next category
//   Any time:  +  open / close,  ZL  search,  touch the GamePad screen.
// ---------------------------------------------------------------------------

namespace cl {
namespace gui {

using mods::g_clickGui;

inline volatile bool g_open = false;
inline int  g_col = 1, g_row = 0;    // g_col = category, g_row = row in the panel
inline int  g_focus = 0;             // 0 = category list, 1 = module panel
inline bool g_expanded[MAX_MODULES] = {};
inline float g_scroll[CAT_COUNT]    = {};

// animation state (render thread)
inline float    g_openAnim = 0.0f;                // 0 closed .. 1 open
inline float    g_onAnim[MAX_MODULES]  = {};      // enabled fill per module
inline float    g_expAnim[MAX_MODULES] = {};      // settings fade per module
inline float    g_selX = -1, g_selY = -1, g_selH = 0; // gliding selection bar
inline uint64_t g_lastFrame = 0;
inline float    g_alpha = 1.0f;                   // current draw alpha

// search
inline char          g_query[32]   = {};
inline volatile bool g_kbRequest   = false;
inline volatile bool g_kbReopen    = false;

// touch slider drag
inline int g_dragModule = -1, g_dragSetting = -1, g_dragCol = -1;

bool isOpen() { return g_open; }
bool visible() { return g_open || g_openAnim > 0.01f; }

// Opens only inside a world: elsewhere the menu isn't drawn and would just
// swallow the controller.
void toggle() {
    if (!g_open && !inWorldNow()) return;
    g_open = !g_open;
    if (!g_open) g_saveRequested = true;
    g_dragModule = -1;
}

inline void forceClose() {
    if (g_open) toggle();
    g_openAnim = 0.0f;
}

inline bool animations() { return g_clickGui.animations; }

// ------------------------------------------------------------------- layout
constexpr float WIN_W   = 480.0f;
constexpr float WIN_H   = 300.0f;
constexpr float WIN_X   = (draw::SW - WIN_W) / 2.0f; // 80
constexpr float WIN_Y   = 32.0f;
constexpr float TITLE_H = 20.0f;
constexpr float SIDE_W  = 118.0f;              // category sidebar width
constexpr float TOP     = WIN_Y + TITLE_H;     // content top (panel rows start here)
constexpr float BOTTOM  = WIN_Y + WIN_H;       // content bottom
constexpr float PANEL_X = WIN_X + SIDE_W;
constexpr float PANEL_W = WIN_W - SIDE_W;
constexpr float ROW_X   = PANEL_X + 2.0f;      // left edge of a panel row
constexpr float ROW_W   = PANEL_W - 4.0f;      // width of a panel row
constexpr float SEARCH_W = 150.0f;

inline float textScale() { return clampf(g_clickGui.scale, 0.5f, 1.0f); }
inline float moduleRowH() { return 8.0f * textScale() + 8.0f; }
inline float settingRowH() { return 8.0f * textScale() * 0.9f + 7.0f; }

struct Row {
    int module;  // index into g_modules
    int setting; // -1 = the module itself
};
constexpr int MAX_ROWS = 96;

inline float rowH(const Row& r) { return r.setting < 0 ? moduleRowH() : settingRowH(); }

// --------------------------------------------------- category visibility
// (kept as a hook: everything is shown now, but the panel / nav still route
// through this so a category could be hidden again later.)
inline bool colHidden(int) { return false; }
inline int shownCols() {
    int n = 0;
    for (int c = 0; c < CAT_COUNT; c++) if (!colHidden(c)) n++;
    return n;
}
inline int colSlot(int c) { // on-screen row of a category in the sidebar
    int s = 0;
    for (int k = 0; k < c; k++) if (!colHidden(k)) s++;
    return s;
}
inline int firstShownCol() {
    for (int c = 0; c < CAT_COUNT; c++) if (!colHidden(c)) return c;
    return 0;
}
inline void fixCol() {
    if (g_col < 0 || g_col >= CAT_COUNT || colHidden(g_col)) { g_col = firstShownCol(); g_row = 0; }
}

// ------------------------------------------------------------------ search
inline char lowerc(char c) { return (c >= 'A' && c <= 'Z') ? (char) (c + 32) : c; }

inline bool matches(const char* name) {
    if (!g_query[0]) return true;
    for (const char* s = name; *s; s++) {
        int i = 0;
        while (g_query[i] && s[i] && lowerc(s[i]) == lowerc(g_query[i])) i++;
        if (!g_query[i]) return true;
    }
    return false;
}

inline int buildRows(int col, Row* rows) {
    int n = 0;
    for (int i = 0; i < g_moduleCount && n < MAX_ROWS; i++) {
        Module* m = g_modules[i];
        if (m->cat != col || m->hidden || !matches(m->name)) continue;
        rows[n++] = {i, -1};
        if (g_expanded[i])
            for (int s = 0; s < m->settingCount && n < MAX_ROWS; s++) rows[n++] = {i, s};
    }
    return n;
}

inline int enabledCount(int col) {
    int n = 0;
    for (int i = 0; i < g_moduleCount; i++)
        if (g_modules[i]->cat == col && !g_modules[i]->hidden && g_modules[i]->toggleable && g_modules[i]->enabled)
            n++;
    return n;
}

// y of every panel row (scrolled) so `keep` stays visible; returns content height.
inline float rowPositions(int col, const Row* rows, int n, float* ys, int keep) {
    float y = TOP;
    for (int i = 0; i < n; i++) {
        ys[i] = y;
        y += rowH(rows[i]);
    }
    float scroll = g_scroll[col];
    if (keep >= 0 && keep < n) {
        float top = ys[keep] - scroll, bottom = top + rowH(rows[keep]);
        if (bottom > BOTTOM) scroll += bottom - BOTTOM;
        if (top < TOP) scroll -= TOP - top;
    }
    float contentEnd = y;
    if (contentEnd - scroll < BOTTOM) scroll = contentEnd - BOTTOM;
    if (scroll < 0) scroll = 0;
    g_scroll[col] = scroll;
    for (int i = 0; i < n; i++) ys[i] -= scroll;
    return contentEnd - TOP;
}

// ------------------------------------------------------------------ actions
inline void clampCursor() {
    Row rows[MAX_ROWS];
    int n = buildRows(g_col, rows);
    if (g_row >= n) g_row = n - 1;
    if (g_row < 0) g_row = 0;
}

inline void moveCategory(int dir) {
    for (int step = 1; step <= CAT_COUNT; step++) {
        int c = (g_col + dir * step + CAT_COUNT * 2) % CAT_COUNT;
        if (!colHidden(c)) { g_col = c; break; }
    }
    g_row = 0;
    clampCursor();
}

inline void collapseTo(Row* rows, int n, int moduleIndex) {
    g_expanded[moduleIndex] = false;
    for (int i = 0; i < n; i++)
        if (rows[i].module == moduleIndex && rows[i].setting < 0) g_row = i;
    clampCursor();
}

inline void activate(const Row& r) {
    Module* m = g_modules[r.module];
    if (r.setting < 0) {
        if (m->toggleable) m->toggle();
        else if (m->settingCount > 0) g_expanded[r.module] = !g_expanded[r.module];
        return;
    }
    Setting* s = m->settings[r.setting];
    s->press();
    // pressing an action (e.g. "Add Here") on a module that is off turns it on
    if (s->kind() == SK_ACTION && m->toggleable && !m->enabled) m->setEnabled(true);
}

// 0..1 position of a numeric setting
inline float sliderFrac(Setting* s) {
    if (s->kind() == SK_INT) {
        IntSetting* i = (IntSetting*) s;
        return i->max > i->min ? (float) (i->value - i->min) / (float) (i->max - i->min) : 0.0f;
    }
    if (s->kind() == SK_FLOAT) {
        FloatSetting* f = (FloatSetting*) s;
        return f->max > f->min ? (f->value - f->min) / (f->max - f->min) : 0.0f;
    }
    return 0.0f;
}

inline void setSliderFrac(Setting* s, float frac) {
    frac = clampf(frac, 0.0f, 1.0f);
    if (s->kind() == SK_INT) {
        IntSetting* i = (IntSetting*) s;
        float v       = i->min + frac * (float) (i->max - i->min);
        int   steps   = (int) roundf((v - i->min) / (float) i->step);
        i->value      = clampi(i->min + steps * i->step, i->min, i->max);
    } else if (s->kind() == SK_FLOAT) {
        FloatSetting* f = (FloatSetting*) s;
        float v         = f->min + frac * (f->max - f->min);
        v               = roundf(v / f->step) * f->step;
        f->value        = clampf(v, f->min, f->max);
    }
}

inline bool isNumeric(Setting* s) { return s->kind() == SK_INT || s->kind() == SK_FLOAT; }

// first category with results after a search; steps focus into the panel
inline void jumpToResults() {
    Row rows[MAX_ROWS];
    if (buildRows(g_col, rows) > 0) {
        g_focus = 1;
        clampCursor();
        return;
    }
    for (int c = 0; c < CAT_COUNT; c++)
        if (!colHidden(c) && buildRows(c, rows) > 0) {
            g_col   = c;
            g_row   = 0;
            g_focus = 1;
            return;
        }
}

// The software keyboard needs the controller, so the menu steps aside while
// it is up and comes back when it is done.
inline int searchKeyboardDone(void*, bool) {
    mc::CInput* in = mc::CInput::GetInput();
    if (game::valid(in)) {
        wchar_t buf[33];
        memset(buf, 0, sizeof(buf));
        in->GetText(buf, 32);
        int n = 0;
        for (int i = 0; i < 31 && buf[i]; i++)
            if (buf[i] >= 32 && buf[i] < 127) g_query[n++] = (char) buf[i];
        g_query[n] = 0;
    }
    g_kbReopen = true;
    return 0;
}

inline void requestSearch() {
    g_kbRequest  = true;
    g_open       = false; // give the controller to the keyboard
    g_dragModule = -1;
}

// Called from the client tick (game thread).
inline void serviceKeyboard() {
    if (g_kbRequest) {
        g_kbRequest    = false;
        mc::CInput* in = mc::CInput::GetInput();
        if (game::valid(in))
            in->RequestKeyboard(L"", L"", 0, 31, searchKeyboardDone, nullptr, mc::CInput::KeyboardMode::FULL);
        else
            g_kbReopen = true;
    }
    if (g_kbReopen && inWorldNow()) {
        g_kbReopen = false;
        g_open     = true;
        jumpToResults();
    }
}

// --------------------------------------------------------------- draw helpers
inline uint32_t A(uint32_t argb) {
    uint32_t a = (uint32_t) ((float) (argb >> 24) * g_alpha);
    return (a << 24) | (argb & 0xFFFFFF);
}

inline uint32_t mix(uint32_t c1, uint32_t c2, float t) {
    t = clampf(t, 0.0f, 1.0f);
    uint32_t out = 0;
    for (int sh = 0; sh <= 24; sh += 8) {
        float a = (float) ((c1 >> sh) & 0xFF), b = (float) ((c2 >> sh) & 0xFF);
        out |= ((uint32_t) (a + (b - a) * t) & 0xFF) << sh;
    }
    return out;
}

inline uint32_t darker(uint32_t argb, float f) {
    uint32_t r = (uint32_t) (((argb >> 16) & 0xFF) * f), g = (uint32_t) (((argb >> 8) & 0xFF) * f),
             b = (uint32_t) ((argb & 0xFF) * f);
    return (argb & 0xFF000000) | (r << 16) | (g << 8) | b;
}

inline void rectA(float x, float y, float w, float h, uint32_t argb) {
    if (g_alpha > 0.01f) draw::rect(x, y, w, h, A(argb));
}

inline void textA(const char* s, float x, float y, uint32_t argb, float scale) {
    if (g_alpha < 0.06f) return;
    draw::text(s, x, y, A(argb), scale);
}

inline float fit(const char* s, float scale, float maxW) {
    float w = draw::textWidth(s, scale);
    return (w > maxW && w > 0) ? scale * maxW / w : scale;
}

inline float approach(float cur, float target, float dt, float ms) {
    if (!animations()) return target;
    float k = 1.0f - expf(-dt / ms);
    return cur + (target - cur) * k;
}

inline float keyHint(float x, float y, const char* key, const char* label, float s) {
    float kw = draw::textWidth(key, s) + 4;
    rectA(x, y - 1, kw, 8 * s + 2, 0xFF3A3A3A);
    draw::outline(x, y - 1, kw, 8 * s + 2, 0.5f, A(0xFF6A6A6A));
    textA(key, x + 2, y, 0xFFFFFFFF, s);
    float lw = draw::textWidth(label, s);
    textA(label, x + kw + 3, y, 0xFFB0B0B0, s);
    return kw + 3 + lw + 8;
}

inline float sidebarRowH() {
    int nc = shownCols();
    if (nc < 1) nc = 1;
    return (BOTTOM - TOP) / (float) nc;
}

// ------------------------------------------------------------------- input
inline void onSidebarInput(uint32_t nav, uint32_t pressed, int rowsInPanel) {
    if (nav & input::UP) moveCategory(-1);
    if (nav & input::DOWN) moveCategory(1);
    if (((nav & input::RIGHT) || (pressed & input::A)) && rowsInPanel > 0) {
        g_focus = 1;
        g_row   = 0;
    }
    if (pressed & input::B) toggle();
}

inline void onPanelInput(uint32_t nav, uint32_t pressed, Row* rows, int n) {
    if (n == 0) { g_focus = 0; return; }
    if (nav & input::UP) g_row = (g_row > 0) ? g_row - 1 : n - 1;
    if (nav & input::DOWN) g_row = (g_row < n - 1) ? g_row + 1 : 0;
    Row cur = rows[clampi(g_row, 0, n - 1)];
    Module* m = g_modules[cur.module];
    if (cur.setting < 0) {
        // on a module row
        if (nav & input::LEFT) { g_focus = 0; return; }
        if (pressed & input::A) activate(cur);
        if (pressed & input::X) {
            if (m->settingCount > 0) g_expanded[cur.module] = !g_expanded[cur.module];
        }
        if (pressed & input::B) { g_focus = 0; return; }
    } else {
        // on a setting row
        if (nav & (input::LEFT | input::RIGHT)) m->settings[cur.setting]->change((nav & input::LEFT) ? -1 : 1);
        if (pressed & input::A) activate(cur);
        if (pressed & input::Y) m->settings[cur.setting]->reset();
        if (pressed & (input::B | input::X)) collapseTo(rows, n, cur.module);
    }
}

void onInput(uint32_t pressed, uint32_t held, uint32_t repeat, bool tapped, bool touching, float tx, float ty) {
    (void) held;
    fixCol();
    Row rows[MAX_ROWS];
    int n = buildRows(g_col, rows);
    clampCursor();
    uint32_t nav = pressed | repeat;

    // global
    if (pressed & input::PLUS) { toggle(); return; }
    if (pressed & input::ZL) { requestSearch(); return; }
    if (pressed & input::L) { moveCategory(-1); if (g_focus == 1) clampCursor(); }
    if (pressed & input::R) { moveCategory(1); if (g_focus == 1) clampCursor(); }

    if (g_focus == 0) onSidebarInput(nav, pressed, n);
    else onPanelInput(nav, pressed, rows, n);

    // --------------------------------------------------------------- touch
    if (!g_clickGui.touch) return;

    // dragging a slider
    if (touching && !tapped && g_dragModule >= 0) {
        Setting* s = g_modules[g_dragModule]->settings[g_dragSetting];
        setSliderFrac(s, (tx - (ROW_X + 4)) / (ROW_W - 8));
        return;
    }
    if (!touching) g_dragModule = -1;
    if (!tapped) return;

    // search box (top-right of the title bar)
    float searchX = WIN_X + WIN_W - SEARCH_W - 6;
    if (ty >= WIN_Y + 3 && ty <= WIN_Y + TITLE_H - 3 && tx >= searchX && tx <= searchX + SEARCH_W) {
        requestSearch();
        return;
    }

    // category sidebar
    if (tx >= WIN_X && tx < PANEL_X && ty >= TOP && ty < BOTTOM) {
        float rh  = sidebarRowH();
        int   slot = (int) ((ty - TOP) / rh);
        int   seen = 0;
        for (int c = 0; c < CAT_COUNT; c++) {
            if (colHidden(c)) continue;
            if (seen == slot) { g_col = c; g_focus = 1; g_row = 0; clampCursor(); return; }
            seen++;
        }
        return;
    }

    // module panel
    if (tx >= PANEL_X && tx < PANEL_X + PANEL_W && ty >= TOP && ty < BOTTOM) {
        float ys[MAX_ROWS];
        rowPositions(g_col, rows, n, ys, -1);
        for (int i = 0; i < n; i++) {
            float h = rowH(rows[i]);
            if (ty < ys[i] || ty > ys[i] + h || ys[i] < TOP - 0.5f) continue;
            g_focus = 1;
            g_row   = i;
            Module* m = g_modules[rows[i].module];
            if (rows[i].setting < 0) {
                if (tx > PANEL_X + PANEL_W - 16 && m->settingCount > 0)
                    g_expanded[rows[i].module] = !g_expanded[rows[i].module];
                else
                    activate(rows[i]);
            } else {
                Setting* s = m->settings[rows[i].setting];
                if (isNumeric(s)) {
                    g_dragModule  = rows[i].module;
                    g_dragSetting = rows[i].setting;
                    g_dragCol     = g_col;
                    setSliderFrac(s, (tx - (ROW_X + 4)) / (ROW_W - 8));
                } else if (s->kind() == SK_ENUM) {
                    s->change(tx < PANEL_X + PANEL_W / 2 ? -1 : 1);
                } else {
                    activate(rows[i]);
                }
            }
            return;
        }
    }
}

// ------------------------------------------------------------------- render
// ---------------------------------------------------------------------- snow
// Light festive snow for the menu backdrop (Christmas theme, or the Snow
// setting). Cheap: a fixed pool of flakes drifting down and wrapping around.
namespace snow {
constexpr int N = 70;
struct Flake { float x, y, vy, vx, r, phase; };
inline Flake    g_f[N];
inline bool     g_seeded = false;
inline uint32_t g_rng    = 0x1234567u;
inline float    frand() {
    g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5;
    return (float) (g_rng & 0xFFFFFF) / (float) 0xFFFFFF;
}
inline void seed() {
    for (int i = 0; i < N; i++) {
        g_f[i].x = frand() * draw::SW; g_f[i].y = frand() * draw::SH;
        g_f[i].vy = 10.0f + frand() * 22.0f; g_f[i].vx = (frand() - 0.5f) * 8.0f;
        g_f[i].r = 0.7f + frand() * 1.6f; g_f[i].phase = frand() * 6.2831853f;
    }
    g_seeded = true;
}
inline void drawFall(float dt, float alpha) {
    if (!g_seeded) seed();
    float d = dt / 1000.0f;
    for (int i = 0; i < N; i++) {
        Flake& f = g_f[i];
        f.y += f.vy * d;
        f.x += f.vx * d + sinf((float) nowMs() / 700.0f + f.phase) * 5.0f * d;
        if (f.y > draw::SH + 2) { f.y = -2; f.x = frand() * draw::SW; }
        if (f.x < -2) f.x = draw::SW; else if (f.x > draw::SW + 2) f.x = 0;
        uint32_t a = (uint32_t) clampf(alpha * (0.35f + 0.5f * (f.r / 2.3f)) * 230.0f, 0.0f, 255.0f);
        draw::rect(f.x, f.y, f.r, f.r, (a << 24) | 0xFFFFFF);
    }
}
} // namespace snow

inline void drawSidebar(float dt, uint32_t acc, float s) {
    (void) dt;
    float rh = sidebarRowH();
    rectA(WIN_X, TOP, SIDE_W, BOTTOM - TOP, 0xC0141414);
    rectA(PANEL_X - 1.0f, TOP, 1.0f, BOTTOM - TOP, (0x90u << 24) | (acc & 0xFFFFFF));
    int slot = 0;
    for (int c = 0; c < CAT_COUNT; c++) {
        if (colHidden(c)) continue;
        float y        = TOP + slot * rh;
        bool  sel      = c == g_col;
        bool  focused  = sel && g_focus == 0;
        if (sel) {
            uint32_t selC = christmasMode() ? accent2RGB() : (acc & 0xFFFFFF); // green on the Christmas theme
            rectA(WIN_X, y, SIDE_W, rh, focused ? ((0xE0u << 24) | (selC & 0xFFFFFF)) : 0x50FFFFFF);
            rectA(WIN_X, y, 2.0f, rh, focused ? 0xFFFFFFFF : (0xFF000000 | selC));
        }
        float ns = fit(CATEGORY_NAMES[c], s * 1.05f, SIDE_W - 26);
        textA(CATEGORY_NAMES[c], WIN_X + 8, y + (rh - 8 * ns) / 2, sel ? 0xFFFFFFFF : 0xFFC0C0C0, ns);
        int on = enabledCount(c);
        if (on > 0) {
            char badge[8];
            fmt(badge, sizeof(badge), "%d", on);
            float bs = s * 0.8f;
            textA(badge, WIN_X + SIDE_W - 6 - draw::textWidth(badge, bs), y + (rh - 8 * bs) / 2,
                  sel ? 0xFFFFFFFF : (0xFF000000 | acc), bs);
        }
        slot++;
    }
}

inline void render() {
    // ---------------------------------------------------------- timing
    uint64_t now = nowMs();
    float    dt  = g_lastFrame ? (float) (now - g_lastFrame) : 16.0f;
    dt           = clampf(dt, 0.0f, 100.0f);
    g_lastFrame  = now;

    float target = g_open ? 1.0f : 0.0f;
    if (!animations()) g_openAnim = target;
    else if (g_open) g_openAnim = fminf(1.0f, g_openAnim + dt / 160.0f);
    else g_openAnim = fmaxf(0.0f, g_openAnim - dt / 120.0f);
    if (g_openAnim <= 0.0f) {
        g_selY = -1;
        return;
    }
    float open = 1.0f - (1.0f - g_openAnim) * (1.0f - g_openAnim) * (1.0f - g_openAnim); // ease out

    float s = textScale();
    char  buf[64];
    Row   rows[MAX_ROWS];
    float ys[MAX_ROWS];
    if (g_open) { fixCol(); clampCursor(); }

    const char* footerTitle = nullptr;
    const char* footer      = nullptr;
    char        footerBuf[160];
    bool        footerHost = false;
    uint32_t    acc        = accent();

    // ------------------------------------------------------- backdrop
    g_alpha = open;
    if (g_clickGui.dim) {
        // frosted/darkened world. True gaussian blur needs framebuffer access we
        // don't have, so this is a stylised frost: a deep dim, a faint accent
        // wash for depth, and a soft top/bottom vignette.
        float frost = g_clickGui.blur ? 1.0f : 0.0f;
        rectA(0, 0, draw::SW, draw::SH, (uint32_t) (0x78 + 0x28 * frost) << 24);
        if (frost > 0.0f) {
            rectA(0, 0, draw::SW, draw::SH, (0x12u << 24) | (accentRGB() & 0xFFFFFF)); // accent haze
            rectA(0, 0, draw::SW, 46, 0x55000000);                                     // top vignette
            rectA(0, draw::SH - 46, draw::SW, 46, 0x55000000);                         // bottom vignette
        }
    }
    if (snowOn()) snow::drawFall(dt, open);

    float slide = (1.0f - open) * -12.0f;

    // --------------------------------------------------------- window
    // a slow, "alive" pulse on the border between the accent and a brighter tint
    float    pulse    = 0.5f + 0.5f * sinf((float) now / 900.0f);
    uint32_t borderC  = mix(acc, mix(acc, 0xFFFFFFFF, 0.5f), pulse);
    rectA(WIN_X + 2 + slide, WIN_Y + 3, WIN_W, WIN_H, 0x60000000);           // shadow
    rectA(WIN_X + slide, WIN_Y, WIN_W, WIN_H, bgColor());                    // body
    rectA(WIN_X + slide, WIN_Y, WIN_W, TITLE_H, (0xF0u << 24) | (acc & 0xFFFFFF)); // title bar
    // moving highlight sweeping across the title bar
    {
        float hw = 70.0f;
        float hx = WIN_X + slide + fmodf((float) now / 18.0f, WIN_W + hw) - hw;
        g_alpha  = open * 0.25f;
        rectA(hx, WIN_Y, hw, TITLE_H, 0xFFFFFFFF);
        g_alpha  = open;
    }
    rectA(WIN_X + slide, WIN_Y + TITLE_H - 1.5f, WIN_W, 1.5f, (0xF0u << 24) | (darker(acc, 0.7f) & 0xFFFFFF));
    draw::outline(WIN_X + slide, WIN_Y, WIN_W, WIN_H, 0.8f, A((0xC8u << 24) | (borderC & 0xFFFFFF)));

    // (everything from here shares the open-slide via a temporary origin shift)
    float ox = slide;

    // title + search box
    textA("VibeClient", WIN_X + ox + 8, WIN_Y + (TITLE_H - 8 * s * 1.1f) / 2, 0xFFFFFFFF, s * 1.1f);
    {
        float sx = WIN_X + ox + WIN_W - SEARCH_W - 6, sy = WIN_Y + 3.5f, sh = TITLE_H - 7;
        rectA(sx, sy, SEARCH_W, sh, 0xC0101010);
        draw::outline(sx, sy, SEARCH_W, sh, 0.5f, A(g_query[0] ? acc : 0xFF505050));
        if (g_query[0]) {
            fmt(buf, sizeof(buf), "%s", g_query);
            textA(buf, sx + 4, sy + (sh - 8 * s * 0.8f) / 2, 0xFFFFFFFF, s * 0.8f);
        } else {
            textA("ZL  Search...", sx + 4, sy + (sh - 8 * s * 0.75f) / 2, 0xFF8A8A8A, s * 0.75f);
        }
    }

    // sidebar
    g_alpha = open;
    drawSidebar(dt, acc, s);

    // ----------------------------------------------------- module panel
    int n = buildRows(g_col, rows);
    float contentH = rowPositions(g_col, rows, n, ys, (g_open && g_focus == 1) ? g_row : -1);

    rectA(PANEL_X, TOP, PANEL_W, BOTTOM - TOP, 0x30000000);

    float selTargetY = -1, selTargetH = 0;
    for (int i = 0; i < n; i++) {
        float y = ys[i], h = rowH(rows[i]);
        if (y < TOP - 0.5f) continue;
        if (y + h > BOTTOM + 0.5f) break;
        int     mi       = rows[i].module;
        Module* m        = g_modules[mi];
        bool    selected = g_open && g_focus == 1 && i == g_row;
        if (selected) { selTargetY = y; selTargetH = h; }

        if (rows[i].setting < 0) {
            // ------------------------------------------------ module row
            bool  on   = m->toggleable && m->enabled;
            g_onAnim[mi] = approach(g_onAnim[mi], on ? 1.0f : 0.0f, dt, 60.0f);
            float onA  = g_onAnim[mi];
            if (onA > 0.01f) {
                rectA(ROW_X, y, ROW_W * (animations() ? fminf(1.0f, onA * 1.1f) : 1.0f), h,
                      (uint32_t) (0x30 * onA) << 24 | (acc & 0xFFFFFF));
                rectA(ROW_X, y, 2.0f, h, (uint32_t) (0xFF * onA) << 24 | (darker(acc, 1.25f) & 0xFFFFFF));
            }
            rectA(ROW_X, y + h - 0.5f, ROW_W, 0.5f, 0x30000000);

            float    ns = fit(m->name, s, ROW_W - 90);
            uint32_t tc = mix(0xFFC8C8C8, 0xFFFFFFFF, onA);
            if (!m->toggleable) tc = 0xFFE6E6E6;
            textA(m->name, ROW_X + 6, y + (h - 8 * ns) / 2, tc, ns);

            // a short info string from the module (e.g. a mode / value)
            char info[48];
            info[0] = 0;
            m->info(info, sizeof(info));
            float right = ROW_X + ROW_W - 4;
            if (m->settingCount > 0) {
                g_expAnim[mi] = approach(g_expAnim[mi], g_expanded[mi] ? 1.0f : 0.0f, dt, 50.0f);
                const char* arrow = g_expanded[mi] ? "v" : ">";
                textA(arrow, right - draw::textWidth(arrow, s * 0.85f), y + (h - 8 * s * 0.85f) / 2,
                      g_expanded[mi] ? 0xFFFFFFFF : 0xFF9A9A9A, s * 0.85f);
                right -= 10;
            }
            if (info[0]) {
                float is = s * 0.8f;
                textA(info, right - draw::textWidth(info, is), y + (h - 8 * is) / 2, mix(0xFF909090, acc | 0xFF000000, onA), is);
                right -= draw::textWidth(info, is) + 6;
            }
            // on/off pill
            {
                const char* st = on ? "ON" : "OFF";
                float ps = s * 0.72f;
                float pw = draw::textWidth(st, ps) + 6;
                float px = right - pw;
                if (px > ROW_X + 40) {
                    rectA(px, y + h / 2 - 4, pw, 8, on ? (0xFF000000 | acc) : 0xFF3A3A3A);
                    textA(st, px + 3, y + h / 2 - 3.2f, 0xFFFFFFFF, ps);
                }
            }
            if (m->hostOnly && !isHost())
                rectA(ROW_X + ROW_W - 2.5f, y + h / 2 - 1.25f, 2.5f, 2.5f, 0xFFD04040);

            if (selected) { footerTitle = m->name; footer = m->desc; footerHost = m->hostOnly; }
        } else {
            // ----------------------------------------------- setting row
            Setting* st   = m->settings[rows[i].setting];
            float    ss   = s * 0.9f;
            float    fade = animations() ? clampf(g_expAnim[mi] * 1.4f, 0.0f, 1.0f) : 1.0f;
            float    keep = g_alpha;
            g_alpha *= fade;

            rectA(ROW_X, y, ROW_W, h, 0x55000000);
            rectA(ROW_X + 2.0f, y, 1.0f, h, (0xB0u << 24) | (acc & 0xFFFFFF));
            float ty   = y + (h - 8 * ss) / 2 + 0.5f;
            float maxN = ROW_W - 40;

            switch (st->kind()) {
            case SK_BOOL: {
                bool  v  = ((BoolSetting*) st)->value;
                float bx = ROW_X + ROW_W - 12, by = y + h / 2 - 3.5f;
                draw::outline(bx, by, 7, 7, 0.75f, A(v ? acc : 0xFF7A7A7A));
                if (v) rectA(bx + 1.75f, by + 1.75f, 3.5f, 3.5f, acc);
                maxN = ROW_W - 20;
                break;
            }
            case SK_INT:
            case SK_FLOAT: {
                float f = sliderFrac(st);
                float barX = ROW_X + ROW_W * 0.45f, barW = ROW_W * 0.42f;
                rectA(barX, y + h - 2.0f, barW, 1.2f, 0xFF3A3A3A);
                rectA(barX, y + h - 2.0f, barW * f, 1.2f, acc);
                rectA(barX + barW * f - 1.0f, y + h - 2.8f, 2.0f, 2.8f, 0xFFFFFFFF);
                st->valueText(buf, sizeof(buf));
                float vs = ss * 0.95f;
                textA(buf, ROW_X + ROW_W - 4 - draw::textWidth(buf, vs), ty - 0.5f, 0xFFFFFFFF, vs);
                maxN = barX - ROW_X - 8;
                break;
            }
            case SK_ENUM: {
                st->valueText(buf, sizeof(buf));
                char shown[72];
                if (g_open && g_focus == 1 && i == g_row) fmt(shown, sizeof(shown), "< %s >", buf);
                else fmt(shown, sizeof(shown), "%s", buf);
                float vs = fit(shown, ss * 0.95f, ROW_W * 0.5f);
                textA(shown, ROW_X + ROW_W - 4 - draw::textWidth(shown, vs), ty, acc | 0xFF000000, vs);
                maxN = ROW_W - 12 - draw::textWidth(shown, vs);
                break;
            }
            case SK_ACTION: {
                st->valueText(buf, sizeof(buf));
                float vs = ss * 0.9f;
                float bw = draw::textWidth(buf, vs) + 8;
                float bx = ROW_X + ROW_W - 4 - bw;
                rectA(bx, y + 1.5f, bw, h - 3, (g_open && g_focus == 1 && i == g_row) ? (0xFF000000 | acc) : 0xFF2C2C2C);
                textA(buf, bx + 4, ty, 0xFFFFFFFF, vs);
                maxN = bx - ROW_X - 8;
                break;
            }
            }
            float ns2 = fit(st->name, ss, fmaxf(maxN, 10.0f));
            textA(st->name, ROW_X + 8, ty, 0xFFC8C8C8, ns2);
            g_alpha = keep;

            if (g_open && g_focus == 1 && i == g_row) {
                st->valueText(buf, sizeof(buf));
                fmt(footerBuf, sizeof(footerBuf), "%s: %s", st->name, buf);
                footerTitle = m->name;
                footer      = footerBuf;
            }
        }
    }

    // gliding selection bar (panel only)
    if (selTargetY >= 0) {
        if (g_selY < 0) { g_selY = selTargetY; g_selH = selTargetH; }
        g_selY = approach(g_selY, selTargetY, dt, 35.0f);
        g_selH = approach(g_selH <= 0 ? selTargetH : g_selH, selTargetH, dt, 35.0f);
        rectA(ROW_X, g_selY, ROW_W, g_selH, 0x24FFFFFF);
        draw::outline(ROW_X, g_selY, ROW_W, g_selH, 0.75f, A(0xC0FFFFFF));
    }

    // scrollbar
    float viewH = BOTTOM - TOP;
    if (contentH > viewH + 0.5f) {
        float barH = fmaxf(12.0f, viewH * viewH / contentH);
        float barY = TOP + (viewH - barH) * (g_scroll[g_col] / (contentH - viewH));
        rectA(PANEL_X + PANEL_W - 1.8f, barY, 1.4f, barH, 0x90FFFFFF);
    }

    // empty / no-results note
    if (n == 0) {
        const char* msg = g_query[0] ? "No matches" : "Nothing here";
        float ms = s * 0.9f;
        textA(msg, PANEL_X + (PANEL_W - draw::textWidth(msg, ms)) / 2, TOP + 20, 0xFF7A7A7A, ms);
    }

    // ---------------------------------------------------------- footer
    g_alpha = open;
    float fy = BOTTOM + 7;
    if (g_clickGui.descriptions && footer) {
        char line[200];
        if (footerHost && !isHost()) fmt(line, sizeof(line), "%s  (only works in your own world)", footer);
        else fmt(line, sizeof(line), "%s", footer);
        float ts = 0.82f; // bigger, more gamepad-readable
        float tw = draw::textWidth(footerTitle, ts) + 8 + draw::textWidth(line, ts);
        tw       = fminf(tw, draw::SW - 20);
        float fx = (draw::SW - tw) / 2;
        rectA(fx - 6, fy - 3.5f, tw + 12, 15, 0xC0101010);
        rectA(fx - 6, fy - 3.5f, 2.0f, 15, acc);
        textA(footerTitle, fx, fy, acc | 0xFF000000, ts);
        textA(line, fx + draw::textWidth(footerTitle, ts) + 8, fy, footerHost && !isHost() ? 0xFFE0A0A0 : 0xFFFFFFFF,
              fit(line, ts, tw - draw::textWidth(footerTitle, ts) - 8));
    }

    // controls line (context-aware)
    float hs = 0.55f, hy = BOTTOM + 22;
    float w  = 0;
    if (g_focus == 0) {
        const char* const keys[]   = {"Dpad", "A", "L/R", "ZL", "B"};
        const char* const labels[] = {"Category", "Open", "Switch", "Search", "Close"};
        for (int i = 0; i < 5; i++) w += draw::textWidth(keys[i], hs) + 7 + draw::textWidth(labels[i], hs) + 8;
        float hx = (draw::SW - w) / 2;
        for (int i = 0; i < 5; i++) hx += keyHint(hx, hy, keys[i], labels[i], hs);
    } else {
        const char* const keys[]   = {"Dpad", "A", "X", "B", "ZL"};
        const char* const labels[] = {"Move", "Toggle", "Settings", "Back", "Search"};
        for (int i = 0; i < 5; i++) w += draw::textWidth(keys[i], hs) + 7 + draw::textWidth(labels[i], hs) + 8;
        float hx = (draw::SW - w) / 2;
        for (int i = 0; i < 5; i++) hx += keyHint(hx, hy, keys[i], labels[i], hs);
    }

    g_alpha = 1.0f;
}

} // namespace gui
} // namespace cl
