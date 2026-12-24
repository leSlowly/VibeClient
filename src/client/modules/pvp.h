#pragma once

// ---------------------------------------------------------------------------
// Batch 1, the long codes: AimAssist (Aimbot / EasyHitArrow / dpad aimbot),
// Hitbox (kairi1255's expandable hitbox), NoSlow, NoClip, AutoGapple,
// AutoRespawn, HealthTags (Player HP Display), Zoom (adjustable zoom),
// InfoHUD (Show FPS / CPS / real time) and Keystrokes. Rebuilt on the
// client's own systems instead of copying the assembly.
// ---------------------------------------------------------------------------

namespace cl {
namespace mods {

using namespace game;

namespace pvp {
inline float wrapDeg(float a) {
    while (a > 180.0f) a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    return a;
}
inline float toDeg(double r) { return (float) (r * 57.29577951308232); }

// Item in the main hand (LivingEntity::getMainHandItem, r4 = return slot).
inline mc::Item* heldItem(mc::LivingEntity* e) {
    SharedPtrRaw held = {nullptr, 0};
    code::Func<void, 0x02580CBC, mc::LivingEntity*, SharedPtrRaw*>()(e, &held);
    mc::Item* it = valid(held.ptr) ? *(mc::Item**) ((uint8_t*) held.ptr + 0x10) : nullptr;
    if (held.cnt) code::Func<void, 0x0323E814, uint32_t*, int>()(&held.cnt, 2);
    return it;
}
} // namespace pvp

// ----------------------------------------------------------------- AimAssist
struct AimAssist : Module {
    FloatSetting range{this, "Range", 6.0f, 3.0f, 64.0f, 1.0f};
    IntSetting   fov{this, "FOV", 60, 10, 180, 10, "deg"};
    IntSetting   speed{this, "Speed", 4, 1, 10, 1, ""};
    TargetFilter filter{this};
    BoolSetting  bow{this, "Bow Aim", true};
    BoolSetting  whileAttack{this, "Only Attacking", false};

    AimAssist()
        : Module("AimAssist", CAT_COMBAT,
                 "Turns your view to the target nearest your crosshair. Bow Aim leads and lobs arrows.") {
        filter.players.value = filter.players.def = true;
        filter.hostile.value = filter.hostile.def = false;
    }

    void onPreTick(mc::LocalPlayer* p) override {
        if (input::hideFromGame()) return;
        bool zl = input::held(input::ZL), zr = input::held(input::ZR);
        bool bowing = bow && zl && pvp::heldItem((mc::LivingEntity*) p) == mc::Item::byId(261);
        if (whileAttack && !zr && !bowing) return;
        mc::Level* l = levelOf(p);
        if (!valid(l)) return;
        mc::Vec3& me = pos(p);
        double ex = me.x, ey = me.y + 1.62, ez = me.z;
        float cy = yaw(p), cp = pitch(p);

        float bestAng = (float) fov.value / 2.0f, ty = 0, tp = 0;
        bool  found = false;
        double r2   = (double) range.value * range.value;
        int n = 0;
        SharedPtrRaw* ents = levelList(l, LVL_ENTITIES, n);
        for (int i = 0; ents && i < n; i++) {
            mc::Entity* e = ents[i].ptr;
            if (!valid(e) || e == (mc::Entity*) p) continue;
            uint32_t t = typeOf(e);
            if (!isLivingType(t) || !filter.wants(t)) continue;
            if (((mc::LivingEntity*) e)->getHealth() <= 0) continue;
            mc::Vec3& tpz = pos(e);
            mc::AABB* bb  = bbox(e);
            double h  = bb ? bb->max.y - bb->min.y : 1.8;
            double dx = tpz.x - ex, dy = tpz.y + h * 0.5 - ey, dz = tpz.z - ez;
            double d2 = dx * dx + dy * dy + dz * dz;
            if (d2 > r2) continue;
            double hd = sqrt(dx * dx + dz * dz);
            float wantYaw = pvp::toDeg(atan2(dz, dx)) - 90.0f;
            float wantPitch = -pvp::toDeg(atan2(dy, hd));
            if (bowing) {
                // arrow: ~3 blocks/tick at full draw, gravity 0.05; lead the target
                double v = 3.0, g = 0.05;
                double tt = hd / v;
                mc::Vec3& mo = motion(e);
                dx += mo.x * tt;
                dz += mo.z * tt;
                hd = sqrt(dx * dx + dz * dz);
                wantYaw = pvp::toDeg(atan2(dz, dx)) - 90.0f;
                double v2 = v * v, root = v2 * v2 - g * (g * hd * hd + 2 * dy * v2);
                if (root >= 0 && hd > 0.1) wantPitch = -pvp::toDeg(atan((v2 - sqrt(root)) / (g * hd)));
            }
            float ang = fabsf(pvp::wrapDeg(wantYaw - cy)) + fabsf(wantPitch - cp);
            if (ang < bestAng) {
                bestAng = ang;
                ty = wantYaw;
                tp = wantPitch;
                found = true;
            }
        }
        if (!found) return;
        float k = speed / 10.0f;
        yaw(p)   = cy + pvp::wrapDeg(ty - cy) * k;
        pitch(p) = cp + (tp - cp) * k;
    }
};

// -------------------------------------------------------------------- Hitbox
// Entity::getPickRadius (base version, used for players) is hooked in
// hooks.h: other players get a bigger box for your crosshair.
struct Hitbox : Module {
    FloatSetting size{this, "Size", 0.3f, 0.1f, 1.5f, 0.1f};
    Hitbox() : Module("Hitbox", CAT_COMBAT, "Other players' hitboxes are bigger for your crosshair.") {}
    void info(char* out, int sz) override { fmt(out, sz, "%.1f", (double) size.value); }
};

// -------------------------------------------------------------------- NoSlow
// LocalPlayer::aiStep multiplies your movement input by 0.2 while you use an
// item (eat, block, draw a bow). The stub jumps over that multiply.
CL_ASM(stub_noslow, "VJMP 0x031ECDA0\n")
CL_PATCHES(P_NOSLOW, {0x031ECD7C, 0x817E08B0, stub_noslow})
CL_PMOD(NoSlow, g_noSlow, "NoSlow", CAT_MOVEMENT, "Full speed while eating, blocking or drawing a bow.", false,
        P_NOSLOW)

// -------------------------------------------------------------------- NoClip
// Entity+0x1DC = noPhysics (Entity::move skips collisions when it's set).
struct NoClip : Module {
    FloatSetting speed{this, "Speed", 1.0f, 0.2f, 3.0f, 0.1f};
    NoClip() : Module("NoClip", CAT_MOVEMENT, "Fly through blocks. D-Pad Up/Down for height. Best in your own world.") {}
    void onPreTick(mc::LocalPlayer* p) override {
        *((uint8_t*) p + 0x1DC) = 1;
        float fwd, right;
        input::moveInput(fwd, right);
        double dx, dz;
        mc::Vec3& m = motion(p);
        if (moveDir(yaw(p), fwd, right, dx, dz)) {
            m.x = dx * speed * 0.5;
            m.z = dz * speed * 0.5;
        } else {
            m.x = m.z = 0;
        }
        m.y = verticalInput(speed * 0.4f);
    }
    void onDisable(mc::LocalPlayer* p) override { *((uint8_t*) p + 0x1DC) = 0; }
};

// ---------------------------------------------------------------- AutoGapple
// Low health: switch to a golden apple in the hotbar, eat it, switch back.
struct AutoGapple : Module {
    IntSetting health{this, "Health", 10, 2, 18, 1, "hp"};
    int savedSlot = -1, timer = 0;
    AutoGapple() : Module("AutoGapple", CAT_COMBAT, "Eats a golden apple from your hotbar when your health is low.") {}

    static int findGapple(mc::Inventory* inv) {
        mc::Item* gap  = mc::Item::byId(322);
        int       slot = -1;
        for (int i = 0; i < 9 && slot < 0; i++) {
            SharedPtrRaw it = {nullptr, 0};
            code::Func<void, 0x024A0B9C, mc::Inventory*, SharedPtrRaw*, int>()(inv, &it, i); // Inventory::getItem
            if (valid(it.ptr) && *(int*) ((uint8_t*) it.ptr + 8) > 0 &&
                *(mc::Item**) ((uint8_t*) it.ptr + 0x10) == gap)
                slot = i;
            if (it.cnt) code::Func<void, 0x0323E814, uint32_t*, int>()(&it.cnt, 2);
        }
        return slot;
    }
    void onPreTick(mc::LocalPlayer* p) override {
        mc::Inventory* inv = inventory((mc::Player*) p);
        if (!valid(inv)) return;
        int& sel = *(int*) ((uint8_t*) inv + 0x6C); // Inventory::selected
        if (timer > 0) {
            timer--;
            input::g_injNext.hold |= input::ZL; // keep eating
            if (timer == 0 && savedSlot >= 0) {
                sel       = savedSlot;
                savedSlot = -1;
            }
            return;
        }
        float hp = p->getHealth();
        if (hp <= 0 || hp > (float) health.value || input::hideFromGame()) return;
        int slot = findGapple(inv);
        if (slot < 0) return;
        savedSlot = sel;
        sel       = slot;
        timer     = 40; // eating takes 32 ticks
    }
    void onDisable(mc::LocalPlayer* p) override {
        if (savedSlot >= 0) {
            mc::Inventory* inv = inventory((mc::Player*) p);
            if (valid(inv)) *(int*) ((uint8_t*) inv + 0x6C) = savedSlot;
        }
        savedSlot = -1;
        timer     = 0;
    }
};

// --------------------------------------------------------------- AutoRespawn
// Presses the death screen's own Respawn button: UIScene_DeathMenu::tick is
// hooked (hooks.h), and after the delay it calls the scene's handlePress(0),
// exactly what pressing Respawn does. The game then respawns you and closes
// the screen. (Calling LocalPlayer::respawn or the respawn action directly
// left the death screen open.)
struct AutoRespawn : Module {
    IntSetting delay{this, "Delay", 1, 0, 5, 1, "s"};
    void*    scene     = nullptr;
    uint64_t firstSeen = 0;
    AutoRespawn() : Module("AutoRespawn", CAT_PLAYER, "Presses Respawn on the death screen for you.") {}

    void onDeathMenuTick(uint8_t* sc) {
        if (sc != scene) {
            scene     = sc;
            firstSeen = nowMs();
            return;
        }
        if (sc[0xC8]) return; // already pressed (handlePress sets this)
        if (nowMs() - firstSeen < (uint64_t) delay * 1000 + 300) return;
        code::Func<void, 0x02EFDC48, void*, int, int>()(sc, 0, 0); // UIScene_DeathMenu::handlePress(Respawn)
        scene = nullptr; // a later death screen may reuse this address: start its timer fresh
    }
};

// ---------------------------------------------------------------- HealthTags
// Health bars above players (and mobs if you want), drawn in the world.
struct HealthTags : Module {
    BoolSetting mobs{this, "Mobs", false};
    BoolSetting walls{this, "Through Walls", true};
    HealthTags() : Module("HealthTags", CAT_RENDER, "Health bar above every player.") {}
    void onRender3D(float a) override {
        const Snapshot& s = snap();
        if (!s.valid) return;
        double cx = camX(), cz = camZ();
        draw::begin3D(walls);
        for (int i = 0; i < s.count; i++) {
            const EntSnap& e = s.ents[i];
            bool player = isPlayerType(e.type);
            if (!(player || (mobs && isLivingType(e.type))) || e.maxHp <= 0) continue;
            double x = lerp(e.ox, e.x, a), y = lerp(e.oy, e.y, a) + e.h + 0.35, z = lerp(e.oz, e.z, a);
            double dx = x - cx, dz = z - cz, d = sqrt(dx * dx + dz * dz);
            if (d < 0.01) continue;
            double px = -dz / d * 0.5, pz = dx / d * 0.5; // half a block, across the view
            float f = e.hp / e.maxHp;
            if (f < 0) f = 0;
            if (f > 1) f = 1;
            uint32_t col = f > 0.6f ? 0x3CD23C : f > 0.3f ? 0xE6C828 : 0xDC2828;
            draw::line(x - px, y, z - pz, x + px, y, z + pz, 0x202020, 200, 6.0f);
            if (f > 0)
                draw::line(x - px, y, z - pz, x - px + 2 * px * f, y, z - pz + 2 * pz * f, col, 255, 4.0f);
        }
        draw::end3D();
    }
};

// ---------------------------------------------------------------------- Zoom
// GameRenderer::getFov is hooked (hooks.h) and divided by the factor.
inline const char* const ZOOM_KEYS[] = {"Always", "Hold Left"};
struct Zoom : Module {
    FloatSetting factor{this, "Factor", 4.0f, 1.5f, 10.0f, 0.5f};
    EnumSetting  key{this, "Key", 1, ZOOM_KEYS, 2};
    volatile bool active = false;
    Zoom() : Module("Zoom", CAT_RENDER, "OptiFine-style zoom. Hold D-Pad Left (or always on).") {}
    void onPreTick(mc::LocalPlayer*) override {
        if (key == 0) {
            active = true;
            return;
        }
        input::g_injNext.mask |= input::LEFT;
        active = !input::hideFromGame() && input::held(input::LEFT);
    }
    void onDisable(mc::LocalPlayer*) override { active = false; }
};

// ------------------------------------------------------------------- InfoHUD
struct InfoHUD : Module {
    BoolSetting fps{this, "FPS", true};
    BoolSetting cps{this, "CPS", true};
    BoolSetting clock{this, "Clock", true};
    BoolSetting ping{this, "Players", false};
    int      frames = 0, shownFps = 0;
    uint64_t fpsStart = 0;
    uint64_t clicks[32] = {};
    int      clickHead  = 0;
    uint32_t prevHold   = 0;
    InfoHUD() : Module("InfoHUD", CAT_RENDER, "FPS, clicks per second and the time, bottom left.") {}

    int cpsNow() const {
        uint64_t now = nowMs();
        int n = 0;
        for (uint64_t t : clicks)
            if (t && now - t < 1000) n++;
        return n;
    }
    void onPreTick(mc::LocalPlayer*) override {
        uint32_t h = input::g_hold;
        if ((h & input::ZR) && !(prevHold & input::ZR)) clicks[clickHead++ & 31] = nowMs();
        prevHold = h;
    }
    void onRender2D() override {
        uint64_t now = nowMs();
        frames++;
        if (now - fpsStart >= 1000) {
            shownFps = frames;
            frames   = 0;
            fpsStart = now;
        }
        char line[64];
        float y = draw::SH - 14.0f;
        uint32_t c = 0xFFFFFFFF;
        if (clock) {
            OSCalendarTime ct;
            OSTicksToCalendarTime(OSGetTime(), &ct);
            fmt(line, sizeof(line), "%02d:%02d:%02d", ct.tm_hour, ct.tm_min, ct.tm_sec);
            draw::text(line, 6, y, c, 0.75f);
            y -= 11;
        }
        if (cps) {
            fmt(line, sizeof(line), "CPS: %d", cpsNow());
            draw::text(line, 6, y, c, 0.75f);
            y -= 11;
        }
        if (fps) {
            fmt(line, sizeof(line), "FPS: %d", shownFps);
            draw::text(line, 6, y, c, 0.75f);
            y -= 11;
        }
        if (ping) {
            mc::PlayerList* l = nullptr;
            mc::MinecraftServer* srv = server();
            if (srv) l = srv->getPlayers();
            if (valid(l)) {
                fmt(line, sizeof(line), "Players: %d", l->players.size());
                draw::text(line, 6, y, c, 0.75f);
            }
        }
    }
};

// ---------------------------------------------------------------- Keystrokes
struct Keystrokes : Module {
    Keystrokes() : Module("Keystrokes", CAT_RENDER, "Shows the buttons you press (ZL, ZR, A, B, L, R) bottom right.") {}
    void key(const char* label, float x, float y, float w, uint32_t btn) {
        bool on = input::held(btn);
        draw::rect(x, y, w, 14, on ? (0xC0000000 | accentRGB()) : 0x80101010);
        draw::textCentered(label, x + w / 2, y + 3, on ? 0xFF000000 : 0xFFFFFFFF, 0.7f);
    }
    void onRender2D() override {
        float x = draw::SW - 70.0f, y = draw::SH - 66.0f;
        key("ZL", x, y, 31, input::ZL);
        key("ZR", x + 33, y, 31, input::ZR);
        key("L", x, y + 16, 31, input::L);
        key("R", x + 33, y + 16, 31, input::R);
        key("B", x, y + 32, 31, input::B);
        key("A", x + 33, y + 32, 31, input::A);
    }
};

// ----------------------------------------------------------------- SwapHands
// Main hand <-> offhand, like the code list's "Change Item To Other Hand":
// ServerboundPlayerActionPacket(SWAP_HELD_ITEMS = 6, BlockPos 0, Direction DOWN)
// sent to the server. The server does the swap itself, so it works in any
// world, host or not, with any item.
inline const char* const SWAP_BINDS[] = {"Minus+Left", "None"};
struct SwapHands : Module {
    EnumSetting   bind{this, "Bind", 0, SWAP_BINDS, 2};
    ActionSetting now{this, "Swap Now"};
    uint32_t prevHold = 0;
    SwapHands()
        : Module("SwapHands", CAT_PLAYER, "Swap the item in your hand into the offhand (Minus + D-Pad Left). Any world.") {}

    static void swap(mc::LocalPlayer* p) {
        void* conn = *(void**) ((uint8_t*) p + 0x878); // ClientPacketListener
        if (!valid(conn)) return;
        mc::BlockPos zero(0, 0, 0);
        void* down = *(void**) DPTR(0x104C24A0);       // Direction::DOWN
        mc::Packet* pk = code::Func<mc::Packet*, 0x028AEC5C, void*, int, const mc::BlockPos&, void*, int>()(
            nullptr, 6, zero, down, 0);                // ServerboundPlayerActionPacket(SWAP_HELD_ITEMS)
        if (!valid(pk)) return;
        mc_boost::shared_ptr<mc::Packet> sp(pk);
        code::Func<void, 0x0304A5D8, void*, const mc_boost::shared_ptr<mc::Packet>&>()(conn, sp); // send
    }
    void onPostTick(mc::LocalPlayer* p) override {
        uint32_t h       = input::hideFromGame() ? 0 : input::g_hold;
        uint32_t pressed = h & ~prevHold;
        prevHold         = h;
        bool go          = now.take();
        if (bind == 0 && (h & input::MINUS)) {
            input::g_injNext.mask |= input::LEFT;
            if (pressed & input::LEFT) go = true;
        }
        if (go) swap(p);
    }
};
inline SwapHands g_swapHands;

// ----------------------------------------------------------------- AutoTotem
// Keeps a totem in your offhand. When it pops (the offhand goes empty) the same
// item type is found in the hotbar and moved into the offhand: select that slot
// (server only, via SetCarriedItem), SWAP_HELD_ITEMS, then reselect your weapon.
// No totem id needed - it matches whatever you last held in the offhand, so it
// works whatever the item is. Server does the swap, so it works in any world.
struct AutoTotem : Module {
    mc::Item* lastOff = nullptr;
    int       cd      = 0;
    bool      armed   = true; // one refill per pop; re-armed once the offhand is confirmed full again
    AutoTotem()
        : Module("AutoTotem", CAT_COMBAT, "Refills your offhand from the hotbar the moment a totem pops. Any world.",
                 false) {}

    static mc::Item* itemOf(SharedPtrRaw& s, int* cnt) {
        mc::Item* it = nullptr;
        int       c  = 0;
        if (valid(s.ptr)) {
            it = *(mc::Item**) ((uint8_t*) s.ptr + 0x10);
            c  = *(int*) ((uint8_t*) s.ptr + 8);
        }
        if (cnt) *cnt = c;
        return it;
    }
    static void selectSlot(mc::LocalPlayer* p, int slot) {
        void* conn = *(void**) ((uint8_t*) p + 0x878);
        if (!valid(conn)) return;
        mc::Packet* pk = code::Func<mc::Packet*, 0x028B0550, void*, int>()(nullptr, slot); // ServerboundSetCarriedItem
        if (!valid(pk)) return;
        mc_boost::shared_ptr<mc::Packet> sp(pk);
        code::Func<void, 0x0304A5D8, void*, const mc_boost::shared_ptr<mc::Packet>&>()(conn, sp);
    }
    void onPostTick(mc::LocalPlayer* p) override {
        if (!valid(p)) return;
        if (cd > 0) { cd--; return; }
        mc::Inventory* inv = inventory((mc::Player*) p);
        if (!valid(inv)) return;
        // read the offhand
        SharedPtrRaw off = {nullptr, 0};
        code::Func<void, 0x02580CD4, mc::LivingEntity*, SharedPtrRaw*>()((mc::LivingEntity*) p, &off);
        int       offc  = 0;
        mc::Item* offIt = itemOf(off, &offc);
        if (off.cnt) code::Func<void, 0x0323E814, uint32_t*, int>()(&off.cnt, 2);
        if (offIt && offc > 0) { lastOff = offIt; armed = true; return; } // holding one -> re-arm for next pop
        if (!lastOff) return;                               // nothing to track yet
        if (!armed) return;                                 // already refilled for this pop; wait for offhand to sync
        // find the same item in the hotbar (slots 0..8)
        int src = -1;
        for (int s = 0; s < 9; s++) {
            SharedPtrRaw h = {nullptr, 0};
            code::Func<void, 0x024A0B9C, mc::Inventory*, SharedPtrRaw*, uint32_t>()(inv, &h, (uint32_t) s);
            int       c  = 0;
            mc::Item* it = itemOf(h, &c);
            if (h.cnt) code::Func<void, 0x0323E814, uint32_t*, int>()(&h.cnt, 2);
            if (it == lastOff && c > 0) { src = s; break; }
        }
        if (src < 0) return; // no spare in the hotbar
        int sel = *(int*) ((uint8_t*) inv + 0x6C);
        if (sel == src) return;
        selectSlot(p, src);   // server selects the totem slot (client stays on the weapon)
        SwapHands::swap(p);    // totem -> offhand
        selectSlot(p, sel);    // server reselects the weapon
        armed = false;         // only once per pop - don't swap again until the offhand is confirmed full
        cd    = 20;            // ~1s for the server to sync the new offhand item back before re-checking
    }
};
inline AutoTotem g_autoTotem;

inline void syncPatchesPvp() { g_noSlow.sync(); }

inline AimAssist   g_aimAssist;
inline Hitbox      g_hitbox;
inline NoClip      g_noClip;
inline AutoGapple  g_autoGapple;
inline AutoRespawn g_autoRespawn;
inline HealthTags  g_healthTags;
inline Zoom        g_zoom;
inline InfoHUD     g_infoHud;
inline Keystrokes  g_keystrokes;

} // namespace mods
} // namespace cl
