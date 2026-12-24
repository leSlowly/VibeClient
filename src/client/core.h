#pragma once

// ---------------------------------------------------------------------------
// Shared runtime state: entity snapshot for rendering, host detection.
// ---------------------------------------------------------------------------

namespace cl {

// Game objects must live in game memory and be at least as big as the real
// class (CodeLib's structs can be smaller), so allocate generously and
// construct in place. The game frees them with its own allocator.
template<typename T, typename... Args>
inline T* gameNew(size_t bytes, Args... args) {
    if (!cl_port::g_inGame) return nullptr;
    if (bytes < sizeof(T)) bytes = sizeof(T);
    void* mem = _new<char>(bytes);
    if (!mem) return nullptr;
    return new (mem) T(args...);
}

// ----------------------------------------------------------------- snapshot
// Built in the client tick (game thread, under the level's entity mutex) and
// read by the render thread, which never touches the level's lists itself.

struct EntSnap {
    mc::Entity* e;
    uint32_t    type;
    double      x, y, z;    // position now
    double      ox, oy, oz; // position last tick (for interpolation)
    float       w, h;
    float       hp, maxHp;  // living entities, else 0
};

constexpr int MAX_SNAP = 256;

struct Snapshot {
    EntSnap ents[MAX_SNAP];
    int     count;
    double  px, py, pz, pox, poy, poz;
    float   yaw, pitch;
    bool    valid;
};

inline Snapshot     g_snap[2];
inline volatile int g_snapFront = 0;

inline const Snapshot& snap() { return g_snap[g_snapFront]; }

inline void defaultSize(uint32_t type, float& w, float& h) {
    if (game::isItemType(type) || type == game::T_XP_ORB) {
        w = 0.25f;
        h = 0.25f;
    } else if (game::isPlayerType(type)) {
        w = 0.6f;
        h = 1.8f;
    } else {
        w = 0.6f;
        h = 1.0f;
    }
}

inline void buildSnapshot(mc::LocalPlayer* p) {
    Snapshot& s = g_snap[g_snapFront ^ 1];
    s.count     = 0;
    s.valid     = false;

    mc::Level* lvl = game::clientLevel();
    if (!lvl || !p) {
        g_snapFront ^= 1;
        return;
    }

    mc::Vec3& pp = game::pos(p);
    s.px    = pp.x;
    s.py    = pp.y;
    s.pz    = pp.z;
    s.pox   = game::oldX(p);
    s.poy   = game::oldY(p);
    s.poz   = game::oldZ(p);
    s.yaw   = game::yaw(p);
    s.pitch = game::pitch(p);

    {
        int                 n    = 0;
        game::SharedPtrRaw* list = game::levelList(lvl, game::LVL_ENTITIES, n);
        for (int i = 0; list && i < n && s.count < MAX_SNAP; i++) {
            mc::Entity* e = list[i].ptr;
            if (!game::valid(e) || e == (mc::Entity*) p) continue;
            uint32_t t = game::typeOf(e);
            if (t == 0) continue;
            EntSnap& es = s.ents[s.count];
            mc::Vec3& ep = game::pos(e);
            es.e    = e;
            es.type = t;
            es.x    = ep.x;
            es.y    = ep.y;
            es.z    = ep.z;
            es.ox   = game::oldX(e);
            es.oy   = game::oldY(e);
            es.oz   = game::oldZ(e);
            // ignore old positions that are far away (just spawned / teleported)
            if (fabs(es.ox - es.x) > 8 || fabs(es.oy - es.y) > 8 || fabs(es.oz - es.z) > 8) {
                es.ox = es.x;
                es.oy = es.y;
                es.oz = es.z;
            }
            defaultSize(t, es.w, es.h);
            es.hp = es.maxHp = 0;
            if (game::isLivingType(t)) {
                es.hp    = ((mc::LivingEntity*) e)->getHealth();
                es.maxHp = code::Func<float, 0x0257F6A8, mc::LivingEntity*>()((mc::LivingEntity*) e); // getMaxHealth
            }
            mc::AABB* bb = game::bbox(e);
            if (bb) {
                float w = (float) (bb->max.x - bb->min.x);
                float h = (float) (bb->max.y - bb->min.y);
                if (w > 0.05f && w < 8.0f && h > 0.05f && h < 8.0f) {
                    es.w = w;
                    es.h = h;
                }
            }
            s.count++;
        }
    }
    s.valid = true;
    g_snapFront ^= 1;
}

inline double lerp(double a, double b, float t) { return a + (b - a) * t; }

// --------------------------------------------------------------------- host

inline wchar_t           g_localName[33]    = {}; // for display
inline wchar_t           g_localRawName[33] = {}; // Player::name
inline wchar_t           g_localDispName[33] = {}; // Player::displayName
inline mc::LocalPlayer*  g_lastPlayer    = nullptr;
inline volatile bool     g_clientLocked  = false; // blocklisted account: client fully off
inline volatile bool     g_isAdmin       = false; // whitelisted account: Admin tab unlocked
inline bool              g_loadAnnounced = false; // "VibeClient loaded" shown once per boot
inline volatile uint64_t g_lastHostTick  = 0;
inline volatile int      g_localGameMode = 0;

// Last client tick of the local player. Menus and the HUD only run while the
// world is ticking (not on the title screen or after leaving a world).
inline volatile uint64_t g_lastClientTick = 0;

inline bool inWorldNow() {
    return g_lastClientTick != 0 && nowMs() - g_lastClientTick < 1000;
}

// Is Minecraft running our own world right now (integrated server ticking)?
inline bool isHost() {
    return g_lastHostTick != 0 && nowMs() - g_lastHostTick < 1500;
}

// Is this server player the one belonging to our console's player 1?
// Matches name or display name (whichever both sides have), else position.
inline bool isHostPlayer(mc::ServerPlayer* sp) {
    if (!game::valid(sp)) return false;
    wchar_t n[33];
    bool compared = false;
    if (g_localRawName[0] && game::playerRawName((mc::Player*) sp, n, 33) > 0) {
        if (wideEq(n, g_localRawName)) return true;
        compared = true;
    }
    if (g_localDispName[0] && game::playerDisplayName((mc::Player*) sp, n, 33) > 0) {
        if (wideEq(n, g_localDispName)) return true;
        compared = true;
    }
    if (compared) return false;
    // no names: same position as our local player
    const Snapshot& s = snap();
    if (!s.valid) return false;
    mc::Vec3& sp_pos = game::pos((mc::Entity*) sp);
    double dx = sp_pos.x - s.px, dy = sp_pos.y - s.py, dz = sp_pos.z - s.pz;
    return dx * dx + dy * dy + dz * dz < 4.0;
}

// Accent color of the GUI (Colors module), 0xRRGGBB
uint32_t accentRGB();

// --------------------------------------------------------------- chat queue
// Text typed on the GamePad keyboard (WorldChat), sent on the server thread.

inline wchar_t       g_chatOut[141];
inline volatile bool g_chatPending = false;

} // namespace cl
