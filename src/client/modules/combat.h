#pragma once

// ---------------------------------------------------------------- Combat
// Attacks happen on the integrated server (ServerPlayer::attack), so these
// only work in worlds you host.

namespace cl {
namespace mods {

using namespace game;

inline volatile bool g_clientSwing = false; // swing animation for the local player

struct TargetFilter {
    BoolSetting players;
    BoolSetting hostile;
    BoolSetting passive;
    TargetFilter(Module* m)
        : players(m, "Players", false), hostile(m, "Hostile", true), passive(m, "Passive", false) {}
    bool wants(uint32_t t) const {
        if (isPlayerType(t)) return players;
        if (isHostileType(t)) return hostile;
        if (isPassiveType(t)) return passive;
        return false;
    }
};

struct Target {
    mc::Entity*  e;
    SharedPtrRaw sp;
    double       dist2;
};

// Living entities around a server player that pass the filter, nearest first.
inline int findTargets(mc::ServerPlayer* self, const TargetFilter& f, double range, Target* out, int max) {
    mc::Level* l = levelOf(self);
    if (!valid(l)) return 0;
    mc::Vec3& me = pos(self);
    int found    = 0;
    int n              = 0;
    SharedPtrRaw* list = levelList(l, LVL_ENTITIES, n);
    for (int i = 0; list && i < n; i++) {
        mc::Entity* e = list[i].ptr;
        if (!valid(e) || e == (mc::Entity*) self) continue;
        uint32_t t = typeOf(e);
        if (!isLivingType(t) || !f.wants(t)) continue;
        mc::Vec3& ep = pos(e);
        double dx = ep.x - me.x, dy = (ep.y + 0.9) - (me.y + 1.62), dz = ep.z - me.z;
        double d2 = dx * dx + dy * dy + dz * dz;
        if (d2 > range * range) continue;
        if (((mc::LivingEntity*) e)->getHealth() <= 0) continue;
        // insert sorted
        int j = found < max ? found : max - 1;
        if (found >= max && d2 >= out[j].dist2) continue;
        while (j > 0 && out[j - 1].dist2 > d2) {
            out[j] = out[j - 1];
            j--;
        }
        out[j] = {e, list[i], d2};
        if (found < max) found++;
    }
    return found;
}

// ServerPlayer::attack takes shared_ptr<Entity> by value. Like the game's own
// callers: pass a copy, hold a reference for the call, drop it afterwards
// (the level list keeps its own reference, so the count never reaches 0 here).
inline void attack(mc::ServerPlayer* self, Target& t, bool swing) {
    uint32_t* cnt = (uint32_t*) t.sp.cnt;
    if (!valid(t.sp.ptr) || !valid(cnt) || __atomic_load_n(cnt, __ATOMIC_SEQ_CST) == 0) return;
    __atomic_add_fetch(cnt, 1u, __ATOMIC_SEQ_CST);
    mc_boost::shared_ptr<mc::Entity> ref(t.sp.ptr, t.sp.cnt);
    self->attack(ref);
    uint32_t c = __atomic_load_n(cnt, __ATOMIC_SEQ_CST);
    while (c > 1 && !__atomic_compare_exchange_n(cnt, &c, c - 1, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {
    }
    if (swing) {
        self->swing(mc::InteractionHand::MAIN_HAND);
        g_clientSwing = true;
    }
}

// --------------------------------------------------------------------- Aura
// Client-side Aura (rebuilt from Kaura V4 by Katope / Inupong's codes): works
// in any world, not just as host. Attacks go through the game's own path
// (LocalPlayer::DoAutoAttackOnTouch -> MultiPlayerGameMode::attack, which
// sends ServerboundInteractPacket), so the server sees a normal hit.
// The server only accepts hits within 6 blocks (36.0 in handleInteract).
// Infinity mode gets around that like Kaura's TP aura: position packets to
// next to the target, hit, position packets back.

namespace aura {
// ServerboundMovePlayerPacket::Pos(x, y, y, z, onGround, flag), sent through
// LocalPlayer+0x878 (ClientPacketListener), like LocalPlayer::sendPosition.
inline void sendPos(mc::LocalPlayer* lp, double x, double y, double z, bool ground) {
    void* conn = *(void**) ((uint8_t*) lp + 0x878);
    if (!valid(conn)) return;
    void* pk = code::Func<void*, 0x028AD6C4, void*, double, double, double, double, bool, bool>()(nullptr, x, y, y, z,
                                                                                                    ground, false);
    if (!valid(pk)) return;
    SharedPtrRaw sp = {nullptr, 0};
    code::Func<void*, 0x032404D8, SharedPtrRaw*, void*>()(&sp, pk);           // shared_ptr<Packet>(Pos*)
    code::Func<void, 0x0304A5D8, void*, SharedPtrRaw*>()(conn, &sp);          // ClientPacketListener::send
    code::Func<void, 0x0323E814, uint32_t*, int>()(&sp.cnt, 2);               // ~shared_count
}

// Hit like a touch-screen attack: the game finds the game mode, sends the
// packet and resets the attack timer. Same reference handling as attack().
inline void hit(mc::LocalPlayer* lp, SharedPtrRaw& t) {
    uint32_t* cnt = (uint32_t*) t.cnt;
    if (!valid(t.ptr) || !valid(cnt) || __atomic_load_n(cnt, __ATOMIC_SEQ_CST) == 0) return;
    __atomic_add_fetch(cnt, 1u, __ATOMIC_SEQ_CST);
    SharedPtrRaw tmp = t;
    code::Func<void, 0x031F5074, mc::LocalPlayer*, SharedPtrRaw*>()(lp, &tmp); // LocalPlayer::DoAutoAttackOnTouch
    uint32_t c = __atomic_load_n(cnt, __ATOMIC_SEQ_CST);
    while (c > 1 && !__atomic_compare_exchange_n(cnt, &c, c - 1, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {
    }
}

inline float attackStrength(mc::LocalPlayer* lp) {
    return code::Func<float, 0x027287F4, mc::Player*, float>()((mc::Player*) lp, 0.5f); // Player::getAttackStrengthScale
}

inline double rayBox(const mc::Vec3& o, const mc::Vec3& d, double x1, double y1, double z1, double x2, double y2,
                     double z2) {
    double tmin = 0, tmax = 1e9;
    const double lo[3] = {x1, y1, z1}, hi[3] = {x2, y2, z2};
    const double oo[3] = {o.x, o.y, o.z}, dd[3] = {d.x, d.y, d.z};
    for (int a = 0; a < 3; a++) {
        if (fabs(dd[a]) < 1e-9) {
            if (oo[a] < lo[a] || oo[a] > hi[a]) return -1;
            continue;
        }
        double t1 = (lo[a] - oo[a]) / dd[a], t2 = (hi[a] - oo[a]) / dd[a];
        if (t1 > t2) {
            double tmp = t1;
            t1         = t2;
            t2         = tmp;
        }
        if (t1 > tmin) tmin = t1;
        if (t2 < tmax) tmax = t2;
        if (tmin > tmax) return -1;
    }
    return tmin;
}

inline uint32_t g_rng = 0x1234567u;
inline int rnd100() {
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 17;
    g_rng ^= g_rng << 5;
    return (int) (g_rng % 100u);
}
} // namespace aura

struct Aura : Module {
    static constexpr const char* MODES[3]   = {"Single", "Multi", "Infinity"};
    static constexpr const char* TARGETS[2] = {"All", "Listed"};
    EnumSetting   mode{this, "Mode", 0, MODES, 3};
    FloatSetting  range{this, "Range", 4.0f, 2.0f, 6.0f, 0.5f};
    IntSetting    delay{this, "Speed", 10, 1, 20, 1, "t"};
    BoolSetting   fullHits{this, "Full Hits", false};
    IntSetting    count{this, "Multi Count", 3, 2, 10, 1, ""};
    IntSetting    hitRate{this, "Hit Rate", 100, 10, 100, 10, "%"};
    BoolSetting   crits{this, "Criticals", true};
    EnumSetting   targets{this, "Targets", 0, TARGETS, 2};
    TargetFilter  filter{this};
    ActionSetting mark{this, "Mark Looked-at"};
    ActionSetting clear{this, "Clear List"};

    static constexpr int MAX_LIST = 16;
    wchar_t list[MAX_LIST][33] = {};
    int     listCount = 0;
    int     cooldown  = 0;

    Aura()
        : Module("Aura", CAT_COMBAT,
                 "Kaura-style aura for any world. Single, Multi or Infinity (any distance, experimental).", false,
                 false) {
        filter.players.value = true;
        filter.players.def   = true;
    }

    int findInList(const wchar_t* n) const {
        for (int i = 0; i < listCount; i++)
            if (wideEq(list[i], n)) return i;
        return -1;
    }

    bool listed(mc::Entity* e) const {
        if (!isPlayerType(typeOf(e))) return false;
        wchar_t n[33];
        if (playerRawName((mc::Player*) e, n, 33) <= 0) return false;
        return findInList(n) >= 0;
    }

    // Player under the crosshair, through walls, up to 100 blocks.
    void markLookedAt(mc::LocalPlayer* p) {
        mc::Level* l = levelOf(p);
        if (!valid(l)) return;
        mc::Vec3& me = pos(p);
        mc::Vec3 eye(me.x, me.y + 1.62, me.z);
        mc::Vec3 dir = lookVec(yaw(p), pitch(p));
        int n = 0;
        SharedPtrRaw* ents = levelList(l, LVL_ENTITIES, n);
        mc::Entity* best = nullptr;
        double bestD     = 100.0;
        for (int i = 0; ents && i < n; i++) {
            mc::Entity* e = ents[i].ptr;
            if (!valid(e) || e == (mc::Entity*) p || !isPlayerType(typeOf(e))) continue;
            mc::Vec3& ep = pos(e);
            double hit = aura::rayBox(eye, dir, ep.x - 0.5, ep.y, ep.z - 0.5, ep.x + 0.5, ep.y + 1.9, ep.z + 0.5);
            if (hit >= 0 && hit < bestD) {
                bestD = hit;
                best  = e;
            }
        }
        if (!best) {
            notify("Aura: no player in your crosshair");
            return;
        }
        wchar_t name[33];
        if (playerRawName((mc::Player*) best, name, 33) <= 0) return;
        char msg[80], an[33];
        for (int i = 0; i < 33; i++) an[i] = (name[i] && name[i] < 128) ? (char) name[i] : (name[i] ? '?' : 0);
        int idx = findInList(name);
        if (idx >= 0) {
            for (int i = idx; i < listCount - 1; i++) memcpy(list[i], list[i + 1], sizeof(list[0]));
            listCount--;
            fmt(msg, sizeof(msg), "Aura: removed %s", an);
        } else if (listCount < MAX_LIST) {
            memcpy(list[listCount++], name, sizeof(list[0]));
            fmt(msg, sizeof(msg), "Aura: added %s (%d listed)", an, listCount);
        } else {
            fmt(msg, sizeof(msg), "Aura: list full (%d)", MAX_LIST);
        }
        notify(msg);
    }

    void onPreTick(mc::LocalPlayer* p) override {
        if (mark.take()) markLookedAt(p);
        if (clear.take()) {
            listCount = 0;
            notify("Aura: list cleared");
        }
        if (cooldown > 0) {
            cooldown--;
            return;
        }
        if (fullHits && aura::attackStrength(p) < 0.95f) return;

        mc::Level* l = levelOf(p);
        if (!valid(l)) return;
        bool   infinity = mode == 2;
        int    maxHits  = mode == 0 ? 1 : (int) count;
        double r        = infinity ? 100.0 : (double) range.value;
        mc::Vec3& me    = pos(p);
        double mx = me.x, my = me.y, mz = me.z;

        // nearest first
        Target t[10];
        int found = 0, n = 0;
        SharedPtrRaw* ents = levelList(l, LVL_ENTITIES, n);
        for (int i = 0; ents && i < n; i++) {
            mc::Entity* e = ents[i].ptr;
            if (!valid(e) || e == (mc::Entity*) p) continue;
            uint32_t ty = typeOf(e);
            if (!isLivingType(ty) || !filter.wants(ty)) continue;
            if (targets == 1 && !listed(e)) continue;
            if (((mc::LivingEntity*) e)->getHealth() <= 0) continue;
            mc::Vec3& ep = pos(e);
            double dx = ep.x - mx, dy = ep.y - my, dz = ep.z - mz;
            double d2 = dx * dx + dy * dy + dz * dz;
            if (d2 > r * r) continue;
            int j = found < maxHits ? found : maxHits - 1;
            if (found >= maxHits && d2 >= t[j].dist2) continue;
            while (j > 0 && t[j - 1].dist2 > d2) {
                t[j] = t[j - 1];
                j--;
            }
            t[j] = {e, ents[i], d2};
            if (found < maxHits) found++;
        }
        if (found == 0) return;

        bool ground = onGround(p);
        bool swung  = false;
        for (int i = 0; i < found; i++) {
            if (aura::rnd100() >= hitRate) continue;
            mc::Vec3& ep = pos(t[i].e);
            bool tp = infinity && t[i].dist2 > 5.0 * 5.0;
            double hx = mx, hy = my, hz = mz;
            int steps = 0;
            if (tp) {
                // stop 3 blocks short of the target, on its height
                double dx = ep.x - mx, dz = ep.z - mz;
                double dh = sqrt(dx * dx + dz * dz);
                double k  = dh > 3.0 ? (dh - 3.0) / dh : 0.0;
                hx = mx + dx * k;
                hz = mz + dz * k;
                hy = ep.y;
                double dist = sqrt((hx - mx) * (hx - mx) + (hy - my) * (hy - my) + (hz - mz) * (hz - mz));
                steps = (int) (dist / 8.0) + 1;
                for (int s = 1; s <= steps; s++) {
                    double f = (double) s / steps;
                    aura::sendPos(p, mx + (hx - mx) * f, my + (hy - my) * f, mz + (hz - mz) * f, false);
                }
            }
            if (crits && (ground || tp)) {
                aura::sendPos(p, hx, hy + 0.0625, hz, false);
                aura::sendPos(p, hx, hy, hz, false);
            }
            aura::hit(p, t[i].sp);
            if (!swung) {
                p->swing(mc::InteractionHand::MAIN_HAND);
                swung = true;
            }
            if (tp) {
                for (int s = steps - 1; s >= 0; s--) {
                    double f = (double) s / steps;
                    aura::sendPos(p, mx + (hx - mx) * f, my + (hy - my) * f, mz + (hz - mz) * f, s == 0 && ground);
                }
            }
        }
        cooldown = delay;
    }

    void info(char* out, int size) override {
        if (targets == 1) fmt(out, size, "%s %d", MODES[clampi(mode, 0, 2)], listCount);
        else fmt(out, size, "%s", MODES[clampi(mode, 0, 2)]);
    }
};

// --------------------------------------------------------------- TriggerBot
struct TriggerBot : Module {
    FloatSetting range{this, "Range", 4.0f, 2.0f, 6.0f, 0.5f};
    IntSetting   delay{this, "Delay", 10, 1, 20, 1, "t"};
    BoolSetting  crits{this, "Criticals", true};
    TargetFilter filter{this};
    int cooldown = 0;
    TriggerBot()
        : Module("TriggerBot", CAT_COMBAT, "Attacks whatever you look at. Works in any world.", false, false) {
        filter.players.value = true;
        filter.players.def   = true;
    }

    // Client-side like Aura: ray-cast from the eye, hit whatever's under the
    // crosshair through the game's own attack path (works as a guest too).
    void onPreTick(mc::LocalPlayer* p) override {
        if (cooldown > 0) {
            cooldown--;
            return;
        }
        mc::Level* l = levelOf(p);
        if (!valid(l)) return;
        mc::Vec3& me = pos(p);
        mc::Vec3  eye(me.x, me.y + 1.62, me.z);
        mc::Vec3  dir = lookVec(yaw(p), pitch(p));
        double    r   = range.value;

        int           n    = 0;
        SharedPtrRaw* ents = levelList(l, LVL_ENTITIES, n);
        mc::Entity*   bestE  = nullptr;
        SharedPtrRaw  bestSp = {nullptr, 0};
        double        bestD  = 1e9;
        for (int i = 0; ents && i < n; i++) {
            mc::Entity* e = ents[i].ptr;
            if (!valid(e) || e == (mc::Entity*) p) continue;
            uint32_t ty = typeOf(e);
            if (!isLivingType(ty) || !filter.wants(ty)) continue;
            if (((mc::LivingEntity*) e)->getHealth() <= 0) continue;
            double    hit;
            mc::AABB* bb = bbox(e);
            if (bb) {
                hit = aura::rayBox(eye, dir, bb->min.x, bb->min.y, bb->min.z, bb->max.x, bb->max.y, bb->max.z);
            } else {
                mc::Vec3& ep = pos(e);
                hit = aura::rayBox(eye, dir, ep.x - 0.4, ep.y, ep.z - 0.4, ep.x + 0.4, ep.y + 1.8, ep.z + 0.4);
            }
            if (hit >= 0 && hit <= r && hit < bestD) {
                bestD  = hit;
                bestE  = e;
                bestSp = ents[i];
            }
        }
        if (!bestE) return;

        if (crits && onGround(p)) {
            aura::sendPos(p, me.x, me.y + 0.0625, me.z, false);
            aura::sendPos(p, me.x, me.y, me.z, false);
        }
        aura::hit(p, bestSp);
        p->swing(mc::InteractionHand::MAIN_HAND);
        cooldown = delay;
    }
};

inline Aura       g_aura;

// ------------------------------------------------------------------ AutoCrit
// Every melee hit is a critical hit. Same packet trick Aura's Criticals uses
// (a tiny up/down move so the server sees a fall), but applied to your own
// manual hits: the LocalPlayer::DoAutoAttackOnTouch hook sends the two move
// packets just before the attack reaches the server. Forced regardless of
// whether you're on the ground or jumping. Server-side crit, so any world.
struct AutoCrit : Module {
    AutoCrit()
        : Module("AutoCrit", CAT_COMBAT, "Every melee hit crits - on the ground or jumping. Any world.", false) {}
    void beforeAttack(mc::LocalPlayer* p) {
        if (!valid(p)) return;
        mc::Vec3& pp = pos(p);
        aura::sendPos(p, pp.x, pp.y + 0.0625, pp.z, false);
        aura::sendPos(p, pp.x, pp.y, pp.z, false);
    }
};
inline AutoCrit g_autoCrit;
inline TriggerBot g_triggerBot;

// --------------------------------------------------------------- NoHitDelay
// Every hit lands at full strength with no attack cooldown: the game's
// Player::getAttackStrengthScale is forced to 1.0 (see the hook in hooks.h),
// so there's no weak-hit penalty for spamming. Client-side, any world.
struct NoHitDelay : Module {
    NoHitDelay()
        : Module("NoHitDelay", CAT_COMBAT, "No attack cooldown - every hit is full strength. Any world.", false) {}
};
inline NoHitDelay g_noHitDelay;

} // namespace mods
} // namespace cl
