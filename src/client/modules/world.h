#pragma once

// ----------------------------------------------------------------- World
// Block changes are done on the integrated server (they reach every player
// like normal block updates), so most of these need your own world.

namespace cl {
namespace mods {

using namespace game;

inline mc::BlockPos bp(int x, int y, int z) {
    mc::BlockPos p;
    p.x = x;
    p.y = y;
    p.z = z;
    return p;
}

// Set true by BreakBedrock while it is active. Bedrock is indestructible by a
// separate flag (isIndestructible), not just its hardness, so Nuker/AutoTunnel
// skip it even once BreakBedrock has made it mineable - this lets them through.
inline bool g_bedrockBreakable = false;

inline bool breakable(int id) {
    if (id == B_AIR || isLiquid(id)) return false;
    if (id == B_BEDROCK) return g_bedrockBreakable; // only breakable while BreakBedrock is on
    mc::Block* b = mc::Block::byId(id);
    if (!valid(b)) return false;
    return !b->isIndestructible();
}

// Breaks a block like the player would (drops, tool damage). Server thread.
inline bool serverBreak(mc::ServerPlayer* sp, mc::Level* l, int x, int y, int z) {
    if (!breakable(blockId(l, x, y, z))) return false;
    mc::ServerPlayerGameMode* gm = gameModeOf(sp);
    if (!gm) return false;
    gm->destroyBlock(bp(x, y, z));
    return true;
}

inline void serverSetBlock(mc::Level* l, int x, int y, int z, mc::Block* block) {
    if (!valid(l) || !valid(block) || y < 0 || y > 255) return;
    l->setBlock(bp(x, y, z), block->defaultBlockState(), 3, false);
}

// Facing direction snapped to the 4 axes
inline void facing(float yawDeg, int& dx, int& dz) {
    float r = toRad(roundf(yawDeg / 90.0f) * 90.0f);
    dx      = (int) roundf(-sinf(r));
    dz      = (int) roundf(cosf(r));
}

// --------------------------------------------------------------- AutoTunnel
struct AutoTunnel : Module {
    IntSetting height{this, "Height", 2, 2, 4};
    IntSetting width{this, "Width", 1, 1, 3};
    IntSetting interval{this, "Interval", 4, 1, 20, 1, "t"};
    int timer = 0;
    AutoTunnel() : Module("AutoTunnel", CAT_WORLD, "Digs a tunnel in front of you. Pair with AutoWalk. Own worlds only.", true, false) {}
    void onServerTick(mc::ServerPlayer* sp) override {
        if (timer-- > 0) return;
        timer        = interval;
        mc::Level* l = levelOf(sp);
        if (!valid(l)) return;
        mc::Vec3& p = pos(sp);
        int x = floorToInt(p.x), y = floorToInt(p.y + 0.01), z = floorToInt(p.z);
        int dx, dz;
        facing(yaw(sp), dx, dz);
        int px = -dz, pz = dx; // sideways
        int half = (width - 1) / 2;
        for (int dist = 1; dist <= 2; dist++)
            for (int w = -half; w <= half + ((width - 1) % 2); w++)
                for (int h = 0; h < height; h++)
                    serverBreak(sp, l, x + dx * dist + px * w, y + h, z + dz * dist + pz * w);
    }
};

// ---------------------------------------------------------------- FastBreak
struct FastBreak : Module {
    IntSetting level{this, "Level", 2, 1, 5};
    int timer = 0;
    FastBreak() : Module("FastBreak", CAT_WORLD, "Mine faster (Haste effect). Your own worlds only.", true) {}
    void onServerEnable(mc::ServerPlayer*) override { timer = 0; }
    void onServerTick(mc::ServerPlayer* sp) override {
        if (timer-- > 0) return;
        timer = 40;
        giveEffect(sp, EFF_HASTE, level - 1, 100);
    }
    void info(char* out, int size) override { fmt(out, size, "%d", level.value); }
};

// -------------------------------------------------------------------- Nuker
inline const char* const NUKER_MODES[] = {"All", "Ores", "Flatten"};
struct Nuker : Module {
    EnumSetting mode{this, "Mode", 0, NUKER_MODES, 3};
    IntSetting  radius{this, "Radius", 3, 1, 5};
    IntSetting  perTick{this, "Per Tick", 4, 1, 16};
    BoolSetting keepFloor{this, "Keep Floor", true};
    Nuker() : Module("Nuker", CAT_WORLD, "Breaks blocks around you. Your own worlds only.", true, false) {}
    static bool isOre(int id) {
        switch (id) {
            case 14: case 15: case 16: case 21: case 56: case 73: case 74: case 129: case 153: return true;
            default: return false;
        }
    }
    void onServerTick(mc::ServerPlayer* sp) override {
        mc::Level* l = levelOf(sp);
        if (!valid(l)) return;
        mc::Vec3& p = pos(sp);
        int cx = floorToInt(p.x), cy = floorToInt(p.y + 0.01), cz = floorToInt(p.z);
        int r = radius, done = 0;
        int minY = (keepFloor || mode == 2) ? cy : cy - r;
        for (int y = cy + r; y >= minY && done < perTick; y--)
            for (int dx = -r; dx <= r && done < perTick; dx++)
                for (int dz = -r; dz <= r && done < perTick; dz++) {
                    int dy = y - cy;
                    if (dx * dx + dy * dy + dz * dz > r * r + 1) continue;
                    int id = blockId(l, cx + dx, y, cz + dz);
                    if (id == B_AIR) continue;
                    if (mode == 1 && !isOre(id)) continue;
                    if (serverBreak(sp, l, cx + dx, y, cz + dz)) done++;
                }
    }
    void info(char* out, int size) override { fmt(out, size, "%s", NUKER_MODES[mode.value]); }
};

// ------------------------------------------------------------- BreakBedrock
// Makes the Bedrock block mine like stone by setting its hardness (destroy-time)
// to 2.0f (0x40000000). The AGME01 "Break Bedrock" Gecko code does the same
// write to bedrock+0x40; the earlier port wrapped the code's *console* address
// in DPTR() (which adds the console offset a second time) and walked a shaky
// chain, so it wrote into garbage and nothing broke.
//
// This uses the block registry directly, which is unambiguous: Blocks::BEDROCK
// is a Block* stored at console 0x109C3B0C -> DPTR(0x104C190C) here, and
// Block+0x40 is the destroy-time field (Block::setDestroyTime writes it).
// Host-side: breaking is server-authoritative, and in your own world you are the
// host. The original hardness is captured and restored when turned off, and the
// write is re-applied each server tick in case the game resets it.
struct BreakBedrock : Module {
    uint32_t orig = 0;
    bool     have = false;
    BreakBedrock()
        : Module("BreakBedrock", CAT_WORLD, "Bedrock becomes breakable in your own survival world (host).", true) {}

    volatile uint32_t* field() {
        uint32_t block = code::Mem(DPTR(0x104C190C)).as<uint32_t>(); // bedrock = *Blocks::BEDROCK
        if (block < 0x10000) return nullptr;
        return (volatile uint32_t*) (block + 0x40);                  // Block destroy-time (hardness)
    }
    void onServerTick(mc::ServerPlayer*) override {
        volatile uint32_t* p = field();
        if (!p) return;
        if (!have) { orig = *p; have = true; }
        if (*p != 0x40000000) *p = 0x40000000; // hardness 2.0f
        g_bedrockBreakable = true;             // and let Nuker/AutoTunnel break it too
    }
    void onServerDisable(mc::ServerPlayer*) override {
        volatile uint32_t* p = field();
        if (p && have) *p = orig;
        g_bedrockBreakable = false;
    }
};

// --------------------------------------------------------------- SignEditor
// Re-edit an already-written sign. Look at it, press Minus + D-Pad Right, and
// the keyboard opens for the selected line (prefilled with its current text).
// Rebuilt in C from the AGME01 "Sign Edit Code" using SignBlockEntity. The block
// id is checked first (63 standing / 68 wall) so it never writes to a non-sign.
inline int signEditorKeyboardDone(void*, bool);

struct SignEditor : Module {
    IntSetting line{this, "Line", 1, 1, 4, 1, ""};
    mc::SignBlockEntity* target = nullptr;
    int      tline    = 0;
    uint32_t prevHold = 0;

    SignEditor()
        : Module("SignEditor", CAT_WORLD,
                 "Look at a written sign + Minus + D-Pad Right to re-edit the chosen line. Your own world.") {}

    void onPostTick(mc::LocalPlayer* p) override {
        uint32_t h       = input::g_hold;
        uint32_t pressed = h & ~prevHold;
        prevHold         = h;
        if (!((h & input::MINUS) && (pressed & input::RIGHT))) return;

        uint8_t* mcp = *(uint8_t**) ((uint8_t*) p + 0x8B4);
        uint8_t* hr  = valid(mcp) ? *(uint8_t**) (mcp + 0x14C) : nullptr;
        if (!valid(hr) || *(int*) (hr + 0xC) != 1) { notify("SignEditor: look at a sign"); return; }
        int        bx = *(int*) hr, by = *(int*) (hr + 4), bz = *(int*) (hr + 8);
        mc::Level* l = clientLevel();
        if (!valid(l)) return;
        int id = blockId(l, bx, by, bz);
        if (id != 63 && id != 68) { notify("SignEditor: not a sign"); return; } // standing / wall sign

        mc::BlockPos     bp(bx, by, bz);
        mc::BlockEntity* be = l->getBlockEntity(bp).get();
        if (!valid(be)) { notify("SignEditor: no sign data"); return; }
        target = (mc::SignBlockEntity*) be;
        tline  = clampi((int) line - 1, 0, 3);

        wchar_t              cur[141];
        const mstd::wstring* lines[4] = {&target->line1, &target->line2, &target->line3, &target->line4};
        if (readGameWString(*lines[tline], cur, 141) <= 0) cur[0] = 0;

        mc::CInput* in = mc::CInput::GetInput();
        if (valid(in))
            in->RequestKeyboard(L"", cur, 0, 100, signEditorKeyboardDone, nullptr, mc::CInput::KeyboardMode::FULL);
    }
};

inline SignEditor g_signEditor;

inline int signEditorKeyboardDone(void*, bool) {
    mc::CInput* in = mc::CInput::GetInput();
    if (!valid(in) || !valid(g_signEditor.target)) return 0;
    wchar_t buf[141];
    memset(buf, 0, sizeof(buf));
    in->GetText(buf, 141);
    static WStr w;
    w.set("");
    w.appendW(buf, 100);
    g_signEditor.target->SetMessage(g_signEditor.tline, w.ws());
    // push the change to everyone
    const mc_boost::shared_ptr<mc::Packet>& pk = g_signEditor.target->getUpdatePacket();
    mc::LocalPlayer* lp = localPlayer();
    if (valid(lp)) {
        void* conn = *(void**) ((uint8_t*) lp + 0x878);
        if (valid(conn)) code::Func<void, 0x0304A5D8, void*, const mc_boost::shared_ptr<mc::Packet>&>()(conn, pk);
    }
    notify("Sign updated.");
    g_signEditor.target = nullptr;
    return 0;
}

// ----------------------------------------------------------------- Scaffold
struct Scaffold : Module {
    Scaffold() : Module("Scaffold", CAT_WORLD, "Places your held block under your feet. Your own worlds only.", true) {}
    void onServerTick(mc::ServerPlayer* sp) override {
        mc::Level* l = levelOf(sp);
        if (!valid(l)) return;
        mc::Vec3& p = pos(sp);
        int x = floorToInt(p.x), y = floorToInt(p.y - 0.5), z = floorToInt(p.z);
        if (blockId(l, x, y, z) != B_AIR) return;

        mc::Inventory* inv = inventory(sp);
        if (!valid(inv)) return;
        mc::ItemInstance* it = inv->getSelected().get();
        if (!valid(it)) return;
        int count = it->getCount();
        if (count <= 0) return;
        mc::Block* block = mc::Block::byItem(it->item);
        if (!valid(block) || block == mc::Block::byId(B_AIR)) return;

        serverSetBlock(l, x, y, z, block);
        if (!sp->isCreative()) it->setCount(count - 1);
    }
};

// ------------------------------------------------------------ SourceRemover
struct SourceRemover : Module {
    IntSetting  radius{this, "Radius", 4, 1, 6};
    BoolSetting water{this, "Water", true};
    BoolSetting lava{this, "Lava", true};
    SourceRemover() : Module("SourceRemover", CAT_WORLD, "Removes water and lava around you. Your own worlds only.", true, false) {}
    void onServerTick(mc::ServerPlayer* sp) override {
        mc::Level* l = levelOf(sp);
        if (!valid(l)) return;
        mc::Block* air = mc::Block::byId(B_AIR);
        if (!valid(air)) return;
        mc::Vec3& p = pos(sp);
        int cx = floorToInt(p.x), cy = floorToInt(p.y), cz = floorToInt(p.z), r = radius, done = 0;
        for (int dy = -r; dy <= r && done < 24; dy++)
            for (int dx = -r; dx <= r && done < 24; dx++)
                for (int dz = -r; dz <= r && done < 24; dz++) {
                    int id = blockId(l, cx + dx, cy + dy, cz + dz);
                    if ((water && isWater(id)) || (lava && (id == B_LAVA || id == B_LAVA_FLOW))) {
                        serverSetBlock(l, cx + dx, cy + dy, cz + dz, air);
                        done++;
                    }
                }
    }
};

// ---------------------------------------------------------------- Waypoints
struct Waypoint {
    bool   used;
    double x, y, z;
};

struct Waypoints : Module {
    ActionSetting add{this, "Add Here"};
    ActionSetting removeLast{this, "Remove Last"};
    ActionSetting clear{this, "Clear All"};
    BoolSetting   tracers{this, "Tracers", true};
    Waypoint      points[16] = {};
    Waypoints() : Module("Waypoints", CAT_WORLD, "Marks places. Add them in this module's settings.") {}
    void onPostTick(mc::LocalPlayer* p) override {
        if (add.take()) {
            for (auto& w : points)
                if (!w.used) {
                    mc::Vec3& ps = pos(p);
                    w            = {true, (double) floorToInt(ps.x), (double) floorToInt(ps.y), (double) floorToInt(ps.z)};
                    char msg[64];
                    fmt(msg, sizeof(msg), "Waypoint added at %d %d %d", (int) w.x, (int) w.y, (int) w.z);
                    notify(msg);
                    break;
                }
        }
        if (removeLast.take()) {
            for (int i = 15; i >= 0; i--)
                if (points[i].used) {
                    points[i].used = false;
                    break;
                }
        }
        if (clear.take())
            for (auto& w : points) w.used = false;
    }
    void onRender3D(float) override {
        const Snapshot& s = snap();
        if (!s.valid) return;
        mc::Vec3 look = lookVec(s.yaw, s.pitch);
        double sx = camX() + look.x, sy = camY() + look.y, sz = camZ() + look.z;
        draw::begin3D(true);
        for (auto& w : points) {
            if (!w.used) continue;
            draw::boxOutline(w.x, w.y, w.z, w.x + 1, w.y + 2, w.z + 1, 0x33CCFF, 220, 2.5f);
            if (tracers) draw::line(sx, sy, sz, w.x + 0.5, w.y + 1, w.z + 0.5, 0x33CCFF, 160);
        }
        draw::end3D();
    }
};

inline AutoTunnel    g_autoTunnel;
inline FastBreak     g_fastBreak;
inline Nuker         g_nuker;
inline BreakBedrock  g_breakBedrock;

// -------------------------------------------------------------- CustomSky
// Recolours the overworld sky by overriding Level::getSkyColor (and, with Match
// Fog, Level::getFogColor) at render time - the whole sky gradient takes the
// chosen colour. Sun, moon, stars and clouds still render on top. With SD Image
// on, it also draws a PNG skybox (sd:/wiiu/vibeclient/sky/sky.png) through the
// game's own texture loader - see sky.h.
inline const char* const SKY_PRESETS[] = {"Custom", "Java Day", "Sunset", "Purple", "Night", "Void Black"};
struct CustomSky : Module {
    EnumSetting preset{this, "Preset", 1, SKY_PRESETS, 6};
    IntSetting  rr{this, "Red", 120, 0, 255, 5, ""};
    IntSetting  gg{this, "Green", 170, 0, 255, 5, ""};
    IntSetting  bb{this, "Blue", 255, 0, 255, 5, ""};
    BoolSetting matchFog{this, "Match Fog", true};
    // SD Image skybox is disabled for release (it still crashes on hardware).
    // Kept as a plain always-false flag instead of a GUI setting so the whole
    // skybox path in sky.h stays compiled but is unreachable/unrenderable. Flip
    // this back to `BoolSetting image{this, "SD Image", false};` to re-expose it.
    static constexpr bool image = false;
    CustomSky()
        : Module("CustomSky", CAT_RENDER,
                 "Recolours the sky and fog to a chosen colour.", false) {}
    void colour(float& cr, float& cg, float& cb) {
        int R = rr, G = gg, B = bb;
        switch (preset.value) {
            case 1: R = 0x79; G = 0xA6; B = 0xFF; break; // Java day
            case 2: R = 0xFF; G = 0x8C; B = 0x42; break; // sunset
            case 3: R = 0x9B; G = 0x59; B = 0xE0; break; // purple
            case 4: R = 0x0A; G = 0x12; B = 0x3A; break; // night
            case 5: R = 0x00; G = 0x00; B = 0x00; break; // void black
            default: break;                              // Custom = the R/G/B sliders
        }
        cr = R / 255.0f;
        cg = G / 255.0f;
        cb = B / 255.0f;
    }
    // The game returns the colour as three packed floats (not a double Vec3).
    void applySky(float* ret) {
        if (valid(ret)) colour(ret[0], ret[1], ret[2]);
    }
    void applyFog(float* ret) {
        if (matchFog && valid(ret)) colour(ret[0], ret[1], ret[2]);
    }
};
inline CustomSky g_customSky;
inline Scaffold      g_scaffold;
inline SourceRemover g_sourceRemover;
inline Waypoints     g_waypoints;

} // namespace mods
} // namespace cl
