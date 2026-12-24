#pragma once

// ---------------------------------------------------------------------------
// Game hooks and the per-tick / per-frame dispatch to modules.
// ---------------------------------------------------------------------------

namespace cl {

using namespace mods;

inline bool             g_2dHookOk     = false;
inline mc::ServerPlayer* g_lastServerPl = nullptr;
inline bool             g_chatHookTried = false;
void installChatHook();
inline bool             g_weHookTried = false;
inline bool             g_stackHookTried  = false;
void installStackHook();
inline bool             g_tooltipHookTried = false;
void installTooltipHook();
inline bool             g_craftHookTried = false;
inline bool             g_kickHookTried = false;
inline bool             g_gameHooksTried = false;
inline bool             g_pvpHooksTried = false;
inline bool             g_respawnHookTried = false;
inline bool             g_autoCritHookTried = false;
inline bool             g_noHitDelayHookTried = false;
inline bool             g_skyHookTried = false;
inline bool             g_micHookTried = false;
inline bool             g_chatApiHookTried = false;
inline bool             g_acHooksTried = false;
inline bool             g_antiTpHookTried = false;
void installAcHooks();
void installAntiTpHook();
void installAutoCritHook();
void installNoHitDelayHook();
void installSkyHook();
void installMicHook();
void installChatApiHook();
void installRespawnHook();
void installPvpHooks();
void installGameHooks();
void installKickHook();
void installCraftHook();
void installWorldEditHooks();

// ------------------------------------------------- per-module crash trace
enum { MT_ENABLE, MT_DISABLE, MT_PRE, MT_POST, MT_SENABLE, MT_SDISABLE, MT_STICK, MT_R2D, MT_R3D, MT_COUNT };
inline const char* const kMtName[MT_COUNT] = {" onEnable", " onDisable", " onPreTick", " onPostTick", " onServerEnable",
                                              " onServerDisable", " onServerTick", " onRender2D", " onRender3D"};
inline uint32_t g_modTrace[MAX_MODULES][MT_COUNT] = {};

inline bool modTraceBegin(int i, int ph) {
    if (i >= MAX_MODULES || g_modTrace[i][ph] == g_traceGen) return false;
    g_modTrace[i][ph] = g_traceGen;
    traceWrite("enter ", g_modules[i]->name, kMtName[ph]);
    return true;
}
#define MCALL(i, ph, call)                                                      \
    do {                                                                        \
        bool _t = modTraceBegin(i, ph);                                         \
        call;                                                                   \
        if (_t && (i) < MAX_MODULES) traceWrite("done  ", g_modules[i]->name, kMtName[ph]); \
    } while (0)

// ------------------------------------------------------------ client tick

inline void clientPre(mc::LocalPlayer* p) {
    CL_TRACE("enter clientPre");
    // Account blocklist: if this console's player is barred, VibeClient stays
    // fully off - return before any module, patch or menu setup runs.
    if (!g_clientLocked && p && uidBlocked((const uint32_t*) ((const char*) p + 0x784)))
        g_clientLocked = true;
    if (g_clientLocked) {
        static bool warned = false;
        if (!warned) { warned = true; notify("VibeClient is disabled for this account."); }
        CL_TRACE("client locked");
        return;
    }
    // One-time "VibeClient loaded successfully" card + a Minecraft click sound,
    // the first time the client ticks in a world after boot.
    if (!g_loadAnnounced && p) {
        g_loadAnnounced = true;
        notif::push("VibeClient", "Loaded successfully", false);
        game::playUiClick();
    }
    if (p != g_lastPlayer) {
        // new world / respawn: modules set up again
        for (int i = 0; i < g_moduleCount; i++) g_modules[i]->clientActive = false;
        g_lastPlayer = p;
    }
    game::playerName(p, g_localName, 33);
    game::playerRawName(p, g_localRawName, 33);
    game::playerDisplayName(p, g_localDispName, 33);
    CL_TRACE("done  names");
    if (!g_gamemode.serverActive) {
        mc::GameType* gt = p->GetGameType();
        if (game::valid(gt)) g_localGameMode = gt->getId();
    }
    CL_TRACE("done  game type");
    input::g_bind = g_clickGui.bind;
    gui::serviceKeyboard();
    // the chat hook is only installed once Timestamps is used
    if (g_timestamps.enabled && !g_chatHookTried) installChatHook();
    if (g_worldEdit.enabled && !g_weHookTried) installWorldEditHooks();
    syncPatches();
    if (g_stack64.enabled && !g_stackHookTried) installStackHook();
    if (g_itemInfo.enabled && !g_tooltipHookTried) installTooltipHook();
    if (g_craft3x3.enabled && !g_craftHookTried) installCraftHook();
    if (g_hostOnlyKick.enabled && !g_kickHookTried) installKickHook();
    if (!g_gameHooksTried && gamesWantHooks()) installGameHooks();
    if (!g_pvpHooksTried && (g_hitbox.enabled || g_zoom.enabled)) installPvpHooks();
    if (!g_respawnHookTried && g_autoRespawn.enabled) installRespawnHook();
    if (!g_autoCritHookTried && g_autoCrit.enabled) installAutoCritHook();
    if (!g_noHitDelayHookTried && g_noHitDelay.enabled) installNoHitDelayHook();
    if (!g_skyHookTried && g_customSky.enabled) installSkyHook();
    if (!g_micHookTried && g_micMute.enabled) installMicHook();
    if (!g_chatApiHookTried && g_worldChat.enabled) installChatApiHook();
    if (!g_acHooksTried && g_antiCrash.enabled) installAcHooks();
    if (!g_antiTpHookTried && g_antiTeleport.enabled) installAntiTpHook();

    for (int i = 0; i < g_moduleCount; i++) {
        Module* m = g_modules[i];
        bool want = m->toggleable ? (bool) m->enabled : true;
        if (want && !m->clientActive) {
            m->clientActive = true;
            MCALL(i, MT_ENABLE, m->onEnable(p));
        } else if (!want && m->clientActive) {
            m->clientActive = false;
            MCALL(i, MT_DISABLE, m->onDisable(p));
        }
        if (m->clientActive) MCALL(i, MT_PRE, m->onPreTick(p));
    }
    CL_TRACE("done  clientPre");
}

inline void clientPost(mc::LocalPlayer* p) {
    CL_TRACE("enter clientPost");
    g_lastClientTick = nowMs();
    for (int i = 0; i < g_moduleCount; i++)
        if (g_modules[i]->clientActive) MCALL(i, MT_POST, g_modules[i]->onPostTick(p));

    if (g_clientSwing) {
        g_clientSwing = false;
        p->swing(mc::InteractionHand::MAIN_HAND);
    }
    CL_TRACE("enter buildSnapshot");
    buildSnapshot(p);
    CL_TRACE("enter playerTracker");
    updatePlayerTracker(p);
    CL_TRACE("enter publishInjection");
    input::publishInjection();
    CL_TRACE("done  clientPost");

    if (g_saveRequested) {
        g_saveRequested = false;
        saveConfig();
    }
}

// ------------------------------------------------------------ server tick

inline void serverTick(mc::ServerPlayer* sp) {
    CL_TRACE("enter serverTick");
    if (g_clientLocked) return;
    if (!isHostPlayer(sp)) return;
    CL_TRACE("done  isHostPlayer (host found)");
    g_lastHostTick = nowMs();
    if (sp != g_lastServerPl) {
        for (int i = 0; i < g_moduleCount; i++) g_modules[i]->serverActive = false;
        g_lastServerPl = sp;
    }
    for (int i = 0; i < g_moduleCount; i++) {
        Module* m = g_modules[i];
        // Match the client dispatch: locked (non-toggleable) modules are always
        // on. Without this, WorldChat and other locked host modules never get
        // their server callbacks.
        bool want = m->toggleable ? (bool) m->enabled : true;
        if (want && !m->serverActive) {
            m->serverActive = true;
            MCALL(i, MT_SENABLE, m->onServerEnable(sp));
        } else if (!want && m->serverActive) {
            m->serverActive = false;
            MCALL(i, MT_SDISABLE, m->onServerDisable(sp));
        }
        if (m->serverActive) MCALL(i, MT_STICK, m->onServerTick(sp));
    }
}

// ------------------------------------------------------------------ render

// fromUi: called from the UI pass (normal case) or, if that hook failed,
// from the end of the 3D entity pass.
// VibeClient's own notification cards: a dark box with an accent (red for
// errors) left bar, a small title and the message, stacked top-right, sliding
// in from the right and fading out near the end of their life.
namespace notif {
inline uint32_t withA(uint32_t rgb, float a) {
    uint32_t aa = (uint32_t) clampf(a * 255.0f, 0.0f, 255.0f);
    return (aa << 24) | (rgb & 0xFFFFFF);
}
inline void draw() {
    // The cards live top-left under the logo; the ClickGUI window is centred and
    // its title bar reaches up into that strip, so a card drawn while the menu is
    // open lands right across the window and looks broken. Hide them while the
    // menu is up - module rows already show their own status (e.g. KillPlayer's
    // target slot), so no feedback is lost.
    if (gui::visible()) return;

    uint64_t now = nowMs();
    float    y   = 17.0f; // just under the top-left logo
    for (int k = 0; k < MAX; k++) {
        int   idx = (g_head - 1 - k + MAX * 2) % MAX;
        Item& it  = g_items[idx];
        if (!it.used) continue;
        uint64_t age = now - it.born;
        if (age >= LIFETIME) { it.used = false; continue; }
        float tin  = clampf((float) age / 160.0f, 0.0f, 1.0f);
        float tout = clampf((float) (LIFETIME - age) / 360.0f, 0.0f, 1.0f);
        float ap   = fminf(tin, tout);
        float ts   = 0.6f, ms = 0.72f;
        float boxW = fmaxf(draw::textWidth(it.title, ts), draw::textWidth(it.msg, ms)) + 16.0f;
        if (boxW > 300.0f) boxW = 300.0f;
        float boxH   = 22.0f;
        float x      = 6.0f - (1.0f - ap) * 22.0f; // slide in from the left
        uint32_t bar = it.error ? 0xE23B3B : accentRGB();
        draw::rect(x, y, boxW, boxH, withA(0x14141A, ap * 0.95f));      // dark body
        draw::rect(x, y, 3.0f, boxH, withA(bar, ap));                   // accent / error bar
        draw::outline(x, y, boxW, boxH, 0.5f, withA(bar, ap * 0.40f));
        draw::text(it.title, x + 9, y + 3.5f, withA(0xCFCFCF, ap * 0.95f), ts);
        draw::text(it.msg, x + 9, y + 11.5f, withA(0xFFFFFF, ap), ms);
        // time-remaining bar along the bottom
        float frac = 1.0f - (float) age / (float) LIFETIME;
        draw::rect(x, y + boxH - 1.3f, boxW * frac, 1.3f, withA(bar, ap * 0.85f));
        y += boxH + 4.0f;
    }
}
} // namespace notif

inline void render2D(bool fromUi) {
    if (g_clientLocked) return;
    if (!cl_port::g_inGame || !game::localPlayer() || !g_lastPlayer) return;
    if (!inWorldNow()) { // left the world (or it stopped): give the controller back
        gui::forceClose();
        return;
    }
    CL_TRACE("enter begin2D");
    draw::begin2D();
    CL_TRACE("done  begin2D");
    for (int i = 0; i < g_moduleCount; i++)
        if (g_modules[i]->clientActive) MCALL(i, MT_R2D, g_modules[i]->onRender2D());
    if (gui::visible()) {
        CL_TRACE("enter gui render");
        gui::render();
        CL_TRACE("done  gui render");
    }
    notif::draw(); // VibeClient's own notification cards, on top of everything
    draw::end2D(!fromUi);
    CL_TRACE("done  render2D");
}

inline void render3D(float partial) {
    if (g_clientLocked) return;
    if (!cl_port::g_inGame || !snap().valid) return;
    if (partial < 0.0f || partial > 1.0f) partial = 1.0f;
    CL_TRACE("enter render3D");
    for (int i = 0; i < g_moduleCount; i++)
        if (g_modules[i]->clientActive) MCALL(i, MT_R3D, g_modules[i]->onRender3D(partial));
    CL_TRACE("done  render3D");
}

} // namespace cl

// ========================================================== hook functions

DECL_FUNCTION(void, LocalPlayer_tick, mc::LocalPlayer* p) {
    CL_TRACE("enter LocalPlayer::tick hook");
    bool mine = cl_port::g_inGame && p == cl::game::localPlayer();
    if (mine) cl::clientPre(p);
    CL_TRACE("enter real LocalPlayer::tick");
    real_LocalPlayer_tick(p);
    CL_TRACE("done  real LocalPlayer::tick");
    if (mine) cl::clientPost(p);
}

DECL_FUNCTION(void, ServerPlayer_tick, mc::ServerPlayer* sp) {
    CL_TRACE("enter real ServerPlayer::tick");
    real_ServerPlayer_tick(sp);
    CL_TRACE("done  real ServerPlayer::tick");
    if (cl_port::g_inGame) cl::serverTick(sp);
}

DECL_FUNCTION(void, LevelRenderer_renderEntities, void* lr, const mc_boost::shared_ptr<mc::Entity>& cam, void* culler, float partial) {
    CL_TRACE("enter real renderEntities");
    real_LevelRenderer_renderEntities(lr, cam, culler, partial);
    CL_TRACE("done  real renderEntities");
    cl::render3D(partial);
    if (!cl::g_2dHookOk) cl::render2D(false); // fallback if the HUD hook could not be installed
}

DECL_HOOK(onFrameInGame, void) {
    CL_TRACE("enter UI frame hook");
    if (cl::mods::g_nameChanger.enabled) cl::mods::g_nameChanger.apply();
    cl::render2D(true);
}

DECL_FUNCTION(void, Gui_addMessage, mc::Gui* gui, const mstd::wstring& msg, int a, bool b, bool c, bool d, bool e) {
    if (cl_port::g_inGame && cl::mods::g_timestamps.enabled && msg.length > 0 && msg.length < 140) {
        static cl::WStr out;
        wchar_t text[141];
        if (cl::readGameWString(msg, text, 141) > 0) {
            char t[16];
            cl::timeString(t, sizeof(t), cl::mods::g_timestamps.format == 1);
            out.set("[");
            out.append(t);
            out.append("] ");
            out.appendW(text, 140);
            real_Gui_addMessage(gui, out.ws(), a, b, c, d, e);
            return;
        }
    }
    real_Gui_addMessage(gui, msg, a, b, c, d, e);
}

// WorldEdit wand: Item::useOn (base) and
// MultiPlayerGameMode::startDestroyBlock (hitting a block on the client)
DECL_FUNCTION(int, Item_useOn, void* item, const mc_boost::shared_ptr<mc::Player>& pl, mc::Level* level, const mc::BlockPos& pos,
              int hand, void* dir, float fx, float fy, float fz, bool b) {
    if (cl_port::g_inGame && cl::mods::weWandUse(item, pl.get(), level, pos)) return 1;
    return real_Item_useOn(item, pl, level, pos, hand, dir, fx, fy, fz, b);
}

// WorldEdit wand: the wooden axe has its own useOn (log stripping)
DECL_FUNCTION(int, AxeItem_useOn, void* item, const mc_boost::shared_ptr<mc::Player>& pl, mc::Level* level, const mc::BlockPos& pos,
              int hand, void* dir, float fx, float fy, float fz, bool b) {
    if (cl_port::g_inGame && cl::mods::weWandUse(item, pl.get(), level, pos)) return 1;
    return real_AxeItem_useOn(item, pl, level, pos, hand, dir, fx, fy, fz, b);
}

DECL_FUNCTION(int, MPGM_startDestroyBlock, void* gm, const mc::BlockPos& pos, void* dir) {
    if (cl_port::g_inGame && cl::mods::g_worldEdit.holdingWand()) {
        static uint64_t lastWe = 0;
        uint64_t        now    = cl::nowMs();
        if (now - lastWe > 250) cl::mods::g_worldEdit.hit(pos);
        lastWe = now;
        return 1; // no breaking with the wand
    }
    return real_MPGM_startDestroyBlock(gm, pos, dir);
}

// Stack64: ItemInstance::copy() (r3 = this, r4 = result not_null_ptr)
DECL_FUNCTION(uint32_t, ItemInstance_copy, uint8_t* self, cl::game::SharedPtrRaw* out) {
    uint32_t ret = real_ItemInstance_copy(self, out);
    if (cl::mods::g_stack64.enabled && self && self[0x18] == 0 && *(int*) (self + 8) > 0) {
        cl::game::SharedPtrRaw* r = out ? out : (cl::game::SharedPtrRaw*) ret;
        if (cl::game::valid(r) && cl::game::valid(r->ptr)) {
            uint8_t* it = (uint8_t*) r->ptr;
            if (it[0x18] == 0 && *(int*) (it + 8) > 0) *(int*) (it + 8) = 64;
        }
    }
    return ret;
}

// ItemInfo: ItemInstance::getTooltipLines(player, bool advanced) -> vector*
DECL_FUNCTION(uint32_t, ItemInstance_getTooltipLines, void* item, void* player, int advanced) {
    if (cl::mods::g_itemInfo.enabled) advanced = 1;
    return real_ItemInstance_getTooltipLines(item, player, advanced);
}

// HostOnlyKick: ServerGamePacketListenerImpl::handleKickPlayer(shared_ptr<KickPlayerPacket>).
// The sender's ServerPlayer is at listener+0x6C (the game asserts on it there).
DECL_FUNCTION(void, handleKickPlayer, uint8_t* listener, void* packet) {
    if (cl::mods::g_hostOnlyKick.enabled && listener) {
        mc::ServerPlayer* sender = *(mc::ServerPlayer**) (listener + 0x6C);
        if (cl::game::valid(sender) && !cl::isHostPlayer(sender)) {
            cl::traceWrite("HostOnlyKick: blocked a kick from a non-host player");
            return;
        }
    }
    real_handleKickPlayer(listener, packet);
}

// WorldChat relay: ServerGamePacketListenerImpl::handleChat (empty in the game)
DECL_FUNCTION(void, SGPL_handleChat, uint8_t* listener, cl::game::SharedPtrRaw* pkt) {
    if (cl::mods::g_worldChat.enabled && pkt) cl::mods::g_worldChat.onRemoteChat(listener, (uint8_t*) pkt->ptr);
    real_SGPL_handleChat(listener, pkt);
}

// AutoRespawn: UIScene_DeathMenu::tick (a tail call to UIScene::tick)
DECL_FUNCTION(void, DeathMenu_tick, uint8_t* scene) {
    real_DeathMenu_tick(scene);
    if (cl::mods::g_autoRespawn.enabled && scene) cl::mods::g_autoRespawn.onDeathMenuTick(scene);
}

// Hitbox: Entity::getPickRadius (base version; players don't override it)
DECL_FUNCTION(float, Entity_getPickRadius, mc::Entity* e) {
    if (cl::mods::g_hitbox.enabled && e != (mc::Entity*) cl::game::localPlayer() &&
        cl::game::isPlayerType(cl::game::typeOf(e)))
        return cl::mods::g_hitbox.size.value;
    return real_Entity_getPickRadius(e);
}
// Zoom: GameRenderer::getFov(partialTicks, useFovSetting)
DECL_FUNCTION(float, GameRenderer_getFov, void* gr, float a, bool useSetting) {
    float f = real_GameRenderer_getFov(gr, a, useSetting);
    if (cl::mods::g_zoom.enabled && cl::mods::g_zoom.active && cl::mods::g_zoom.factor.value > 1.0f)
        f /= cl::mods::g_zoom.factor.value;
    return f;
}

// Games (games.h): ServerPlayer::attack / die / swing on the server thread.
DECL_FUNCTION(void, SP_attack, mc::ServerPlayer* self, cl::game::SharedPtrRaw* target) {
    if (target && !cl::mods::gameOnAttack(self, target->ptr)) return;
    real_SP_attack(self, target);
}
DECL_FUNCTION(void, SP_die, mc::ServerPlayer* self, void* source) {
    cl::mods::gameOnDeath(self);
    real_SP_die(self, source);
}
DECL_FUNCTION(void, SP_swing, mc::ServerPlayer* self, int hand) {
    real_SP_swing(self, hand);
    if (hand == 0) cl::mods::gameOnSwing(self);
}

// AntiCrash extras (hook-based, ported from OpenDiamond / Katope). Each checks
// its own toggle under the AntiCrash module. A guard that fires simply skips the
// call that would crash, leaving the game otherwise untouched.
// DispenserBlockEntity::load with a null tile -> skip (0x028C6EB4).
DECL_FUNCTION(void, AC_DispenserLoad, void* self, void* tag) {
    if (cl::mods::g_antiCrash.enabled && cl::mods::g_antiCrash.dispenser.value && self == nullptr) return;
    real_AC_DispenserLoad(self, tag);
}
// Arrow status-effect tile index clamped to 27 (out-of-range -> crash) (0x02B563FC).
DECL_FUNCTION(void, AC_ArrowStatus, int a0, int a1, int a2, bool a3, float a4) {
    if (cl::mods::g_antiCrash.enabled && cl::mods::g_antiCrash.arrow.value && a1 > 27) a1 = 27;
    real_AC_ArrowStatus(a0, a1, a2, a3, a4);
}
// Iron-golem spawn with a dispenser (id 23) beside the frame -> skip (0x027F7C38).
DECL_FUNCTION(void, AC_GolemSpawn, void* self, mc::Level* lvl, mc::BlockPos* pos) {
    if (cl::mods::g_antiCrash.enabled && cl::mods::g_antiCrash.golem.value && cl::game::valid(lvl) && pos) {
        if (cl::game::blockId(lvl, pos->x + 1, pos->y, pos->z) == 23 ||
            cl::game::blockId(lvl, pos->x, pos->y, pos->z + 1) == 23)
            return;
    }
    real_AC_GolemSpawn(self, lvl, pos);
}

// AntiTeleport: a server teleport to an out-of-world / NaN position is the
// classic crash-grief. Pin the packet's target to the player's current spot so
// nothing moves. ClientboundPlayerPositionPacket::handle (0x021CCB30); the Vec3
// pos sits at packet + 0x18. Ported from OpenDiamond / Katope.
DECL_FUNCTION(void, CB_PlayerPos, void* self, void* listener) {
    if (cl::mods::g_antiTeleport.enabled && self) {
        double* p = (double*) ((char*) self + 0x18); // Vec3 pos (x,y,z)
        double x = p[0], y = p[1], z = p[2];
        double r = (double) cl::mods::g_antiTeleport.radius.value;
        double ax = x < 0 ? -x : x, az = z < 0 ? -z : z;
        bool bad = x != x || y != y || z != z || y < 0.0 || y > 512.0 || ax > r || az > r;
        if (bad) {
            mc::LocalPlayer* lp = cl::game::localPlayer();
            if (cl::game::valid(lp)) {
                mc::Vec3& cur = cl::game::pos((mc::Entity*) lp);
                p[0] = cur.x;
                p[1] = cur.y;
                p[2] = cur.z;
            }
        }
    }
    real_CB_PlayerPos(self, listener);
}

// Craft3x3: CMinecraftApp::LoadCrafting2x2Menu(pad, shared_ptr<LocalPlayer>)
DECL_FUNCTION(int, LoadCrafting2x2Menu, void* app, int pad, cl::game::SharedPtrRaw* pl) {
    if (cl::mods::g_craft3x3.enabled && pl && cl::game::valid(pl->ptr)) {
        mc::Entity* e = pl->ptr;
        mc::Vec3& v = cl::game::pos(e);
        int x = (int) floor(v.x), y = (int) floor(v.y), z = (int) floor(v.z);
        return code::Func<int, 0x02F5981C, void*, int, cl::game::SharedPtrRaw*, int, int, int>()(app, pad, pl, x, y, z);
    }
    return real_LoadCrafting2x2Menu(app, pad, pl);
}

// HiddenItems: extra creative-menu entries after the spawner
DECL_FUNCTION(void, Menu_ITEM_BLOCKSTATE, void* builder, uint32_t state) {
    CL_TRACE("HiddenItems: creative menu is being built (hook works)");
    real_Menu_ITEM_BLOCKSTATE(builder, state);
    cl::mods::addHiddenAfter(builder, state, real_Menu_ITEM_BLOCKSTATE);
}

namespace cl {

constexpr uint32_t ADDR_ITEM_USEON        = 0x024CFD2C; // Item::useOn (base)
constexpr uint32_t ADDR_MPGM_START_DESTROY = 0x03217A28; // MultiPlayerGameMode::startDestroyBlock

// Addresses (Wii U = Cemu, code addresses are identical)
constexpr uint32_t ADDR_LOCALPLAYER_TICK   = 0x031E3A80; // LocalPlayer::tick
constexpr uint32_t ADDR_SERVERPLAYER_TICK  = 0x032C3114; // ServerPlayer::tick
constexpr uint32_t ADDR_RENDER_ENTITIES    = 0x031B8298; // LevelRenderer::renderEntities
constexpr uint32_t ADDR_FRAME_IN_GAME      = 0x02D9CAD0; // bctrl in the in-game frame (CodeLib)
constexpr uint32_t ADDR_GUI_ADDMESSAGE     = 0x0313873C; // Gui::addMessage

inline char g_hookReport[128] = {};

inline void installHooks() {
    int failed = 0;
    char names[96] = {};
    auto note = [&](bool ok, const char* what) {
        if (ok) return;
        failed++;
        if (names[0]) strncat(names, ", ", sizeof(names) - strlen(names) - 1);
        strncat(names, what, sizeof(names) - strlen(names) - 1);
    };

    traceWrite("installing hooks");
    note(cl_port::fpPatch(ADDR_LOCALPLAYER_TICK, (uint32_t) &my_LocalPlayer_tick, (uint32_t*) &real_LocalPlayer_tick), "player tick");
    note(cl_port::fpPatch(ADDR_SERVERPLAYER_TICK, (uint32_t) &my_ServerPlayer_tick, (uint32_t*) &real_ServerPlayer_tick), "server tick");
    note(cl_port::fpPatch(ADDR_RENDER_ENTITIES, (uint32_t) &my_LevelRenderer_renderEntities, (uint32_t*) &real_LevelRenderer_renderEntities), "3D render");

    int before = cl_port::g_errors;
    HOOK(ADDR_FRAME_IN_GAME, onFrameInGame, 0);
    g_2dHookOk = (cl_port::g_errors == before);
    if (!g_2dHookOk) {
        // not fatal: the menu is drawn from the 3D hook instead
        cl_port::g_errors = before;
    }

    traceWrite(g_2dHookOk ? "hooks installed (UI hook ok)" : "hooks installed (UI hook FAILED)");
    if (failed) fmt(g_hookReport, sizeof(g_hookReport), "VibeClient: hooks failed: %s", names);
}

inline void installChatHook() {
    g_chatHookTried = true;
    if (!cl_port::fpPatch(ADDR_GUI_ADDMESSAGE, (uint32_t) &my_Gui_addMessage, (uint32_t*) &real_Gui_addMessage))
        notifyError("VibeClient: Timestamps could not hook the chat");
}

inline void installWorldEditHooks() {
    g_weHookTried = true;
    traceWrite("installing WorldEdit hooks");
    bool a = cl_port::fpPatch(ADDR_ITEM_USEON, (uint32_t) &my_Item_useOn, (uint32_t*) &real_Item_useOn);
    bool b = cl_port::fpPatch(ADDR_MPGM_START_DESTROY, (uint32_t) &my_MPGM_startDestroyBlock, (uint32_t*) &real_MPGM_startDestroyBlock);
    bool d = cl_port::fpPatch(0x0202E450, (uint32_t) &my_AxeItem_useOn, (uint32_t*) &real_AxeItem_useOn); // AxeItem::useOn
    if (!a || !b || !d) notifyError("VibeClient: WorldEdit could not hook the game");
}

// Hooks that must be in place before the game's own startup code runs
// (installed from ON_APPLICATION_START).

inline void installEarlyHooks() {
    int  before = cl_port::g_errors;
    bool ok     = cl_port::fpPatch(mods::ADDR_MENU_ITEM_BLOCKSTATE, (uint32_t) &my_Menu_ITEM_BLOCKSTATE, (uint32_t*) &real_Menu_ITEM_BLOCKSTATE);
    traceWrite(ok && cl_port::g_errors == before ? "HiddenItems: hook installed at app start"
                                                 : "HiddenItems: hook FAILED at app start: ",
               (ok && cl_port::g_errors == before) ? nullptr : (cl_port::g_lastError ? cl_port::g_lastError : "?"));
}

inline void installStackHook() {
    g_stackHookTried = true;
    if (!cl_port::fpPatch(0x02486E20, (uint32_t) &my_ItemInstance_copy, (uint32_t*) &real_ItemInstance_copy))
        notifyError("VibeClient: Stack64 could not hook the game");
}

inline void installTooltipHook() {
    g_tooltipHookTried = true;
    if (!cl_port::fpPatch(0x02492B30, (uint32_t) &my_ItemInstance_getTooltipLines, (uint32_t*) &real_ItemInstance_getTooltipLines))
        notifyError("VibeClient: ItemInfo could not hook the game");
}

inline void installCraftHook() {
    g_craftHookTried = true;
    if (!cl_port::fpPatch(0x02F59534, (uint32_t) &my_LoadCrafting2x2Menu, (uint32_t*) &real_LoadCrafting2x2Menu))
        notifyError("VibeClient: Craft3x3 could not hook the game");
}

inline void installChatApiHook() {
    g_chatApiHookTried = true;
    if (!cl_port::fpPatch(0x032E68A4, (uint32_t) &my_SGPL_handleChat, (uint32_t*) &real_SGPL_handleChat))
        notifyError("VibeClient: WorldChat could not hook the game");
}

inline void installRespawnHook() {
    g_respawnHookTried = true;
    if (!cl_port::fpPatch(0x02EFDC38, (uint32_t) &my_DeathMenu_tick, (uint32_t*) &real_DeathMenu_tick))
        notifyError("VibeClient: AutoRespawn could not hook the game");
}

// MicMute: nn::pia::chat::VoiceProtocol::Send - skip it to mute your mic.
DECL_FUNCTION(int, VoiceProtocol_Send, void* self, const short* d1, uint32_t c1, const short* d2, uint32_t c2) {
    if (cl::mods::g_micMute.enabled) return 0; // muted: send no audio (receive is untouched)
    return real_VoiceProtocol_Send(self, d1, c1, d2, c2);
}
inline void installMicHook() {
    g_micHookTried = true;
    if (!cl_port::fpPatch(0x035F3464, (uint32_t) &my_VoiceProtocol_Send, (uint32_t*) &real_VoiceProtocol_Send))
        notifyError("VibeClient: MicMute could not hook the game");
}


// AutoCrit: LocalPlayer::DoAutoAttackOnTouch - send the crit move packets just
// before the attack is sent to the server, so every manual hit crits.
DECL_FUNCTION(void, DoAutoAttackOnTouch, mc::LocalPlayer* self, cl::game::SharedPtrRaw* target) {
    if (cl::mods::g_autoCrit.enabled && cl::game::valid(self)) cl::mods::g_autoCrit.beforeAttack(self);
    real_DoAutoAttackOnTouch(self, target);
}
inline void installAutoCritHook() {
    g_autoCritHookTried = true;
    if (!cl_port::fpPatch(0x031F5074, (uint32_t) &my_DoAutoAttackOnTouch, (uint32_t*) &real_DoAutoAttackOnTouch))
        notifyError("VibeClient: AutoCrit could not hook the game");
}

// NoHitDelay: Player::getAttackStrengthScale forced to full, so every hit is
// at full strength with no cooldown penalty.
DECL_FUNCTION(float, Player_getAtkScale, mc::Player* self, float partial) {
    if (cl::mods::g_noHitDelay.enabled) return 1.0f;
    return real_Player_getAtkScale(self, partial);
}
inline void installNoHitDelayHook() {
    g_noHitDelayHookTried = true;
    if (!cl_port::fpPatch(0x027287F4, (uint32_t) &my_Player_getAtkScale, (uint32_t*) &real_Player_getAtkScale))
        notifyError("VibeClient: NoHitDelay could not hook the game");
}

inline void installAcHooks() {
    g_acHooksTried = true;
    cl_port::fpPatch(0x028C6EB4, (uint32_t) &my_AC_DispenserLoad, (uint32_t*) &real_AC_DispenserLoad);
    cl_port::fpPatch(0x02B563FC, (uint32_t) &my_AC_ArrowStatus, (uint32_t*) &real_AC_ArrowStatus);
    cl_port::fpPatch(0x027F7C38, (uint32_t) &my_AC_GolemSpawn, (uint32_t*) &real_AC_GolemSpawn);
}

inline void installAntiTpHook() {
    g_antiTpHookTried = true;
    if (!cl_port::fpPatch(0x021CCB30, (uint32_t) &my_CB_PlayerPos, (uint32_t*) &real_CB_PlayerPos))
        notifyError("VibeClient: AntiTeleport could not hook the game");
}

// CustomSky: Level::getSkyColor / getFogColor return a Vec3 by value through a
// hidden pointer in r3 (r4 = this, f1 = partialTick). Fill it, then recolour.
DECL_FUNCTION(void, Level_getSkyColor, float* ret, mc::Level* self, void* camPtr, void* camCnt, float pt) {
    real_Level_getSkyColor(ret, self, camPtr, camCnt, pt);
    if (cl::mods::g_customSky.enabled) cl::mods::g_customSky.applySky(ret);
}
DECL_FUNCTION(void, Level_getFogColor, float* ret, mc::Level* self, void* camPtr, void* camCnt, float pt) {
    real_Level_getFogColor(ret, self, camPtr, camCnt, pt);
    if (cl::mods::g_customSky.enabled) cl::mods::g_customSky.applyFog(ret);
}
// CustomSky image mode: fully replace the vanilla sky with the SD skybox. When
// the texture isn't ready yet (loading / missing file) draw() returns false and
// we fall through to the real sky, so there's never an empty/garbage frame.
DECL_FUNCTION(void, LevelRenderer_renderSky, void* self, float pt) {
    if (cl::mods::g_customSky.enabled && cl::mods::g_customSky.image && cl::sky::draw()) return;
    real_LevelRenderer_renderSky(self, pt);
}
inline void installSkyHook() {
    g_skyHookTried = true;
    bool ok = cl_port::fpPatch(0x02555420, (uint32_t) &my_Level_getSkyColor, (uint32_t*) &real_Level_getSkyColor) &&
              cl_port::fpPatch(0x02555CC4, (uint32_t) &my_Level_getFogColor, (uint32_t*) &real_Level_getFogColor) &&
              cl_port::fpPatch(0x031BC7E0, (uint32_t) &my_LevelRenderer_renderSky,
                               (uint32_t*) &real_LevelRenderer_renderSky);
    if (!ok) notifyError("VibeClient: CustomSky could not hook the game");
}

inline void installPvpHooks() {
    g_pvpHooksTried = true;
    bool ok = cl_port::fpPatch(0x0233F608, (uint32_t) &my_Entity_getPickRadius, (uint32_t*) &real_Entity_getPickRadius) &&
              cl_port::fpPatch(0x031000C8, (uint32_t) &my_GameRenderer_getFov, (uint32_t*) &real_GameRenderer_getFov);
    traceWrite(ok ? "pvp: hooks installed" : "pvp: hooks FAILED");
    if (!ok) notifyError("VibeClient: Hitbox/Zoom could not hook the game");
}

inline void installGameHooks() {
    g_gameHooksTried = true;
    bool ok = cl_port::fpPatch(0x032D8A3C, (uint32_t) &my_SP_attack, (uint32_t*) &real_SP_attack) &&
              cl_port::fpPatch(0x032C3ABC, (uint32_t) &my_SP_die, (uint32_t*) &real_SP_die) &&
              cl_port::fpPatch(0x032D8B5C, (uint32_t) &my_SP_swing, (uint32_t*) &real_SP_swing);
    traceWrite(ok ? "games: hooks installed" : "games: hooks FAILED");
    if (!ok) notifyError("VibeClient: Games could not hook the game");
}

inline void installKickHook() {
    g_kickHookTried = true;
    if (!cl_port::fpPatch(0x032F9244, (uint32_t) &my_handleKickPlayer, (uint32_t*) &real_handleKickPlayer))
        notifyError("VibeClient: HostOnlyKick could not hook the game");
}

// One real game string, to copy its header word into our own strings
inline void initStrings() {
    mstd::wstring probe(L"x");
    g_wstrHeader = probe.unk_0x0;
}

} // namespace cl
