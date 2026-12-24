#pragma once

// ---------------------------------------------------------------------------
// Safe access to game objects.
//
// Offsets marked "CodeLib" come from CodeLib's structs. Offsets marked
// "decomp" are derived from the field order in the LCE decompilation
// (GRAnimated/MinecraftLCE), anchored on CodeLib fields that match it
// (position 0x118, motion 0x130, rotation 0x148, bounding box 0x158).
// ---------------------------------------------------------------------------

namespace cl {
namespace game {

template<typename T>
inline T& at(const void* base, uint32_t off) {
    return *reinterpret_cast<T*>((uint8_t*) base + off);
}

inline bool valid(const void* p) {
    uint32_t a = (uint32_t) p;
    return a >= 0x10000000u && a < 0x50000000u && (a & 3) == 0;
}

// ----------------------------------------------------------------- offsets

constexpr uint32_t ENT_VEHICLE   = 0x0EC; // shared_ptr<Entity>         CodeLib + decomp
constexpr uint32_t ENT_LEVEL     = 0x0F8; // Level*                     CodeLib + decomp
constexpr uint32_t ENT_OLD_POS   = 0x100; // double xo, yo, zo          decomp
constexpr uint32_t ENT_POS       = 0x118; // Vec3                       CodeLib
constexpr uint32_t ENT_MOTION    = 0x130; // Vec3                       CodeLib
constexpr uint32_t ENT_YAW       = 0x148; // float                      CodeLib
constexpr uint32_t ENT_PITCH     = 0x14C; // float                      CodeLib
constexpr uint32_t ENT_OLD_YAW   = 0x150; // float                      CodeLib
constexpr uint32_t ENT_OLD_PITCH = 0x154; // float                      CodeLib
constexpr uint32_t ENT_BBOX      = 0x158; // AABB*                      CodeLib
constexpr uint32_t ENT_ON_GROUND = 0x15C; // bool                       decomp (right after bbox)
constexpr uint32_t ENT_STEP      = 0x1D8; // float maxUpStep            CodeLib ("step")
constexpr uint32_t ENT_VTABLE    = 0x348; // vtable                     CodeLib

constexpr uint32_t PL_INVENTORY  = 0x5F0; // Inventory*                 CodeLib
constexpr uint32_t PL_FOOD       = 0x608; // FoodData                   CodeLib
constexpr uint32_t PL_DISPLAY_NAME = 0x6A0; // wstring displayName       RPX: Player::getDisplayName
constexpr uint32_t PL_ABILITIES  = 0x70C; // Abilities                  RPX: Player::travel / aiStep
constexpr uint32_t PL_NAME       = 0x740; // wstring name               RPX: Player::getName
constexpr uint32_t SP_GAMEMODE   = 0x878; // ServerPlayerGameMode*      RPX: ServerPlayer::setGameMode
                                          // (CodeLib's ServerPlayer::gamemode at 0x868 is wrong)

// Minecraft+0x3C is NOT a level: it points to an array of the three levels
// (RPX: Minecraft::getLevel(int)). Reading it as a Level crashed v0.2 when a
// world loaded. The client level is taken from the local player instead.
constexpr uint32_t MC_LOCALPLAYERS = 0x044; // shared_ptr<LocalPlayer>[4] CodeLib + RPX
constexpr uint32_t LVL_ENTITIES  = 0x034; // vector<shared_ptr<Entity>> RPX: Level::getAllEntities
constexpr uint32_t LVL_PLAYERS   = 0x0C4; // vector<shared_ptr<Player>> RPX
constexpr uint32_t LVL_DIMENSION = 0x130; // Dimension*                 RPX: Level::getBrightness
constexpr uint32_t DIM_BRIGHTNESS_RAMP = 0x014; // float[16]*           RPX: Dimension::getBrightnessRamp

// --------------------------------------------------------- entity types
// eINSTANCEOF values from the LCE decompilation. Format: type flags in the
// upper 3 bytes, id in the low byte. "Derived from" = all base flag bits set.
constexpr uint32_t T_ITEM        = 0x0800000A;
constexpr uint32_t T_XP_ORB      = 0x08000003;
constexpr uint32_t T_BOAT        = 0x08000008;
constexpr uint32_t T_LIVING      = 0x0C000000;
constexpr uint32_t T_ARMOR_STAND = 0x0C000001;
constexpr uint32_t T_PLAYER      = 0x0C800000;
constexpr uint32_t T_MOB         = 0x0D000000;
constexpr uint32_t T_ANIMAL      = 0x0D680000;
constexpr uint32_t T_ENEMY_FLAG  = 0x40000000;
constexpr uint32_t T_ARROW       = 0x8A020000;

inline bool isA(uint32_t type, uint32_t base) {
    if (type == 0) return false;
    if (base & 0xFF) return type == base;
    return (type & base) == base;
}

inline bool isPlayerType(uint32_t t)  { return isA(t, T_PLAYER); }
inline bool isLivingType(uint32_t t)  { return isA(t, T_LIVING); }
inline bool isHostileType(uint32_t t) { return isA(t, T_MOB) && (t & T_ENEMY_FLAG); }
inline bool isPassiveType(uint32_t t) { return isA(t, T_MOB) && !(t & T_ENEMY_FLAG); }
inline bool isItemType(uint32_t t)    { return t == T_ITEM; }

// Calls the entity's GetType() (first virtual, vtable word 3).
// GetType returns a 64-bit eINSTANCEOF (r3 = 0, r4 = type), so it has to be
// called as uint64_t and the low word used.
inline uint32_t typeOf(mc::Entity* e) {
    if (!valid(e)) return 0;
    uint32_t* vt = at<uint32_t*>(e, ENT_VTABLE);
    if (!valid(vt)) return 0;
    uint32_t fn = vt[3];
    if (fn < 0x02000000u || fn >= 0x10000000u) return 0;
    return (uint32_t) ((uint64_t(*)(mc::Entity*)) fn)(e);
}

// -------------------------------------------------------------- accessors

inline mc::Vec3& pos(mc::Entity* e)      { return at<mc::Vec3>(e, ENT_POS); }
inline mc::Vec3& motion(mc::Entity* e)   { return at<mc::Vec3>(e, ENT_MOTION); }
inline double&   oldX(mc::Entity* e)     { return at<double>(e, ENT_OLD_POS); }
inline double&   oldY(mc::Entity* e)     { return at<double>(e, ENT_OLD_POS + 8); }
inline double&   oldZ(mc::Entity* e)     { return at<double>(e, ENT_OLD_POS + 16); }
inline float&    yaw(mc::Entity* e)      { return at<float>(e, ENT_YAW); }
inline float&    pitch(mc::Entity* e)    { return at<float>(e, ENT_PITCH); }
inline float&    oldYaw(mc::Entity* e)   { return at<float>(e, ENT_OLD_YAW); }
inline float&    oldPitch(mc::Entity* e) { return at<float>(e, ENT_OLD_PITCH); }
inline bool&     onGround(mc::Entity* e) { return at<bool>(e, ENT_ON_GROUND); }
inline bool&     collidedH(mc::Entity* e) { return at<bool>(e, ENT_ON_GROUND + 1); } // collidedHorizontally
inline float&    stepHeight(mc::Entity* e) { return at<float>(e, ENT_STEP); }
inline mc::Level* levelOf(mc::Entity* e) { return at<mc::Level*>(e, ENT_LEVEL); }

inline mc::Abilities& abilities(mc::Player* p) { return at<mc::Abilities>(p, PL_ABILITIES); }
inline mc::FoodData&  food(mc::Player* p)      { return at<mc::FoodData>(p, PL_FOOD); }
inline mc::Inventory* inventory(mc::Player* p) { return at<mc::Inventory*>(p, PL_INVENTORY); }
inline mc::ServerPlayerGameMode* gameModeOf(mc::ServerPlayer* sp) {
    mc::ServerPlayerGameMode* gm = at<mc::ServerPlayerGameMode*>(sp, SP_GAMEMODE);
    return valid(gm) ? gm : nullptr;
}

inline mc::Entity* vehicle(mc::Entity* e) {
    mc::Entity* v = at<mc::Entity*>(e, ENT_VEHICLE);
    return valid(v) ? v : nullptr;
}

// Bounding box (nullptr if the pointer looks wrong)
inline mc::AABB* bbox(mc::Entity* e) {
    mc::AABB* b = at<mc::AABB*>(e, ENT_BBOX);
    return valid(b) ? b : nullptr;
}

// Player name the way the game shows it: displayName if set, else name
// (same order as Player::getDisplayName).
inline int playerName(mc::Player* p, wchar_t* out, int max) {
    out[0] = 0;
    if (!valid(p)) return 0;
    int n = readGameWString(at<mstd::wstring>(p, PL_DISPLAY_NAME), out, max);
    if (n == 0) n = readGameWString(at<mstd::wstring>(p, PL_NAME), out, max);
    return n;
}

// The two name fields separately (for matching a server player to ours)
inline int playerRawName(mc::Player* p, wchar_t* out, int max) {
    out[0] = 0;
    return valid(p) ? readGameWString(at<mstd::wstring>(p, PL_NAME), out, max) : 0;
}

inline int playerDisplayName(mc::Player* p, wchar_t* out, int max) {
    out[0] = 0;
    return valid(p) ? readGameWString(at<mstd::wstring>(p, PL_DISPLAY_NAME), out, max) : 0;
}

inline mc::Minecraft* minecraft() {
    mc::Minecraft* m = mc::Minecraft::getInstance();
    return valid(m) ? m : nullptr;
}

// Play the Minecraft UI button-click sound locally (used for the load chime).
// Via OpenLame: play fn 0x02DA7918(UIController*, SoundEvent*). The UIController
// instance is at console 0x109F95E0 and the click SoundEvent* at console
// 0x109C65A8 -> VibeClient (Cemu-base) addresses DPTR(0x104F73E0) / DPTR(0x104C43A8).
inline void playUiClick() {
    void* controller = (void*) DPTR(0x104F73E0);
    void* event      = *(void**) DPTR(0x104C43A8);
    if (controller && valid(event))
        code::Func<void, 0x02DA7918, void*, const void*>()(controller, event);
}

// Local player 0 (split screen players 2-4 are left alone)
inline mc::LocalPlayer* localPlayer() {
    mc::Minecraft* m = minecraft();
    if (!m) return nullptr;
    mc::LocalPlayer* p = at<mc::LocalPlayer*>(m, MC_LOCALPLAYERS);
    if (!valid(p)) p = m->thePlayer;
    return valid(p) ? p : nullptr;
}

// The level the local player is in (client side).
inline mc::Level* clientLevel() {
    mc::LocalPlayer* p = localPlayer();
    if (!p) return nullptr;
    mc::Level* l = levelOf((mc::Entity*) p);
    return valid(l) ? l : nullptr;
}

// Level entity lists are only read from the tick of the thread that owns the
// level (client level: client tick, server level: server tick), so no lock is
// taken. (The level's lock at +8 is an OSFastMutex used by the game itself.)

struct SharedPtrRaw {
    mc::Entity* ptr;
    uint32_t    cnt;
};

struct VectorRaw {
    uint32_t      unk;
    SharedPtrRaw* start;
    SharedPtrRaw* finish;
    SharedPtrRaw* eos;
};

// Returns the element array of a vector<shared_ptr<...>> inside a level,
// or nullptr if it doesn't look sane.
inline SharedPtrRaw* levelList(mc::Level* l, uint32_t off, int& count) {
    count = 0;
    if (!valid(l)) return nullptr;
    VectorRaw* v = (VectorRaw*) ((uint8_t*) l + off);
    if (!v->start || !v->finish) return nullptr;
    if (!valid(v->start) || !valid(v->finish) || v->finish < v->start) return nullptr;
    int n = (int) (v->finish - v->start);
    if (n > 4096) return nullptr;
    count = n;
    return v->start;
}

// ------------------------------------------------------------------ blocks

constexpr int B_AIR = 0, B_BEDROCK = 7, B_WATER_FLOW = 8, B_WATER = 9, B_LAVA_FLOW = 10, B_LAVA = 11;

inline int blockId(mc::Level* l, int x, int y, int z) {
    if (!valid(l) || y < 0 || y > 255) return 0;
    return (int) (l->getBlockId(x, y, z) & 0xFFFF);
}

inline bool isLiquid(int id) { return id >= B_WATER_FLOW && id <= B_LAVA; }
inline bool isWater(int id)  { return id == B_WATER_FLOW || id == B_WATER; }
inline bool isSolid(int id)  { return id != B_AIR && !isLiquid(id); }

// ------------------------------------------------------------------- input

// Movement direction (unit-ish) from stick input and yaw.
// fwd: +1 forward, right: +1 right. Returns false if there is no input.
inline bool moveDir(float yawDeg, float fwd, float right, double& dx, double& dz) {
    float mag = sqrtf(fwd * fwd + right * right);
    if (mag < 0.15f) {
        dx = dz = 0;
        return false;
    }
    if (mag > 1.0f) {
        fwd /= mag;
        right /= mag;
    }
    float r = toRad(yawDeg);
    float s = sinf(r), c = cosf(r);
    dx = -right * c - fwd * s;
    dz = fwd * c - right * s;
    return true;
}

// Look vector from yaw/pitch
inline mc::Vec3 lookVec(float yawDeg, float pitchDeg) {
    float y = toRad(yawDeg), p = toRad(pitchDeg);
    float cp = cosf(p);
    return mc::Vec3(-sinf(y) * cp, -sinf(p), cosf(y) * cp);
}

// ------------------------------------------------------------------ server

inline mc::MinecraftServer* server() {
    mc::MinecraftServer* s = mc::MinecraftServer::getInstance();
    return valid(s) ? s : nullptr;
}

// Camera position used by the renderer (CodeLib, Wii U address)
inline double camX() { return code::Mem(DPTR(0x104CAA18)).as<double>(); }
inline double camY() { return code::Mem(DPTR(0x104CAA20)).as<double>(); }
inline double camZ() { return code::Mem(DPTR(0x104CAA28)).as<double>(); }

} // namespace game
} // namespace cl
