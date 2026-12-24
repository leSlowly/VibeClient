#pragma once

// ------------------------------------------------------------- Movement

namespace cl {
namespace mods {

using namespace game;

// D-Pad Up / Down as fly up / down (hidden from the game while used)
inline float verticalInput(float speed) {
    input::g_injNext.mask |= input::UP | input::DOWN;
    if (input::held(input::UP)) return speed;
    if (input::held(input::DOWN)) return -speed;
    return 0.0f;
}

// ------------------------------------------------------------------ AutoWalk
struct AutoWalk : Module {
    AutoWalk() : Module("AutoWalk", CAT_MOVEMENT, "Holds the left stick forward.", false, false) {}
    void onPostTick(mc::LocalPlayer*) override {
        input::g_injNext.setLY = true;
        input::g_injNext.ly    = 1.0f;
    }
};

// ------------------------------------------------------------------ BoatFly
struct BoatFly : Module {
    FloatSetting speed{this, "Speed", 1.0f, 0.2f, 4.0f, 0.1f};
    FloatSetting vspeed{this, "Vertical", 0.4f, 0.1f, 2.0f, 0.1f};
    BoatFly() : Module("BoatFly", CAT_MOVEMENT, "Fly with boats - turns with your camera. D-Pad Up/Down: up/down.") {}
    void onPreTick(mc::LocalPlayer* p) override {
        mc::Entity* v = vehicle(p);
        if (!v || typeOf(v) != T_BOAT) return;
        float fwd, right;
        input::moveInput(fwd, right);
        double dx, dz;
        mc::Vec3& m = motion(v);
        if (moveDir(yaw(p), fwd, right, dx, dz)) {
            m.x = dx * speed * 0.5;
            m.z = dz * speed * 0.5;
        } else {
            m.x = m.z = 0; // no input -> stop dead, no sliding
        }
        m.y = verticalInput(vspeed);
        // Face the boat the way the camera looks and hold it level every tick.
        // This also stops the water-style spin when airborne (the game's boat
        // rotation gets overwritten before it can drift).
        float yw                    = yaw(p);
        yaw(v)                      = yw;
        pitch(v)                    = 0.0f;
        at<float>(v, ENT_OLD_YAW)   = yw;  // kill interpolation spin
        at<float>(v, ENT_OLD_PITCH) = 0.0f;
    }
};

// ---------------------------------------------------------------- ElytraFly
struct ElytraFly : Module {
    FloatSetting speed{this, "Speed", 1.0f, 0.2f, 4.0f, 0.1f};
    FloatSetting vspeed{this, "Vertical", 0.5f, 0.1f, 2.0f, 0.1f};
    ElytraFly() : Module("ElytraFly", CAT_MOVEMENT, "Full control while gliding. D-Pad Up/Down: up/down.") {}
    void onPreTick(mc::LocalPlayer* p) override {
        if (!p->getSharedFlag(7)) return; // 7 = fall flying (elytra)
        float fwd, right;
        input::moveInput(fwd, right);
        double dx, dz;
        mc::Vec3& m = motion(p);
        if (moveDir(yaw(p), fwd, right, dx, dz)) {
            m.x = dx * speed;
            m.z = dz * speed;
        } else {
            m.x = m.z = 0;
        }
        m.y = verticalInput(vspeed);
    }
};

// -------------------------------------------------------------- EntitySpeed
struct EntitySpeed : Module {
    FloatSetting speed{this, "Speed", 1.0f, 0.2f, 4.0f, 0.1f};
    EntitySpeed() : Module("EntitySpeed", CAT_MOVEMENT, "Faster horses, pigs and boats.") {}
    void onPreTick(mc::LocalPlayer* p) override {
        mc::Entity* v = vehicle(p);
        if (!v) return;
        float fwd, right;
        input::moveInput(fwd, right);
        double dx, dz;
        if (!moveDir(yaw(p), fwd, right, dx, dz)) return;
        mc::Vec3& m = motion(v);
        m.x = dx * speed * 0.5;
        m.z = dz * speed * 0.5;
    }
    void info(char* out, int size) override { fmt(out, size, "%.1f", (double) speed.value); }
};

// ------------------------------------------------------------------- Flight
inline const char* const FLIGHT_MODES[] = {"Vanilla", "Motion"};
struct Flight : Module {
    EnumSetting  mode{this, "Mode", 0, FLIGHT_MODES, 2};
    FloatSetting speed{this, "Speed", 1.0f, 0.2f, 5.0f, 0.1f};
    bool savedCanFly = false;
    Flight() : Module("Flight", CAT_MOVEMENT, "Vanilla: creative-style flying. Motion: D-Pad Up/Down for height.") {}
    void onEnable(mc::LocalPlayer* p) override { savedCanFly = abilities(p).canFly; }
    void onDisable(mc::LocalPlayer* p) override {
        mc::Abilities& ab = abilities(p);
        ab.canFly         = savedCanFly;
        if (!savedCanFly) ab.isFlying = false;
        ab.flySpeed = 0.05f;
    }
    void onPreTick(mc::LocalPlayer* p) override {
        mc::Abilities& ab = abilities(p);
        if (mode == 0) {
            ab.canFly   = true;
            ab.flySpeed = 0.05f * speed;
            return;
        }
        // Motion: we move the player ourselves
        if (!savedCanFly) ab.isFlying = false;
        float fwd, right;
        input::moveInput(fwd, right);
        double dx, dz;
        mc::Vec3& m = motion(p);
        if (moveDir(yaw(p), fwd, right, dx, dz)) {
            m.x = dx * speed * 0.6;
            m.z = dz * speed * 0.6;
        } else {
            m.x = m.z = 0;
        }
        m.y = verticalInput(speed * 0.5f);
    }
    void info(char* out, int size) override { fmt(out, size, "%s", FLIGHT_MODES[mode.value]); }
};

// -------------------------------------------------------------------- Jesus
inline const char* const JESUS_MODES[] = {"Solid", "Dolphin"};
struct Jesus : Module {
    EnumSetting mode{this, "Mode", 0, JESUS_MODES, 2};
    BoolSetting lava{this, "Lava", true};
    Jesus() : Module("Jesus", CAT_MOVEMENT, "Walk on water. Sneak to sink.") {}
    bool liquid(int id) { return isWater(id) || (lava && isLiquid(id)); }
    void onPreTick(mc::LocalPlayer* p) override {
        if (p->isSneaking()) return;
        mc::Level* l = clientLevel();
        if (!l) return;
        mc::Vec3& ps = pos(p);
        mc::Vec3& m  = motion(p);
        int bx = floorToInt(ps.x), bz = floorToInt(ps.z);
        bool inLiquid    = liquid(blockId(l, bx, floorToInt(ps.y + 0.1), bz));
        bool aboveLiquid = !inLiquid && liquid(blockId(l, bx, floorToInt(ps.y - 0.1), bz));
        if (mode == 1) {
            if (inLiquid) m.y = 0.04;
            return;
        }
        if (inLiquid) {
            m.y = 0.11;
        } else if (aboveLiquid && m.y < 0) {
            m.y = 0;
            onGround(p) = true;
        }
    }
};

// ------------------------------------------------------------------- NoFall
struct NoFall : Module {
    NoFall() : Module("NoFall", CAT_MOVEMENT, "No fall damage. Works in any world.") {}

    // Tell the server we're on the ground just before impact, so it never
    // accrues fall distance. Client-side (our own move packet), so it works as
    // a guest too, not just when hosting.
    static void sendGround(mc::LocalPlayer* lp, double x, double y, double z) {
        void* conn = *(void**) ((uint8_t*) lp + 0x878);
        if (!valid(conn)) return;
        void* pk = code::Func<void*, 0x028AD6C4, void*, double, double, double, double, bool, bool>()(
            nullptr, x, y, y, z, true, false); // ServerboundMovePlayerPacket::Pos(onGround=true)
        if (!valid(pk)) return;
        SharedPtrRaw sp = {nullptr, 0};
        code::Func<void*, 0x032404D8, SharedPtrRaw*, void*>()(&sp, pk);
        code::Func<void, 0x0304A5D8, void*, SharedPtrRaw*>()(conn, &sp);
        code::Func<void, 0x0323E814, uint32_t*, int>()(&sp.cnt, 2);
    }

    // Runs AFTER LocalPlayer::tick (so after the game sent its own move packet
    // for this tick): we send a grounded packet last, so the server's final
    // state each tick is "on ground" and it never accrues fall distance.
    void onPostTick(mc::LocalPlayer* p) override {
        if (onGround(p)) return;
        if (motion(p).y >= 0) return; // only while falling
        mc::Vec3& ps = pos(p);
        sendGround(p, ps.x, ps.y, ps.z);
    }
};

// ------------------------------------------------------------------ Parkour
struct Parkour : Module {
    Parkour() : Module("Parkour", CAT_MOVEMENT, "Jumps automatically at block edges.") {}
    void onPreTick(mc::LocalPlayer* p) override {
        if (!onGround(p) || p->isSneaking()) return;
        float fwd, right;
        input::moveInput(fwd, right);
        if (fwd * fwd + right * right < 0.1f) return;
        mc::Level* l = clientLevel();
        if (!l) return;
        mc::Vec3& ps = pos(p);
        mc::Vec3& m  = motion(p);
        int by = floorToInt(ps.y - 0.5);
        if (!isSolid(blockId(l, floorToInt(ps.x), by, floorToInt(ps.z)))) return;
        double nx = ps.x + m.x * 2.5, nz = ps.z + m.z * 2.5;
        if (blockId(l, floorToInt(nx), by, floorToInt(nz)) == B_AIR) p->jumpFromGround();
    }
};

// ----------------------------------------------------------------- Safewalk
struct Safewalk : Module {
    Safewalk() : Module("Safewalk", CAT_MOVEMENT, "Stops you from walking off edges.") {}
    void onPreTick(mc::LocalPlayer* p) override {
        if (!onGround(p) || p->isSneaking()) return;
        mc::Level* l = clientLevel();
        if (!l) return;
        mc::Vec3& ps = pos(p);
        mc::Vec3& m  = motion(p);
        int by = floorToInt(ps.y - 0.5);
        auto airAt = [&](double x, double z) { return blockId(l, floorToInt(x), by, floorToInt(z)) == B_AIR; };
        if (airAt(ps.x, ps.z)) return; // already over an edge, don't trap the player
        double ex = (m.x > 0 ? 0.3 : -0.3);
        double ez = (m.z > 0 ? 0.3 : -0.3);
        if (m.x != 0 && airAt(ps.x + m.x + ex, ps.z)) m.x = 0;
        if (m.z != 0 && airAt(ps.x, ps.z + m.z + ez)) m.z = 0;
    }
};

// -------------------------------------------------------------------- Speed
inline const char* const SPEED_MODES[] = {"Strafe", "Abilities"};
struct Speed : Module {
    EnumSetting  mode{this, "Mode", 0, SPEED_MODES, 2};
    FloatSetting mult{this, "Speed", 1.6f, 1.0f, 5.0f, 0.1f};
    Speed() : Module("Speed", CAT_MOVEMENT, "Strafe: sets your velocity. Abilities: raises walk speed.") {}
    void onDisable(mc::LocalPlayer* p) override { abilities(p).setWalkingSpeed(0.1f); }
    void onPreTick(mc::LocalPlayer* p) override {
        if (mode == 1) {
            abilities(p).setWalkingSpeed(0.1f * mult);
            return;
        }
        if (abilities(p).isFlying) return;
        float fwd, right;
        input::moveInput(fwd, right);
        double dx, dz;
        if (!moveDir(yaw(p), fwd, right, dx, dz)) return;
        mc::Vec3& m = motion(p);
        m.x = dx * 0.2 * mult;
        m.z = dz * 0.2 * mult;
    }
    void info(char* out, int size) override { fmt(out, size, "%s %.1f", SPEED_MODES[mode.value], (double) mult.value); }
};

// ------------------------------------------------------------------- Sprint
inline const char* const SPRINT_MODES[] = {"DoubleTap", "StickClick"};
struct Sprint : Module {
    EnumSetting mode{this, "Mode", 0, SPRINT_MODES, 2};
    uint64_t lastTap = 0;
    Sprint() : Module("Sprint", CAT_MOVEMENT, "Sprints whenever you walk forward.") {}
    void onPostTick(mc::LocalPlayer* p) override {
        float fwd, right;
        input::moveInput(fwd, right);
        if (fwd < 0.7f) return;
        if (mode == 1) {
            input::g_injNext.hold |= input::L3;
            return;
        }
        uint64_t now = nowMs();
        if (!p->getSharedFlag(3) && input::g_sprintTapStart == 0 && now - lastTap > 700) {
            lastTap                  = now;
            input::g_sprintTapStart = now;
        }
    }
};

// --------------------------------------------------------------------- Step
struct Step : Module {
    FloatSetting height{this, "Height", 1.0f, 0.5f, 3.0f, 0.5f};
    Step() : Module("Step", CAT_MOVEMENT, "Walk up full blocks without jumping.") {}
    void onPreTick(mc::LocalPlayer* p) override { stepHeight(p) = height; }
    void onDisable(mc::LocalPlayer* p) override { stepHeight(p) = 0.6f; }
    void info(char* out, int size) override { fmt(out, size, "%.1f", (double) height.value); }
};

// ----------------------------------------------------------------- Velocity
struct Velocity : Module {
    IntSetting horizontal{this, "Horizontal", 0, 0, 100, 10, "%"};
    IntSetting vertical{this, "Vertical", 0, 0, 100, 10, "%"};
    float lastHealth = 0;
    int   ticks      = 0;
    Velocity() : Module("Velocity", CAT_MOVEMENT, "Cancels knockback for a moment after taking damage.") {}
    void onEnable(mc::LocalPlayer* p) override {
        lastHealth = p->getHealth();
        ticks      = 0;
    }
    void onPreTick(mc::LocalPlayer* p) override {
        float h = p->getHealth();
        if (h > 0 && h < lastHealth - 0.01f) ticks = 4;
        lastHealth = h;
        if (ticks <= 0) return;
        ticks--;
        mc::Vec3& m = motion(p);
        m.x *= horizontal / 100.0;
        m.z *= horizontal / 100.0;
        if (m.y > 0) m.y *= vertical / 100.0;
    }
    void info(char* out, int size) override { fmt(out, size, "%d%%", horizontal.value); }
};

// ---------------------------------------------------------------- HighJump
// Ported from OpenDiamond. Overwrites the jump-velocity constant (0.42 vanilla)
// so you launch higher; the original value is captured and restored on disable.
struct HighJump : Module {
    FloatSetting power{this, "Power", 1.0f, 0.42f, 5.0f, 0.1f, 2};
    float orig = 0.42f;
    bool  have = false;
    HighJump() : Module("HighJump", CAT_MOVEMENT, "Jump much higher. Works in any world.") {}
    volatile float* field() { return (volatile float*) DPTR(0x101688D4); } // jump motion.y constant
    void onEnable(mc::LocalPlayer*) override { if (!have) { orig = *field(); have = true; } }
    void onPostTick(mc::LocalPlayer*) override { *field() = power; }
    void onDisable(mc::LocalPlayer*) override { if (have) *field() = orig; }
    void info(char* out, int size) override { fmt(out, size, "%.2f", (double) power.value); }
};

// ------------------------------------------------------------------- Spider
// Ported from OpenDiamond. Walk into a wall and you climb it; a small hop when
// you step off. Client-side.
struct Spider : Module {
    FloatSetting speed{this, "Speed", 2.0f, 0.0f, 10.0f, 0.5f, 1};
    bool stopFlag = false;
    Spider() : Module("Spider", CAT_MOVEMENT, "Climb walls by walking into them. Works in any world.") {}
    void onPostTick(mc::LocalPlayer* p) override {
        mc::Vec3& m = motion(p);
        if (!collidedH(p)) {           // not against a wall
            if (stopFlag) m.y = 0.2;   // one small hop as you leave it
            stopFlag = false;
        } else {                       // against a wall: rise up it
            m.y      = (double) speed / 10.0;
            stopFlag = true;
        }
    }
};

inline AutoWalk    g_autoWalk;
inline HighJump    g_highJump;
inline Spider      g_spider;
inline BoatFly     g_boatFly;
inline ElytraFly   g_elytraFly;
inline EntitySpeed g_entitySpeed;
inline Flight      g_flight;
inline Jesus       g_jesus;
inline NoFall      g_noFall;
inline Parkour     g_parkour;
inline Safewalk    g_safewalk;
inline Speed       g_speed;
inline Sprint      g_sprint;
inline Step        g_step;
inline Velocity    g_velocity;

} // namespace mods
} // namespace cl
