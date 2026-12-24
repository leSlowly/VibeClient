#pragma once

// ---------------------------------------------------------------- Render

namespace cl {
namespace mods {

using namespace game;

struct EntityFilter {
    BoolSetting players;
    BoolSetting hostile;
    BoolSetting passive;
    BoolSetting items;
    EntityFilter(Module* m, bool withItems)
        : players(m, "Players", true), hostile(m, "Hostile", true), passive(m, "Passive", false),
          items(withItems ? m : nullptr, "Items", false) {}
    // returns color, or 0 if not wanted
    uint32_t color(uint32_t t) const {
        if (isPlayerType(t)) return players ? 0x3399FF : 0;
        if (isHostileType(t)) return hostile ? 0xFF3333 : 0;
        if (isPassiveType(t)) return passive ? 0x33FF66 : 0;
        if (isItemType(t)) return items ? 0xFFCC33 : 0;
        return 0;
    }
};

// Eye position for line starts: just in front of the camera
inline void lineStart(double& x, double& y, double& z) {
    const Snapshot& s = snap();
    mc::Vec3 look     = lookVec(s.yaw, s.pitch);
    x = camX() + look.x * 0.5;
    y = camY() + look.y * 0.5;
    z = camZ() + look.z * 0.5;
}

// --------------------------------------------------------------- BreadCrumbs
struct BreadCrumbs : Module {
    IntSetting interval{this, "Interval", 5, 1, 20, 1, "t"};
    double pts[512][3];
    int    head = 0, count = 0, timer = 0;
    BreadCrumbs() : Module("BreadCrumbs", CAT_RENDER, "Draws the path you walked.", false, false) {}
    void onEnable(mc::LocalPlayer*) override { head = count = 0; }
    void onPostTick(mc::LocalPlayer* p) override {
        if (timer-- > 0) return;
        timer        = interval;
        mc::Vec3& ps = pos(p);
        pts[head][0] = ps.x;
        pts[head][1] = ps.y + 0.1;
        pts[head][2] = ps.z;
        head         = (head + 1) % 512;
        if (count < 512) count++;
    }
    void onRender3D(float) override {
        int n = count;
        if (n < 2) return;
        draw::begin3D(false);
        int start = (head - n + 512) % 512;
        for (int i = 0; i + 1 < n; i++) {
            double* a = pts[(start + i) % 512];
            double* b = pts[(start + i + 1) % 512];
            draw::line(a[0], a[1], a[2], b[0], b[1], b[2], 0xFF44CC, 200, 2.0f);
        }
        draw::end3D();
    }
};

// ----------------------------------------------------------------- Crosshair
inline const char* const CROSSHAIR_COLORS[] = {"Accent", "White", "Green", "Red"};
struct Crosshair : Module {
    IntSetting  size{this, "Size", 5, 2, 12};
    IntSetting  gap{this, "Gap", 2, 0, 8};
    IntSetting  thickness{this, "Thickness", 1, 1, 3};
    EnumSetting color{this, "Color", 1, CROSSHAIR_COLORS, 4};
    BoolSetting dot{this, "Dot", false};
    Crosshair() : Module("Crosshair", CAT_RENDER, "Custom crosshair on top of the normal one.") {}
    void onRender2D() override {
        static const uint32_t cols[] = {0, 0xFFFFFF, 0x33FF66, 0xFF3333};
        uint32_t rgb = color == 0 ? accentRGB() : cols[color.value];
        uint32_t c   = 0xFF000000 | rgb;
        float cx = draw::SW / 2, cy = draw::SH / 2, t = thickness, g = gap, s = size;
        draw::rect(cx - t / 2, cy - g - s, t, s, c);
        draw::rect(cx - t / 2, cy + g, t, s, c);
        draw::rect(cx - g - s, cy - t / 2, s, t, c);
        draw::rect(cx + g, cy - t / 2, s, t, c);
        if (dot) draw::rect(cx - t / 2, cy - t / 2, t, t, c);
    }
};

// ---------------------------------------------------------------------- ESP
inline const char* const ESP_MODES[] = {"Outline", "Filled", "Both"};
struct ESP : Module {
    EnumSetting  mode{this, "Mode", 0, ESP_MODES, 3};
    EntityFilter filter{this, true};
    BoolSetting  walls{this, "Through Walls", true};
    ESP() : Module("ESP", CAT_RENDER, "Boxes around players, mobs and items.") {}
    void onRender3D(float a) override {
        const Snapshot& s = snap();
        if (!s.valid) return;
        draw::begin3D(walls);
        for (int i = 0; i < s.count; i++) {
            const EntSnap& e = s.ents[i];
            uint32_t c       = filter.color(e.type);
            if (!c) continue;
            double x = lerp(e.ox, e.x, a), y = lerp(e.oy, e.y, a), z = lerp(e.oz, e.z, a);
            double hw = e.w / 2;
            if (mode != 0) draw::boxFilled(x - hw, y, z - hw, x + hw, y + e.h, z + hw, c, 60);
            if (mode != 1) draw::boxOutline(x - hw, y, z - hw, x + hw, y + e.h, z + hw, c, 230, 2.0f);
        }
        draw::end3D();
    }
};

// --------------------------------------------------------------- FullBright
// Sets the light table of the level you see (Dimension brightness ramp, 16
// floats) to full. The renderer builds its light texture from that table
// every tick, so everything is lit. Only the client level is changed: the
// server's level and mob behaviour stay as they are. Works in any world.
// (Options::gamma is not used by the Wii U renderer, so that can't be used.)
struct FullBright : Module {
    const void* dim = nullptr; // dimension whose table we changed (only compared)
    float saved[16];
    bool  haveSaved = false;
    FullBright() : Module("FullBright", CAT_RENDER, "See in the dark. Works in any world.") {}

    static float* rampOf(mc::Level* l, const void** dimOut) {
        if (!l) return nullptr;
        void* d = at<void*>(l, LVL_DIMENSION);
        if (!valid(d)) return nullptr;
        float* r = at<float*>(d, DIM_BRIGHTNESS_RAMP);
        if (!valid(r)) return nullptr;
        *dimOut = d;
        return r;
    }

    void onEnable(mc::LocalPlayer*) override {
        dim       = nullptr;
        haveSaved = false;
    }

    void onPostTick(mc::LocalPlayer*) override {
        const void* d = nullptr;
        float* r = rampOf(clientLevel(), &d);
        if (!r) return;
        if (d != dim) { // other level or dimension: the old one is gone
            dim       = d;
            haveSaved = false;
        }
        if (r[0] >= 0.999f) return; // already full
        for (int i = 0; i < 16; i++)
            if (!(r[i] >= 0.0f && r[i] <= 1.0f)) return; // doesn't look like the table
        memcpy(saved, r, sizeof(saved)); // (again if the game rebuilt it)
        haveSaved = true;
        for (int i = 0; i < 16; i++) r[i] = 1.0f;
    }

    void onDisable(mc::LocalPlayer*) override {
        const void* d = nullptr;
        float* r = rampOf(clientLevel(), &d);
        if (r && haveSaved && d == dim) memcpy(r, saved, sizeof(saved));
        haveSaved = false;
        dim       = nullptr;
    }
};

// ------------------------------------------------------------- LogoutSpots
struct LogoutSpot {
    bool     used;
    wchar_t  name[17];
    double   x, y, z;
    uint64_t time;
};

struct LogoutSpots : Module {
    IntSetting minutes{this, "Keep", 5, 1, 30, 1, "min"};
    LogoutSpot spots[8] = {};
    LogoutSpots() : Module("LogoutSpots", CAT_RENDER, "Marks where players disappeared near you.") {}
    void onPlayerGone(const wchar_t* name, double x, double y, double z) {
        int slot = 0;
        for (int i = 0; i < 8; i++) {
            if (!spots[i].used) { slot = i; break; }
            if (spots[i].time < spots[slot].time) slot = i;
        }
        LogoutSpot& s = spots[slot];
        s.used = true;
        int n  = 0;
        while (name[n] && n < 16) { s.name[n] = name[n]; n++; }
        s.name[n] = 0;
        s.x = x; s.y = y; s.z = z;
        s.time = nowMs();
        char nm[17], msg[96];
        wideToChar(s.name, nm, 17);
        fmt(msg, sizeof(msg), "%s left at %d %d %d", nm, floorToInt(x), floorToInt(y), floorToInt(z));
        notify(msg);
    }
    void onRender3D(float) override {
        uint64_t now = nowMs();
        draw::begin3D(true);
        for (auto& s : spots) {
            if (!s.used) continue;
            if (now - s.time > (uint64_t) minutes * 60000ull) {
                s.used = false;
                continue;
            }
            draw::boxOutline(s.x - 0.3, s.y, s.z - 0.3, s.x + 0.3, s.y + 1.8, s.z + 0.3, 0xFFAA00, 230, 2.0f);
        }
        draw::end3D();
    }
};

// ------------------------------------------------------------------- Search
struct SearchBlock {
    double   x, y, z;
    uint32_t color;
};

struct Search : Module {
    BoolSetting diamond{this, "Diamond", true};
    BoolSetting gold{this, "Gold", false};
    BoolSetting iron{this, "Iron", false};
    BoolSetting emerald{this, "Emerald", true};
    BoolSetting redstone{this, "Redstone", false};
    BoolSetting lapis{this, "Lapis", false};
    BoolSetting coal{this, "Coal", false};
    BoolSetting spawners{this, "Spawners", true};
    BoolSetting chests{this, "Chests", false};
    IntSetting  radius{this, "Radius", 24, 8, 48, 8};
    BoolSetting tracers{this, "Tracers", false};

    static constexpr int MAX = 384;
    SearchBlock  found[2][MAX];
    int          foundCount[2] = {0, 0};
    volatile int front = 0;

    // scan state
    int cx = 0, cy = 0, cz = 0, r = 0, idx = 0, total = 0;
    int backCount   = 0;
    uint32_t sig    = 0;

    Search() : Module("Search", CAT_RENDER, "Highlights ores, spawners and chests near you.") {}

    uint32_t settingsSig() {
        return (diamond << 0) | (gold << 1) | (iron << 2) | (emerald << 3) | (redstone << 4) | (lapis << 5) |
               (coal << 6) | (spawners << 7) | (chests << 8) | ((uint32_t) radius.value << 12);
    }

    uint32_t colorFor(int id) {
        switch (id) {
            case 56: return diamond ? 0x33E6FF : 0;
            case 14: return gold ? 0xFFD700 : 0;
            case 15: return iron ? 0xD8AF93 : 0;
            case 129: return emerald ? 0x33FF66 : 0;
            case 73: case 74: return redstone ? 0xFF2222 : 0;
            case 21: return lapis ? 0x3355FF : 0;
            case 16: return coal ? 0x999999 : 0;
            case 52: return spawners ? 0xAA33FF : 0;
            case 54: case 146: case 130: return chests ? 0xFFAA33 : 0;
            default: return 0;
        }
    }

    void restart(mc::LocalPlayer* p) {
        mc::Vec3& ps = pos(p);
        cx = floorToInt(ps.x);
        cy = floorToInt(ps.y);
        cz = floorToInt(ps.z);
        r  = radius;
        idx = 0;
        total = (2 * r + 1) * (2 * r + 1) * (2 * r + 1);
        backCount = 0;
    }

    void onEnable(mc::LocalPlayer* p) override {
        foundCount[0] = foundCount[1] = 0;
        sig = settingsSig();
        restart(p);
    }

    void onPostTick(mc::LocalPlayer* p) override {
        mc::Level* l = clientLevel();
        if (!l) return;
        uint32_t s = settingsSig();
        if (s != sig) {
            sig = s;
            restart(p);
        }
        int back  = front ^ 1;
        int side  = 2 * r + 1;
        int budget = 2000; // block lookups per tick (a full scan takes a few seconds)
        while (budget-- > 0 && idx < total) {
            int i  = idx++;
            int dy = i / (side * side) - r;
            int rem = i % (side * side);
            int dx = rem / side - r;
            int dz = rem % side - r;
            int y  = cy + dy;
            if (y < 0 || y > 255) continue;
            uint32_t c = colorFor(blockId(l, cx + dx, y, cz + dz));
            if (c && backCount < MAX) found[back][backCount++] = {(double) (cx + dx), (double) y, (double) (cz + dz), c};
        }
        if (idx >= total) {
            foundCount[back] = backCount;
            front            = back;
            restart(p);
        }
    }

    void onRender3D(float) override {
        int f = front, n = foundCount[f];
        if (n == 0) return;
        double sx, sy, sz;
        lineStart(sx, sy, sz);
        draw::begin3D(true);
        for (int i = 0; i < n; i++) {
            const SearchBlock& b = found[f][i];
            draw::boxOutline(b.x, b.y, b.z, b.x + 1, b.y + 1, b.z + 1, b.color, 220, 2.0f);
            if (tracers) draw::line(sx, sy, sz, b.x + 0.5, b.y + 0.5, b.z + 0.5, b.color, 140);
        }
        draw::end3D();
    }
};

// ------------------------------------------------------------------ Tracers
struct Tracers : Module {
    EntityFilter filter{this, false};
    Tracers() : Module("Tracers", CAT_RENDER, "Lines to players and mobs.") {}
    void onRender3D(float a) override {
        const Snapshot& s = snap();
        if (!s.valid) return;
        double sx, sy, sz;
        lineStart(sx, sy, sz);
        draw::begin3D(true);
        for (int i = 0; i < s.count; i++) {
            const EntSnap& e = s.ents[i];
            if (isItemType(e.type)) continue;
            uint32_t c = filter.color(e.type);
            if (!c) continue;
            double x = lerp(e.ox, e.x, a), y = lerp(e.oy, e.y, a) + e.h / 2, z = lerp(e.oz, e.z, a);
            draw::line(sx, sy, sz, x, y, z, c, 200, 1.5f);
        }
        draw::end3D();
    }
};

// -------------------------------------------------------------------- NoFire
// Ported from OpenDiamond (Katope / kaoru767 / BeeSoup). Pushes the first-person
// fire overlay off-screen so burning doesn't block your view. Restored on off.
struct NoFire : Module {
    float orig = -0.3f;
    bool  have = false;
    NoFire() : Module("NoFire", CAT_RENDER, "Being on fire no longer covers your screen in flames.") {}
    volatile float* field() { return (volatile float*) DPTR(0x103E051C); } // fire overlay Y offset
    void onEnable(mc::LocalPlayer*) override { if (!have) { orig = *field(); have = true; } }
    void onPostTick(mc::LocalPlayer*) override { *field() = -0.9f; } // off-screen
    void onDisable(mc::LocalPlayer*) override { if (have) *field() = orig; }
};

inline BreadCrumbs g_breadCrumbs;
inline Crosshair   g_crosshair;
inline ESP         g_esp;
inline FullBright  g_fullBright;
inline LogoutSpots g_logoutSpots;
inline NoFire      g_noFire;
inline Search      g_search;
inline Tracers     g_tracers;

} // namespace mods
} // namespace cl
