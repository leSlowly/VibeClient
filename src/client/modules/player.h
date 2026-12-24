#pragma once

// ---------------------------------------------------------------- Player

namespace cl {
namespace mods {

using namespace game;

// Effect ids (same as Java)
enum EffectId {
    EFF_SPEED = 1, EFF_HASTE = 3, EFF_STRENGTH = 5, EFF_JUMP = 8, EFF_REGEN = 10, EFF_RESISTANCE = 11,
    EFF_FIRE_RES = 12, EFF_WATER_BREATHING = 13, EFF_NIGHT_VISION = 16, EFF_SATURATION = 23, EFF_LEVITATION = 25
};

// Gives a server player an effect (hidden particles). Host only, server thread.
inline void giveEffect(mc::ServerPlayer* sp, int id, int amplifier, int durationTicks) {
    mc::MobEffect* eff = mc::MobEffect::byId(id);
    if (!valid(eff)) return;
    mc::MobEffectInstance* inst = gameNew<mc::MobEffectInstance>(64, eff);
    if (!inst) return;
    inst->amplifier = amplifier;
    inst->duration  = durationTicks;
    inst->visible   = false;
    sp->addEffect(inst, nullptr);
}

// ----------------------------------------------------------- AntiLevitation
struct AntiLevitation : Module {
    AntiLevitation() : Module("AntiLevitation", CAT_PLAYER, "Shulker bullets can't lift you.") {}
    void onPreTick(mc::LocalPlayer* p) override {
        mc::MobEffect* lev = mc::MobEffect::byId(EFF_LEVITATION);
        if (!valid(lev) || !p->hasEffect(lev)) return;
        mc::Vec3& m = motion(p);
        if (m.y > 0) m.y = onGround(p) ? 0 : -0.08;
    }
};

// ----------------------------------------------------------------- AutoMine
inline const char* const MINE_BUTTONS[] = {"ZR", "ZL"};
struct AutoMine : Module {
    EnumSetting button{this, "Button", 0, MINE_BUTTONS, 2};
    AutoMine() : Module("AutoMine", CAT_PLAYER, "Holds the mine button for you.", false, false) {}
    void onPostTick(mc::LocalPlayer*) override {
        input::g_injNext.hold |= (button == 0) ? input::ZR : input::ZL;
    }
};

// ------------------------------------------------------------------ Effects
struct Effects : Module {
    BoolSetting speed{this, "Speed", true};
    BoolSetting haste{this, "Haste", false};
    BoolSetting jump{this, "Jump Boost", false};
    BoolSetting strength{this, "Strength", false};
    BoolSetting regen{this, "Regeneration", false};
    BoolSetting resistance{this, "Resistance", false};
    BoolSetting fireRes{this, "Fire Resistance", false};
    BoolSetting water{this, "Water Breathing", false};
    BoolSetting nightVision{this, "Night Vision", false};
    BoolSetting saturation{this, "Saturation", false};
    IntSetting  level{this, "Level", 1, 1, 5};
    int timer = 0;
    Effects() : Module("Effects", CAT_PLAYER, "Potion effects of your choice. Your own worlds only.", true) {}
    void onServerEnable(mc::ServerPlayer*) override { timer = 0; }
    void onServerTick(mc::ServerPlayer* sp) override {
        if (timer-- > 0) return;
        timer   = 40;
        int amp = level - 1;
        int dur = 320; // > 10 s, so night vision doesn't flicker
        if (speed) giveEffect(sp, EFF_SPEED, amp, dur);
        if (haste) giveEffect(sp, EFF_HASTE, amp, dur);
        if (jump) giveEffect(sp, EFF_JUMP, amp, dur);
        if (strength) giveEffect(sp, EFF_STRENGTH, amp, dur);
        if (regen) giveEffect(sp, EFF_REGEN, amp, dur);
        if (resistance) giveEffect(sp, EFF_RESISTANCE, amp, dur);
        if (fireRes) giveEffect(sp, EFF_FIRE_RES, 0, dur);
        if (water) giveEffect(sp, EFF_WATER_BREATHING, 0, dur);
        if (nightVision) giveEffect(sp, EFF_NIGHT_VISION, 0, dur);
        if (saturation) giveEffect(sp, EFF_SATURATION, 0, 40);
    }
};

// ------------------------------------------------------------------ Godmode
struct Godmode : Module {
    Godmode() : Module("Godmode", CAT_PLAYER, "No damage, like creative mode. Your own worlds only.", true) {}
    void onServerTick(mc::ServerPlayer* sp) override { abilities(sp).isInvulnerable = true; }
    void onServerDisable(mc::ServerPlayer* sp) override {
        abilities(sp).isInvulnerable = sp->isCreative() || sp->isSpectator();
    }
};

// ------------------------------------------------------------- RotationLock
inline const char* const SNAP_ANGLES[] = {"45", "90"};
struct RotationLock : Module {
    EnumSetting snapTo{this, "Snap", 0, SNAP_ANGLES, 2};
    BoolSetting pitchLock{this, "Lock Pitch", false};
    float lockedYaw = 0;
    RotationLock() : Module("RotationLock", CAT_PLAYER, "Locks your view to a straight direction.") {}
    void onEnable(mc::LocalPlayer* p) override {
        float s   = snapTo == 0 ? 45.0f : 90.0f;
        lockedYaw = roundf(yaw(p) / s) * s;
    }
    void onPostTick(mc::LocalPlayer* p) override {
        yaw(p)    = lockedYaw;
        oldYaw(p) = lockedYaw;
        input::g_injNext.zeroRX = true;
        if (pitchLock) {
            pitch(p)    = 0;
            oldPitch(p) = 0;
            input::g_injNext.zeroRY = true;
        }
    }
};

inline AntiLevitation g_antiLevitation;
inline AutoMine       g_autoMine;
inline Effects        g_effects;
inline Godmode        g_godmode;
inline RotationLock   g_rotationLock;

} // namespace mods
} // namespace cl
