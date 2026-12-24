#pragma once

// ---------------------------------------------------------- Chat / Misc

namespace cl {
namespace mods {

using namespace game;

// ================================================================== Chat

// ---------------------------------------------------------------- Timestamps
// Done in the Gui::addMessage hook (hooks.h).
inline const char* const TIME_FORMATS[] = {"HH:MM", "HH:MM:SS"};
struct Timestamps : Module {
    EnumSetting format{this, "Format", 0, TIME_FORMATS, 2};
    Timestamps() : Module("Timestamps", CAT_CHAT, "Adds the time in front of chat messages.") {}
};

// ----------------------------------------------------------------- WorldChat
inline const char* const CHAT_BINDS[] = {"Minus+Down", "None"};

inline int worldChatKeyboardDone(void*, bool) {
    mc::CInput* in = mc::CInput::GetInput();
    if (!valid(in)) return 0;
    wchar_t buf[141];
    memset(buf, 0, sizeof(buf));
    in->GetText(buf, 141);
    if (!buf[0]) return 0;
    for (int i = 0; i < 141; i++) g_chatOut[i] = buf[i];
    g_chatOut[140] = 0;
    g_chatPending  = true;
    return 0;
}

// Chat API (literallyxyuki's ChatAPI / Chat codes, used by most clients):
// LCE's server ignores chat (ServerGamePacketListenerImpl::handleChat is an
// empty function). Clients that aren't host send their text as a chat packet
// anyway; the host's client hooks handleChat and broadcasts it to everyone as
// "name | message" ("[Moderator] " in front for moderators, "[Host] name |"
// for the host). VibeClient speaks the same protocol both ways, so it works
// with hosts and players on other clients too.
inline void chatBroadcast(const char* prefix, const wchar_t* name, const wchar_t* text, bool sound) {
    mc::MinecraftServer* srv = server();
    if (!srv) return;
    mc::PlayerList* list = srv->getPlayers();
    if (!valid(list)) return;
    static WStr msg;
    msg.set(prefix);
    msg.appendW(name, 32);
    msg.append(" | ");
    msg.appendW(text, 140);
    // ClientboundChatPacket(const wstring&, EChatPacketMessage, int), this = null
    // so the game allocates it. Type 0 = plain text, -1 = no number argument.
    mc::ClientboundChatPacket* pkt =
        code::Func<mc::ClientboundChatPacket*, 0x021B7408, void*, const mstd::wstring&, int, int>()(nullptr, msg.ws(), 0, -1);
    if (!valid(pkt)) return;
    list->broadcastAll(mc_boost::shared_ptr<mc::Packet>(pkt));
    if (sound) {
        mc::SoundEvent* ev = mc::SoundEvent::note_hat;
        if (valid(ev)) {
            mc::ClientboundSoundPacket* sp2 = gameNew<mc::ClientboundSoundPacket>(128, ev, 1.0f, 1.0f);
            if (sp2) list->broadcastAll(mc_boost::shared_ptr<mc::Packet>(sp2));
        }
    }
}

// Text of a game wstring (SSO at +4, heap pointer +0x14, size +0x18, capacity +0x1C).
inline int readWString(const uint8_t* w, wchar_t* out, int max) {
    if (!valid(w)) return 0;
    uint32_t n = *(const uint32_t*) (w + 0x18), cap = *(const uint32_t*) (w + 0x1C);
    const wchar_t* d = cap >= 8 ? *(wchar_t* const*) (w + 0x14) : (const wchar_t*) (w + 4);
    if (!valid(d) || n > 1000) return 0;
    int i = 0;
    for (; i < (int) n && i < max - 1; i++) out[i] = d[i];
    out[i] = 0;
    return i;
}

struct WorldChat : Module {
    ActionSetting type{this, "Type Message"};
    EnumSetting   bind{this, "Bind", 0, CHAT_BINDS, 2};
    BoolSetting   sound{this, "Sound", true};
    BoolSetting   relay{this, "Relay (Host)", true};
    uint32_t prevHold = 0;
    WorldChat()
        : Module("WorldChat", CAT_CHAT,
                 "Chat in any world (Chat API, works with other clients). The host relays everyone's messages.") {}

    void onPostTick(mc::LocalPlayer* p) override {
        uint32_t h       = input::hideFromGame() ? 0 : input::g_hold;
        uint32_t pressed = h & ~prevHold;
        prevHold         = h;
        bool open        = type.take();
        if (bind == 0 && (h & input::MINUS) && (pressed & input::DOWN)) open = true;
        if (bind == 0 && (h & input::MINUS)) input::g_injNext.mask |= input::DOWN;
        // not host: send the text to the host as a chat packet
        if (g_chatPending && !isHost()) {
            g_chatPending = false;
            void* conn = *(void**) ((uint8_t*) p + 0x878);
            if (valid(conn)) {
                static WStr msg;
                msg.set("");
                msg.appendW(g_chatOut, 140);
                mc::ClientboundChatPacket* pkt = code::Func<mc::ClientboundChatPacket*, 0x021B7408, void*,
                                                            const mstd::wstring&, int, int>()(nullptr, msg.ws(), 0, -1);
                if (valid(pkt)) {
                    mc_boost::shared_ptr<mc::Packet> sp((mc::Packet*) pkt);
                    code::Func<void, 0x0304A5D8, void*, const mc_boost::shared_ptr<mc::Packet>&>()(conn, sp);
                }
            }
        }
        if (!open) return;
        mc::CInput* in = mc::CInput::GetInput();
        if (!valid(in)) return;
        in->RequestKeyboard(L"", L"", 0, 140, worldChatKeyboardDone, nullptr, mc::CInput::KeyboardMode::FULL);
    }

    // host: own messages
    void onServerTick(mc::ServerPlayer* sp) override {
        if (!g_chatPending) return;
        g_chatPending = false;
        wchar_t name[33];
        if (playerName(sp, name, 33) == 0) {
            name[0] = 'H'; name[1] = 'o'; name[2] = 's'; name[3] = 't'; name[4] = 0;
        }
        chatBroadcast("[Host] ", name, g_chatOut, sound);
    }

    // host: someone else's chat packet (hook on handleChat, server thread)
    void onRemoteChat(uint8_t* listener, uint8_t* pkt) {
        if (!relay || !valid(listener) || !valid(pkt)) return;
        mc::ServerPlayer* from = *(mc::ServerPlayer**) (listener + 0x6C);
        if (!valid(from)) return;
        wchar_t text[141], name[33];
        if (readWString(*(uint8_t**) (pkt + 0x14), text, 141) <= 0) return; // first string argument
        bool blank = true;
        for (int i = 0; text[i]; i++)
            if (text[i] != ' ') blank = false;
        if (blank) return;
        if (playerName(from, name, 33) == 0) {
            name[0] = '?'; name[1] = 0;
        }
        bool host = isHostPlayer(from);
        chatBroadcast(host ? "[Host] " : ((mc::Player*) from)->isModerator() ? "[Moderator] " : "", name, text, sound);
    }
};

// ========================================================== Miscellaneous

// ------------------------------------------------------------------ AntiAFK
struct AntiAFK : Module {
    IntSetting  interval{this, "Interval", 30, 10, 120, 10, "s"};
    BoolSetting jump{this, "Jump", true};
    BoolSetting rotate{this, "Rotate", true};
    int timer = 0;
    int dir   = 1;
    AntiAFK() : Module("AntiAFK", CAT_MISC, "Jumps and turns now and then so you don't count as idle.", false, false) {}
    void onEnable(mc::LocalPlayer*) override { timer = interval * 20; }
    void onPostTick(mc::LocalPlayer* p) override {
        if (timer-- > 0) return;
        timer = interval * 20;
        if (jump && onGround(p)) p->jumpFromGround();
        if (rotate) {
            yaw(p) += 20.0f * dir;
            dir = -dir;
        }
    }
};

// --------------------------------------------------------------- AntiHunger
struct AntiHunger : Module {
    AntiHunger() : Module("AntiHunger", CAT_MISC, "Your hunger bar stops draining. Your own worlds only.", true) {}
    void onServerTick(mc::ServerPlayer* sp) override {
        mc::FoodData& f = food(sp);
        if (f.foodLevel > 20) return; // layout doesn't look right, leave it alone
        float zero = 0.0f;
        memcpy(&f.exhaustion, &zero, sizeof(zero));
    }
};

// ----------------------------------------------------------------- Gamemode
inline const char* const GAMEMODES[] = {"Survival", "Creative", "Adventure"};
struct Gamemode : Module {
    EnumSetting mode{this, "Mode", 1, GAMEMODES, 3};
    int saved   = 0;
    int applied = -1;
    Gamemode() : Module("Gamemode", CAT_MISC, "Switches your game mode. Turning it off switches back. Own worlds only.", true, false) {}
    void apply(mc::ServerPlayer* sp, int id) {
        mc::GameType* t = mc::GameType::byId(id);
        if (valid(t)) sp->setGameMode(t);
    }
    void onServerEnable(mc::ServerPlayer* sp) override {
        saved   = g_localGameMode;
        applied = -1;
        (void) sp;
    }
    void onServerTick(mc::ServerPlayer* sp) override {
        if (applied == mode) return;
        applied = mode;
        apply(sp, mode);
    }
    void onServerDisable(mc::ServerPlayer* sp) override { apply(sp, saved); }
    void info(char* out, int size) override { fmt(out, size, "%s", GAMEMODES[mode.value]); }
};

// ----------------------------------------------------------------- Notifier
struct Notifier : Module {
    BoolSetting lowHealth{this, "Low Health", true};
    IntSetting  threshold{this, "Threshold", 6, 1, 19, 1, "hp"};
    BoolSetting nearby{this, "Players Nearby", true};
    bool warned = false;
    Notifier() : Module("Notifier", CAT_MISC, "Notifications for low health and players coming close.") {}
    void onPostTick(mc::LocalPlayer* p) override {
        if (!lowHealth) return;
        float h = p->getHealth();
        if (!warned && h > 0 && h <= threshold) {
            warned = true;
            char msg[48];
            fmt(msg, sizeof(msg), "Low health: %.0f", (double) h);
            notifyError(msg);
        } else if (warned && h >= threshold + 2) {
            warned = false;
        }
    }
    void onPlayerNear(const wchar_t* name) {
        if (!nearby) return;
        char nm[17], msg[64];
        wideToChar(name, nm, 17);
        fmt(msg, sizeof(msg), "%s is nearby", nm);
        notify(msg);
    }
};

// ----------------------------------------------------------------- NameChanger
// Overwrites the NNID string the game sends on join (the same memory the
// NNIDChange code edits), so you join every world under a custom name. Turn it
// on to type a name; it's enforced every frame (see the UI frame hook) so every
// world you join afterwards uses it. It does NOT rename you in a world you're
// already in - the host already has your join name - only the next join.
inline int nameChangerKeyboardDone(void*, bool);

struct NameChanger : Module {
    wchar_t name[17] = {};
    bool    has    = false;
    bool    lastOn = false; // tracks user on/off edges (survives world joins)

    NameChanger()
        : Module("NameChanger", CAT_MISC,
                 "Join every world under a custom name. Turn on to type it; applies to the next world you join.") {}

    void onPreTick(mc::LocalPlayer*) override {
        if (!lastOn) { // just switched on by the user
            lastOn = true;
            mc::CInput* in = mc::CInput::GetInput();
            if (valid(in))
                in->RequestKeyboard(L"", name, 0, 16, nameChangerKeyboardDone, nullptr,
                                    mc::CInput::KeyboardMode::NNID);
        }
    }
    void onDisable(mc::LocalPlayer*) override { lastOn = false; }

    // Called every frame from the UI frame hook, so the name is in place before
    // the join packet goes out (works at the menu too).
    void apply() {
        if (!has || !name[0]) return;
        wchar_t* d = ::getNNID();
        if (!d || (uint32_t) d < 0x10000) return;
        for (int i = 0; i < 17; i++) { d[i] = name[i]; if (!name[i]) break; }
    }
};

inline NameChanger g_nameChanger;

inline int nameChangerKeyboardDone(void*, bool) {
    mc::CInput* in = mc::CInput::GetInput();
    if (!valid(in)) return 0;
    wchar_t buf[17];
    memset(buf, 0, sizeof(buf));
    in->GetText(buf, 17);
    if (!buf[0]) return 0;
    for (int i = 0; i < 16; i++) g_nameChanger.name[i] = buf[i];
    g_nameChanger.name[16] = 0;
    g_nameChanger.has = true;
    notify("NameChanger set. Join a world to use it.");
    return 0;
}

inline Timestamps g_timestamps;
inline WorldChat  g_worldChat;
inline AntiAFK    g_antiAfk;
inline AntiHunger g_antiHunger;
inline Gamemode   g_gamemode;
inline Notifier   g_notifier;

// ----------------------------------------------------------- player tracker
// Watches the other players in your level (for Notifier and LogoutSpots).

struct Tracked {
    bool    used, present;
    wchar_t name[17];
    double  x, y, z;
};

inline Tracked g_tracked[16] = {};
inline int     g_trackTimer  = 0;

inline void updatePlayerTracker(mc::LocalPlayer* self) {
    if (g_trackTimer-- > 0) return;
    g_trackTimer = 10;
    mc::Level* l = clientLevel();
    if (!l) return;

    for (auto& t : g_tracked) t.present = false;
    mc::Vec3& me = pos(self);

    {
        int n = 0;
        SharedPtrRaw* list = levelList(l, LVL_PLAYERS, n);
        for (int i = 0; list && i < n; i++) {
            mc::Entity* e = list[i].ptr;
            if (!valid(e) || e == (mc::Entity*) self) continue;
            wchar_t name[17];
            if (playerName((mc::Player*) e, name, 17) == 0) continue;
            mc::Vec3& ep = pos(e);
            Tracked* t   = nullptr;
            for (auto& c : g_tracked)
                if (c.used && wideEq(c.name, name)) { t = &c; break; }
            if (!t) {
                for (auto& c : g_tracked)
                    if (!c.used) { t = &c; break; }
                if (!t) continue;
                t->used = true;
                memcpy(t->name, name, sizeof(name));
                if (g_notifier.clientActive) g_notifier.onPlayerNear(name);
            }
            t->present = true;
            t->x = ep.x;
            t->y = ep.y;
            t->z = ep.z;
        }
    }

    for (auto& t : g_tracked) {
        if (!t.used || t.present) continue;
        double dx = t.x - me.x, dz = t.z - me.z;
        // gone while close by: most likely left the game
        if (dx * dx + dz * dz < 40.0 * 40.0 && g_logoutSpots.clientActive) g_logoutSpots.onPlayerGone(t.name, t.x, t.y, t.z);
        t.used = false;
    }
}

} // namespace mods
} // namespace cl
