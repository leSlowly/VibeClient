#pragma once

// ---------------------------------------------------------------------------
// Games: host-run minigames for your own world. Rebuilt from the ideas in
// Inupong's "Custom Minigames" code (team battle, TNT tag, defend the leader,
// roles, two bosses vs everyone, knockback) and a few smaller codes
// (SoupPvP by literallyxyuki, Attack Random Effect). The original is a 1 MB
// binary at fixed addresses, so these are written from scratch on top of
// the game's own functions.
//
// One game runs at a time: turning one on stops the other. Turning it off
// (or the game ending) puts everyone back to survival with an empty
// inventory... so don't run them in a world where people's stuff matters.
// ---------------------------------------------------------------------------

namespace cl {
namespace mods {

namespace games {

using namespace game;

// --- game functions (RPX)
// ServerPlayer::attack 0x032D8A3C, ServerPlayer::die 0x032C3ABC,
// ServerPlayer::swing 0x032D8B5C (hooks in hooks.h)
// Inventory::clearContent 0x024A2C94, LivingEntity::removeAllEffects 0x02577F90,
// LivingEntity::kill 0x0256E7F8, Player::setItemSlot 0x02725F70,
// LivingEntity::getMainHandItem 0x02580CBC (r4 = return slot),
// LivingEntity::setItemInHand 0x02580E14, Level::explode 0x025606F8
// (r4 = return slot, r5 = source, f1-f3 pos, f4 power, r6 fire, r7 destroy)

enum { EFF_GLOWING = 24, EFF_HEALTH_BOOST = 21, EFF_SLOWNESS = 2, EFF_FATIGUE = 4, EFF_NAUSEA = 9,
       EFF_BLINDNESS = 15, EFF_HUNGER = 17, EFF_WEAKNESS = 18, EFF_POISON = 19, EFF_WITHER = 20 };

inline uint32_t g_rng = 0x9E3779B9u;
inline int rnd(int n) {
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 17;
    g_rng ^= g_rng << 5;
    return n > 0 ? (int) (g_rng % (uint32_t) n) : 0;
}

inline mc::PlayerList* plist() {
    mc::MinecraftServer* s = server();
    if (!s) return nullptr;
    mc::PlayerList* l = s->getPlayers();
    return valid(l) ? l : nullptr;
}

// All server players (max 16).
inline int allPlayers(mc::ServerPlayer** out, int max) {
    mc::PlayerList* l = plist();
    if (!l) return 0;
    SharedPtrRaw* arr = (SharedPtrRaw*) l->players.start;
    int n = l->players.size(), k = 0;
    for (int i = 0; i < n && k < max; i++)
        if (valid(arr[i].ptr)) out[k++] = (mc::ServerPlayer*) arr[i].ptr;
    return k;
}

inline void nameOf(mc::ServerPlayer* sp, wchar_t* w) {
    if (playerRawName((mc::Player*) sp, w, 33) <= 0) w[0] = 0;
}
inline void nameA(const wchar_t* w, char* out) {
    int i = 0;
    for (; w[i] && i < 32; i++) out[i] = w[i] < 128 ? (char) w[i] : '?';
    out[i] = 0;
}

inline mc::ServerPlayer* findPlayer(const wchar_t* name) {
    mc::ServerPlayer* ps[16];
    int n = allPlayers(ps, 16);
    wchar_t w[33];
    for (int i = 0; i < n; i++) {
        nameOf(ps[i], w);
        if (wideEq(w, name)) return ps[i];
    }
    return nullptr;
}

// Chat line to everyone (same packet as WorldChat).
inline void say(const char* text) {
    mc::PlayerList* l = plist();
    if (!l) return;
    static WStr msg;
    msg.set(text);
    mc::ClientboundChatPacket* pkt =
        code::Func<mc::ClientboundChatPacket*, 0x021B7408, void*, const mstd::wstring&, int, int>()(nullptr, msg.ws(), 0, -1);
    if (valid(pkt)) l->broadcastAll(mc_boost::shared_ptr<mc::Packet>(pkt));
}

inline void sound(mc::SoundEvent* ev) {
    mc::PlayerList* l = plist();
    if (!l || !valid(ev)) return;
    mc::ClientboundSoundPacket* p = gameNew<mc::ClientboundSoundPacket>(128, ev, 1.0f, 1.0f);
    if (p) l->broadcastAll(mc_boost::shared_ptr<mc::Packet>(p));
}

inline void dropRef(SharedPtrRaw& sp) { code::Func<void, 0x0323E814, uint32_t*, int>()(&sp.cnt, 2); }

inline void setMode(mc::ServerPlayer* sp, int id) {
    mc::GameType* t = mc::GameType::byId(id);
    if (valid(t)) sp->setGameMode(t);
}

inline void clean(mc::ServerPlayer* sp) {
    mc::Inventory* inv = inventory((mc::Player*) sp);
    if (valid(inv)) code::Func<void, 0x024A2C94, mc::Inventory*>()(inv);
    code::Func<void, 0x02577F90, mc::LivingEntity*>()((mc::LivingEntity*) sp);
    ((mc::LivingEntity*) sp)->setHealth(20.0f);
    food(sp).foodLevel = 20;
}

inline void effect(mc::ServerPlayer* sp, int id, int amp, int ticks) { giveEffect(sp, id, amp, ticks); }

// Item with up to 2 enchantments, a count and (leather armour) a colour.
inline bool makeItem(int id, int count, SharedPtrRaw& out, int e1 = -1, int l1 = 0, int e2 = -1, int l2 = 0,
                     int rgb = -1, const char* potion = nullptr) {
    kit::Ench en[2];
    int ne = 0;
    if (e1 >= 0) en[ne++] = {e1, l1};
    if (e2 >= 0) en[ne++] = {e2, l2};
    kit::Piece p = {id, nullptr, en, ne, potion};
    bool was = g_traceOn;
    g_traceOn = false; // kit::make logs every step
    bool ok = kit::make(p, 0, false, false, out);
    g_traceOn = was;
    if (!ok) return false;
    *(int*) ((uint8_t*) out.ptr + 8) = count;
    if (rgb >= 0) {
        static WStr kDisplay, kColor;
        kDisplay.set("display");
        kColor.set("color");
        void* disp = code::Func<void*, 0x0248E20C, void*, const mstd::wstring&>()(out.ptr, kDisplay.ws());
        if (valid(disp)) code::Func<void, 0x0221AE10, void*, const mstd::wstring&, int>()(disp, kColor.ws(), rgb);
    }
    return true;
}

inline void give(mc::ServerPlayer* sp, int id, int count = 1, int e1 = -1, int l1 = 0, int e2 = -1, int l2 = 0,
                 const char* potion = nullptr) {
    mc::Inventory* inv = inventory((mc::Player*) sp);
    if (!valid(inv)) return;
    SharedPtrRaw it;
    if (!makeItem(id, count, it, e1, l1, e2, l2, -1, potion)) return;
    if (code::Func<bool, 0x0249D300, mc::Inventory*, SharedPtrRaw*>()(inv, &it)) kit::release(it);
}

inline void wear(mc::ServerPlayer* sp, mc::EquipmentSlot* slot, int id, int rgb = -1, int prot = 0) {
    if (!valid(slot)) return;
    SharedPtrRaw it;
    if (!makeItem(id, 1, it, prot > 0 ? 0 : -1, prot, -1, 0, rgb)) return;
    code::Func<void, 0x02725F70, mc::Player*, mc::EquipmentSlot*, SharedPtrRaw*>()((mc::Player*) sp, slot, &it);
    kit::release(it);
}

// Something on the head slot (a block works like a pumpkin), or nothing.
inline void setHead(mc::ServerPlayer* sp, int id) {
    mc::EquipmentSlot* slot = mc::EquipmentSlot::HEAD;
    if (!valid(slot)) return;
    SharedPtrRaw it;
    if (!makeItem(id > 0 ? id : 46, id > 0 ? 1 : 0, it)) return; // count 0 = empty slot
    code::Func<void, 0x02725F70, mc::Player*, mc::EquipmentSlot*, SharedPtrRaw*>()((mc::Player*) sp, slot, &it);
    kit::release(it);
}

// Blast at a position, no block damage (visual + knockback).
inline void boom(mc::ServerPlayer* sp, float power) {
    mc::Level* l = levelOf(sp);
    if (!valid(l)) return;
    mc::Vec3& p = pos(sp);
    SharedPtrRaw ret = {nullptr, 0}, src = {nullptr, 0};
    code::Func<void, 0x025606F8, mc::Level*, SharedPtrRaw*, SharedPtrRaw*, double, double, double, float, bool, bool>()(
        l, &ret, &src, p.x, p.y, p.z, power, false, false);
    if (ret.cnt) dropRef(ret);
}

inline void killPlayer(mc::ServerPlayer* sp) { code::Func<void, 0x0256E7F8, mc::LivingEntity*>()((mc::LivingEntity*) sp); }

// --------------------------------------------------------- minigame state
// Minecraft+0x250 = ClientMasterGameMode (null outside minigames), its state
// at +0x1A0: 0-4 lobby, 5 leaving the lobby, 6-10 round (7 = playing).
// (ClientMasterGameMode::IsInLobbyState / IsInActiveRoundState / IsRoundPlaying)
inline int mgState() {
    mc::Minecraft* m = minecraft();
    if (!valid(m)) return -1;
    uint8_t* cm = *(uint8_t**) ((uint8_t*) m + 0x250);
    if (!valid(cm)) return -1;
    return *(int*) (cm + 0x1A0);
}
inline bool inMinigame() { return mgState() >= 0; }
inline bool mgLobby() { int s = mgState(); return s >= 0 && s <= 5; }
inline bool mgPlaying() { return mgState() == 7; }
inline bool mgRound() { int s = mgState(); return s >= 6 && s <= 10; }

inline uint32_t stateOfBlock(int id) {
    mc::Block* b = mc::Block::byId(id);
    return valid(b) ? b->defaultBlockState() : 0;
}
inline void putBlock(mc::Level* l, int x, int y, int z, uint32_t st) {
    mc::BlockPos bp(x, y, z);
    l->setBlock(bp, st, 2, false);
}

// ------------------------------------------------------------ player state
struct PState {
    wchar_t name[33];
    int     team;    // 0 / 1, -1 = none
    bool    alive;
    bool    special; // leader, boss, TNT holder
    int     role;
};

static constexpr const char* TEAM_NAMES[2] = {"Red", "Blue"};
static constexpr int         TEAM_RGB[2]   = {0xB02E26, 0x3C44AA};

} // namespace games

struct GameModule;
inline GameModule* g_activeGame = nullptr;

struct GameModule : Module {
    games::PState ps[16];
    int           count    = 0;
    int           endTimer = 0;   // > 0: game decided, closing down
    bool          running  = false;
    bool          mg       = false; // running inside a real minigame round
    double        hx = 0, hy = 0, hz = 0; // where the host was when the round started
    double        lx = 0, ly = 0, lz = 0; // minigame lobby (last host position there)
    bool          haveLobby = false;
    bool          roundDone = false; // minigame: this round already had its game

    GameModule(const char* n, const char* d) : Module(n, CAT_GAMES, d, true, false) {}

    games::PState* stateOf(mc::ServerPlayer* sp) {
        wchar_t w[33];
        games::nameOf(sp, w);
        for (int i = 0; i < count; i++)
            if (wideEq(ps[i].name, w)) return &ps[i];
        return nullptr;
    }
    int alive(int team = -2) const {
        int n = 0;
        for (int i = 0; i < count; i++)
            if (ps[i].alive && (team == -2 || ps[i].team == team)) n++;
        return n;
    }

    // Collect everyone. Outside minigames: empty inventory and adventure
    // mode. In a minigame round the game handles modes and inventories.
    bool collect(mc::ServerPlayer* host) {
        mc::ServerPlayer* all[16];
        int n = games::allPlayers(all, 16);
        if (n < 2) {
            games::say("[VibeClient] This game needs at least 2 players.");
            return false;
        }
        for (int i = n - 1; i > 0; i--) {
            int j = games::rnd(i + 1);
            mc::ServerPlayer* t = all[i];
            all[i] = all[j];
            all[j] = t;
        }
        count = n;
        for (int i = 0; i < n; i++) {
            games::nameOf(all[i], ps[i].name);
            ps[i].team    = -1;
            ps[i].alive   = true;
            ps[i].special = false;
            ps[i].role    = 0;
            if (!mg) {
                games::clean(all[i]);
                games::setMode(all[i], 2); // adventure: no breaking the arena
            }
        }
        mc::Vec3& h = pos(host);
        hx = h.x, hy = h.y, hz = h.z;
        endTimer = 0;
        return true;
    }

    void eliminate(games::PState* s, const char* how) {
        if (!s || !s->alive) return;
        s->alive = false;
        char n[33], m[96];
        games::nameA(s->name, n);
        fmt(m, sizeof(m), "[VibeClient] %s %s (%d left)", n, how, alive());
        games::say(m);
    }

    void finish(const char* msg) {
        if (endTimer) return;
        games::say(msg);
        games::sound(mc::SoundEvent::note_pling);
        endTimer = 100; // 5 s
    }

    // Outside minigames, eliminated players watch as spectators.
    void tickCommon() {
        if (!mg) {
            mc::ServerPlayer* all[16];
            int n = games::allPlayers(all, 16);
            for (int i = 0; i < n; i++) {
                games::PState* s = stateOf(all[i]);
                if (s && !s->alive && all[i]->getHealth() > 0 && !all[i]->isSpectator()) games::setMode(all[i], 3);
            }
        }
        if (endTimer > 0 && --endTimer == 0) endRound();
    }

    void stopGame() {
        if (!running) return;
        onEnd();
        if (!mg) {
            mc::ServerPlayer* all[16];
            int n = games::allPlayers(all, 16);
            for (int i = 0; i < n; i++) {
                if (!stateOf(all[i])) continue;
                games::clean(all[i]);
                games::setMode(all[i], 0);
            }
        }
        count   = 0;
        running = false;
    }

    // Round over. In a minigame the module stays on and waits for the next
    // round; in a normal world it switches off.
    void endRound() {
        stopGame();
        if (!mg) enabled = false;
        else roundDone = true;
    }

    void begin(mc::ServerPlayer* host) {
        mg = games::inMinigame();
        running = startGame(host);
        if (!running) {
            count = 0;
            if (!mg) enabled = false;
            else roundDone = true; // e.g. not enough players: try again next round
        }
    }

    void onServerEnable(mc::ServerPlayer* host) override {
        if (g_activeGame && g_activeGame != this) {
            g_activeGame->stopGame();
            g_activeGame->enabled = false;
        }
        g_activeGame = this;
        running      = false;
        haveLobby    = false;
        roundDone    = false;
        if (games::inMinigame() && !games::mgPlaying())
            games::say("[VibeClient] Game armed: it starts when the round begins.");
        (void) host;
    }
    void onServerDisable(mc::ServerPlayer*) override {
        if (g_activeGame != this) return;
        bool was = running;
        stopGame();
        g_activeGame = nullptr;
        if (was) games::say("[VibeClient] Game over.");
    }
    void onServerTick(mc::ServerPlayer* host) override {
        if (g_activeGame != this) return;
        int st = games::mgState();
        if (st >= 0 && st <= 5) { // in the lobby: remember where it is, never start here
            mc::Vec3& h = pos(host);
            lx = h.x, ly = h.y, lz = h.z;
            haveLobby = true;
            roundDone = false;
            if (running) stopGame();
            return;
        }
        if (!running) {
            if (st < 0 || (st == 7 && !roundDone)) begin(host); // normal world, or the round is playing
            return;
        }
        if (mg && (st < 6 || st > 10)) { // round over
            stopGame();
            return;
        }
        tickCommon();
        if (running && !endTimer) tickGame(host);
    }

    virtual bool startGame(mc::ServerPlayer* host) = 0;
    virtual void tickGame(mc::ServerPlayer*) {}
    virtual void onEnd() {}
    virtual bool onAttack(mc::ServerPlayer*, mc::Entity*) { return true; } // false = cancel the hit
    virtual void onDeath(mc::ServerPlayer* v) { eliminate(stateOf(v), "was eliminated"); }
};

// ------------------------------------------------------------- team games
// TeamBattle, DefendLeader, Roles, BossBattle share this.
inline const char* const GAME_KITS[] = {"Iron", "Diamond", "God"};

struct TeamGame : GameModule {
    EnumSetting kitSet{this, "Kit", 0, GAME_KITS, 3};
    IntSetting  spread{this, "Spread", 12, 4, 40, 2, ""};
    BoolSetting teleport{this, "Teleport", false}; // inside Battle: let the minigame place players
    BoolSetting friendly{this, "Friendly Fire", false};

    // Remembered team spawn per player, for the normal-world fall-rescue below.
    double rsx[16] = {0}, rsy[16] = {0}, rsz[16] = {0};
    bool   spawned[16] = {false};

    TeamGame(const char* n, const char* d) : GameModule(n, d) {}

    void spawnAt(mc::ServerPlayer* sp, int team, int idx) {
        // In a normal world WE must place players (there is no minigame engine to
        // do it). Inside a real Battle round the engine places them, so only the
        // Teleport toggle opts in there.
        if (mg && !teleport) return;
        double x = hx + (team == 0 ? -1 : 1) * (double) spread.value;
        double z = hz + (idx % 6) * 1.5 - 3.75;
        sp->teleportTo(x, hy, z);
        games::PState* s = stateOf(sp);
        if (s) {
            int pi = (int) (s - ps);
            if (pi >= 0 && pi < 16) { rsx[pi] = x; rsy[pi] = hy; rsz[pi] = z; spawned[pi] = true; }
        }
    }

    void baseKit(mc::ServerPlayer* sp, int team) {
        int k     = kitSet;
        int sword = k == 0 ? 267 : 276; // iron / diamond
        int sharp = k == 2 ? 5 : 0;
        games::give(sp, sword, 1, sharp ? 16 : -1, sharp);
        games::give(sp, 261, 1, k == 2 ? 48 : -1, 5);  // bow (Power V for God)
        games::give(sp, 262, 32);                       // arrows
        games::give(sp, 322, k == 0 ? 2 : 4);           // golden apples
        games::give(sp, 364, 16);                       // steak
        int prot = k == 2 ? 4 : 0;
        int base = k == 0 ? 306 : 310;                  // iron / diamond armour
        games::wear(sp, mc::EquipmentSlot::HEAD, 298, games::TEAM_RGB[team & 1]); // team-coloured leather cap
        games::wear(sp, mc::EquipmentSlot::CHEST, base + 1, -1, prot);
        games::wear(sp, mc::EquipmentSlot::LEGGINGS, base + 2, -1, prot);
        games::wear(sp, mc::EquipmentSlot::BOOTS, base + 3, -1, prot);
    }

    // Split everyone into two teams.
    void splitTeams() {
        for (int i = 0; i < count; i++) ps[i].team = i & 1;
    }

    void announceTeams() {
        for (int t = 0; t < 2; t++) {
            char line[200];
            fmt(line, sizeof(line), "[%s] ", games::TEAM_NAMES[t]);
            int len = (int) strlen(line);
            for (int i = 0; i < count && len < 180; i++) {
                if (ps[i].team != t) continue;
                char n[33];
                games::nameA(ps[i].name, n);
                fmt(line + len, sizeof(line) - len, "%s%s ", n, ps[i].special ? "*" : "");
                len = (int) strlen(line);
            }
            games::say(line);
        }
    }

    // Kit, teleport and effects for everyone (after teams/roles are set).
    void setupAll() {
        for (int i = 0; i < 16; i++) spawned[i] = false;
        mc::ServerPlayer* all[16];
        int n = games::allPlayers(all, 16);
        int idx[2] = {0, 0};
        for (int i = 0; i < n; i++) {
            games::PState* s = stateOf(all[i]);
            if (!s) continue;
            equip(all[i], s);
            spawnAt(all[i], s->team, idx[s->team & 1]++);
        }
    }
    virtual void equip(mc::ServerPlayer* sp, games::PState* s) { baseKit(sp, s->team); }

    bool onAttack(mc::ServerPlayer* a, mc::Entity* v) override {
        if (friendly || !isPlayerType(typeOf(v))) return true;
        games::PState* sa = stateOf(a);
        games::PState* sv = stateOf((mc::ServerPlayer*) v);
        return !(sa && sv && sa->team == sv->team);
    }

    void tickGame(mc::ServerPlayer*) override {
        // Normal-world safety net: if anyone we placed drops far below their team
        // spawn (fell off the map / got yanked), put them back on their spawn.
        if (!mg) {
            mc::ServerPlayer* all[16];
            int n = games::allPlayers(all, 16);
            for (int i = 0; i < n; i++) {
                games::PState* s = stateOf(all[i]);
                if (!s || !s->alive) continue;
                int pi = (int) (s - ps);
                if (pi < 0 || pi >= 16 || !spawned[pi]) continue;
                if (pos(all[i]).y < rsy[pi] - 8.0) all[i]->teleportTo(rsx[pi], rsy[pi], rsz[pi]);
            }
        }
        int r = alive(0), b = alive(1);
        if (r == 0 && b == 0) finish("[VibeClient] Draw!");
        else if (b == 0) finish("[VibeClient] Red Team Win!");
        else if (r == 0) finish("[VibeClient] Blue Team Win!");
    }
};

struct TeamBattle : TeamGame {
    TeamBattle() : TeamGame("TeamBattle", "Red vs Blue: defeat everyone on the other team. Host.") {}
    bool startGame(mc::ServerPlayer* host) override {
        if (!collect(host)) return false;
        splitTeams();
        setupAll();
        games::say("[VibeClient] TEAM BATTLE: defeat all players on the other team!");
        announceTeams();
        return true;
    }
};

struct DefendLeader : TeamGame {
    DefendLeader() : TeamGame("DefendLeader", "Each team has a leader. Lose your leader and your team is out. Host.") {}
    bool startGame(mc::ServerPlayer* host) override {
        if (!collect(host)) return false;
        splitTeams();
        ps[0].special = true; // team 0 leader
        ps[1].special = true; // team 1 leader
        setupAll();
        games::say("[VibeClient] DEFEND THE LEADER: protect your leader (*), defeat theirs!");
        announceTeams();
        return true;
    }
    void equip(mc::ServerPlayer* sp, games::PState* s) override {
        baseKit(sp, s->team);
        if (s->special) {
            games::effect(sp, games::EFF_HEALTH_BOOST, 4, 1000000);
            games::effect(sp, games::EFF_GLOWING, 0, 1000000);
            sp->setHealth(40.0f);
        }
    }
    void onDeath(mc::ServerPlayer* v) override {
        games::PState* s = stateOf(v);
        if (!s || !s->alive) return;
        if (s->special) {
            char m[80];
            fmt(m, sizeof(m), "[VibeClient] The %s leader has fallen!", games::TEAM_NAMES[s->team & 1]);
            games::say(m);
            for (int i = 0; i < count; i++)
                if (ps[i].team == s->team) ps[i].alive = false;
            return;
        }
        eliminate(s, "was eliminated");
    }
};

inline const char* const ROLE_NAMES[] = {"Hero", "Archer", "Healer", "Witch"};
struct Roles : TeamGame {
    Roles() : TeamGame("Roles", "Team battle with jobs: Hero, Archer, Healer and Witch. Host.") {}
    bool startGame(mc::ServerPlayer* host) override {
        if (!collect(host)) return false;
        splitTeams();
        int perTeam[2] = {0, 0};
        for (int i = 0; i < count; i++) ps[i].role = perTeam[ps[i].team & 1]++ % 4;
        setupAll();
        games::say("[VibeClient] ROLES: every player has a job, work together!");
        announceTeams();
        for (int i = 0; i < count; i++) {
            char n[33], m[80];
            games::nameA(ps[i].name, n);
            fmt(m, sizeof(m), "%s is the %s %s", n, games::TEAM_NAMES[ps[i].team & 1], ROLE_NAMES[ps[i].role & 3]);
            games::say(m);
        }
        return true;
    }
    void equip(mc::ServerPlayer* sp, games::PState* s) override {
        int t = s->team & 1;
        games::wear(sp, mc::EquipmentSlot::HEAD, 298, games::TEAM_RGB[t]);
        games::give(sp, 364, 16);
        switch (s->role & 3) {
        case 0: // Hero
            games::give(sp, 276, 1, 16, 3);
            games::wear(sp, mc::EquipmentSlot::CHEST, 307);
            games::wear(sp, mc::EquipmentSlot::LEGGINGS, 308);
            games::wear(sp, mc::EquipmentSlot::BOOTS, 309);
            games::give(sp, 322, 2);
            break;
        case 1: // Archer
            games::give(sp, 261, 1, 48, 4, 51, 1); // Power IV + Infinity
            games::give(sp, 262, 1);
            games::give(sp, 272, 1);               // stone sword
            games::wear(sp, mc::EquipmentSlot::CHEST, 299, games::TEAM_RGB[t]);
            games::effect(sp, EFF_SPEED, 0, 1000000);
            break;
        case 2: // Healer
            games::give(sp, 267, 1);
            games::give(sp, 438, 6, -1, 0, -1, 0, "strong_healing");
            games::give(sp, 438, 2, -1, 0, -1, 0, "strong_regeneration");
            games::wear(sp, mc::EquipmentSlot::CHEST, 307);
            break;
        default: // Witch
            games::give(sp, 438, 6, -1, 0, -1, 0, "strong_harming");
            games::give(sp, 438, 4, -1, 0, -1, 0, "strong_poison");
            games::give(sp, 438, 2, -1, 0, -1, 0, "long_slowness");
            games::give(sp, 373, 2, -1, 0, -1, 0, "strong_healing");
            games::wear(sp, mc::EquipmentSlot::CHEST, 299, games::TEAM_RGB[t]);
            break;
        }
    }
};

struct BossBattle : TeamGame {
    IntSetting bosses{this, "Bosses", 2, 1, 2, 1, ""};
    BossBattle() : TeamGame("BossBattle", "One or two powerful bosses against everyone else. Host.") {}
    bool startGame(mc::ServerPlayer* host) override {
        if (!collect(host)) return false;
        int nb = count > 2 ? (int) bosses : 1;
        for (int i = 0; i < count; i++) {
            ps[i].team    = i < nb ? 1 : 0;
            ps[i].special = i < nb;
        }
        setupAll();
        games::say("[VibeClient] BOSS BATTLE: defeat the bosses (*) together!");
        announceTeams();
        return true;
    }
    void equip(mc::ServerPlayer* sp, games::PState* s) override {
        if (!s->special) {
            baseKit(sp, 0);
            return;
        }
        games::give(sp, 276, 1, 16, 5, 20, 2); // Sharpness V, Fire Aspect II
        games::give(sp, 322, 4);
        games::wear(sp, mc::EquipmentSlot::HEAD, 310, -1, 4);
        games::wear(sp, mc::EquipmentSlot::CHEST, 311, -1, 4);
        games::wear(sp, mc::EquipmentSlot::LEGGINGS, 312, -1, 4);
        games::wear(sp, mc::EquipmentSlot::BOOTS, 313, -1, 4);
        games::effect(sp, games::EFF_HEALTH_BOOST, 9, 1000000); // +40 HP
        games::effect(sp, EFF_RESISTANCE, 0, 1000000);
        games::effect(sp, games::EFF_GLOWING, 0, 1000000);
        sp->setHealth(60.0f);
    }
    void tickGame(mc::ServerPlayer*) override {
        if (alive(1) == 0) finish("[VibeClient] The bosses are down, the players win!");
        else if (alive(0) == 0) finish("[VibeClient] The bosses win!");
    }
};

// ---------------------------------------------------------------- TNT tag
struct TntTag : GameModule {
    IntSetting fuse{this, "Fuse", 30, 10, 90, 5, "s"};
    int ticks = 0, pause = 0;

    TntTag() : GameModule("TntTag", "Pass the TNT by hitting someone before it explodes. Host.") {}

    games::PState* holder() {
        for (int i = 0; i < count; i++)
            if (ps[i].alive && ps[i].special) return &ps[i];
        return nullptr;
    }
    void newRound() {
        int n = alive(), pick = games::rnd(n);
        for (int i = 0; i < count; i++) {
            ps[i].special = false;
            if (ps[i].alive && pick-- == 0) ps[i].special = true;
        }
        ticks = fuse * 20;
        games::PState* h = holder();
        if (!h) return;
        char nm[33], m[80];
        games::nameA(h->name, nm);
        fmt(m, sizeof(m), "[VibeClient] %s has the TNT! %d seconds...", nm, (int) fuse);
        games::say(m);
        mark(h);
    }
    void mark(games::PState* h) {
        mc::ServerPlayer* sp = games::findPlayer(h->name);
        if (!sp) return;
        games::effect(sp, games::EFF_GLOWING, 0, 1000000);
        games::effect(sp, EFF_SPEED, 1, 1000000);
        games::setHead(sp, 46); // TNT block on the head
    }
    void unmark(games::PState* h) {
        mc::ServerPlayer* sp = games::findPlayer(h->name);
        if (!sp) return;
        code::Func<void, 0x02577F90, mc::LivingEntity*>()((mc::LivingEntity*) sp);
        games::effect(sp, EFF_RESISTANCE, 4, 1000000);
        games::setHead(sp, 0);
    }
    void onEnd() override {
        games::PState* h = holder();
        if (h) unmark(h);
    }
    bool startGame(mc::ServerPlayer* host) override {
        if (!collect(host)) return false;
        mc::ServerPlayer* all[16];
        int n = games::allPlayers(all, 16);
        for (int i = 0; i < n; i++) {
            if (!stateOf(all[i])) continue;
            games::effect(all[i], EFF_RESISTANCE, 4, 1000000); // hits do no damage
            games::effect(all[i], EFF_SATURATION, 0, 1000000);
        }
        games::say("[VibeClient] TNT TAG: hit someone to pass the TNT before it explodes!");
        pause = 60;
        return true;
    }
    bool onAttack(mc::ServerPlayer* a, mc::Entity* v) override {
        if (!isPlayerType(typeOf(v))) return false;
        games::PState* sa = stateOf(a);
        games::PState* sv = stateOf((mc::ServerPlayer*) v);
        if (pause == 0 && sa && sv && sa->special && sv->alive && !sv->special) {
            sa->special = false;
            sv->special = true;
            unmark(sa);
            mark(sv);
            char nm[33], m[80];
            games::nameA(sv->name, nm);
            fmt(m, sizeof(m), "[VibeClient] %s has the TNT!", nm);
            games::say(m);
            return true; // the hit lands (knockback), resistance keeps it harmless
        }
        return true;
    }
    void tickGame(mc::ServerPlayer*) override {
        if (alive() <= 1) {
            for (int i = 0; i < count; i++) {
                if (!ps[i].alive) continue;
                char nm[33], m[80];
                games::nameA(ps[i].name, nm);
                fmt(m, sizeof(m), "[VibeClient] %s SURVIVED and wins TNT Tag!", nm);
                finish(m);
                return;
            }
            finish("[VibeClient] Nobody survived!");
            return;
        }
        if (pause > 0) {
            if (--pause == 0) newRound();
            return;
        }
        games::PState* h = holder();
        if (!h) {
            newRound();
            return;
        }
        ticks--;
        if (ticks > 0 && ticks % 20 == 0) {
            int s = ticks / 20;
            if (s == 10 || s <= 5) {
                char m[48];
                fmt(m, sizeof(m), "[VibeClient] %d...", s);
                games::say(m);
                games::sound(mc::SoundEvent::note_hat);
            }
        }
        if (ticks > 0) return;
        mc::ServerPlayer* sp = games::findPlayer(h->name);
        if (sp) {
            games::setHead(sp, 0);
            games::boom(sp, 2.0f);
            games::killPlayer(sp);
        }
        h->special = false;
        eliminate(h, "EXPLODED");
        pause = 60;
    }
    void onDeath(mc::ServerPlayer* v) override {
        games::PState* s = stateOf(v);
        if (s && s->alive) {
            s->special = false;
            eliminate(s, "EXPLODED");
            pause = 60;
        }
    }
};

// ------------------------------------------------------------- Knockback
// Knockback arena from Inupong's Custom Minigames (decoded from its data):
// 7 layers top-down, 17 x 17. S stone slab, Q quartz, T iron trapdoor,
// L sea lantern, G glass.
inline const char* const KB_ARENA[7][17] = {
    {"...SSQQQQQQQSS...", "..SQQQQQQQQQQQS..", ".SQQQQQQQQQQQQQS.", "SQQ..QQQQQQQ..QQS", "SQQ..QQQLQQQ..QQS", "QQQQQQQQQQQQQQQQQ", "QQQQQQQSSSQQQQQQQ", "QQQQQQS...SQQQQQQ", "QQQLQQS...SQLQQQQ", "QQQQQQS...SQQQQQQ", "QQQQQQQSSSQQQQQQQ", "QQQQQQQQQQQQQQQQQ", "SQQ..QQQLQQQ..QQS", "SQQ..QQQQQQQ..QQS", ".SQQQQQQQQQQQQQS.", "..SQQQQQQQQQQQS..", "...SSQQQQQQQSS..."},
    {".....SS...SS.....", "...Q.........Q...", ".................", ".Q.TT.......TT.Q.", "...TT...T...TT...", "S...............S", "S...............S", ".................", "...T........T....", ".................", "S...............S", "S...............S", "...TT...T...TT...", ".Q.TT.......TT.Q.", ".................", "...Q.........Q...", ".....SS...SS....."},
    {".................", "...Q.........Q...", ".................", ".Q.............Q.", ".................", ".................", ".................", ".................", "........G........", ".................", ".................", ".................", ".................", ".Q.............Q.", ".................", "...Q.........Q...", "................."},
    {".................", "...Q.........Q...", ".................", ".Q.............Q.", ".................", ".................", ".................", ".................", ".................", ".................", ".................", ".................", ".................", ".Q.............Q.", ".................", "...Q.........Q...", "................."},
    {".................", "...Q.........Q...", ".................", ".Q.............Q.", ".................", ".................", ".................", ".................", ".................", ".................", ".................", ".................", ".................", ".Q.............Q.", ".................", "...Q.........Q...", "................."},
    {".................", "...QQQQQQQQQQQ...", "..QQQ.......QQQ..", ".QQQ.........QQQ.", ".QQ...........QQ.", ".Q.............Q.", ".Q.............Q.", ".Q.............Q.", ".Q.............Q.", ".Q.............Q.", ".Q.............Q.", ".Q.............Q.", ".QQ...........QQ.", ".QQQ.........QQQ.", "..QQQ.......QQQ..", "...QQQQQQQQQQQ...", "................."},
    {".................", ".................", "....SSSSSSSSS....", "...SSSSSSSSSSS...", "..SSTSSSSSSSTSS..", "..SSSSSSSSSSSSS..", "..SSSSS...SSSSS..", "..SSSS.....SSSS..", "..SSSS.....SSSS..", "..SSSS.....SSSS..", "..SSSSS...SSSSS..", "..SSSSSSSSSSSSS..", "..SSTSSSSSSSTSS..", "...SSSSSSSSSSS...", "....SSSSSSSSS....", ".................", "................."},
};

struct Knockback : GameModule {
    IntSetting level{this, "Knockback", 5, 1, 10, 1, ""};
    IntSetting height{this, "Arena Height", 30, 10, 80, 5, ""};
    IntSetting depth{this, "Fall Depth", 3, 2, 10, 1, ""};
    int    ax = 0, ay = 0, az = 0; // arena centre, top layer
    bool   built = false;
    int    grace = 0;              // ticks after start where falling re-spawns you, not eliminates
    double kbx[16] = {0}, kbz[16] = {0}; // each player's spot on the arena

    Knockback() : GameModule("Knockback", "Everyone on a floating arena above the lobby: knock them off! Host.") {}

    void buildArena(mc::Level* l, bool remove) {
        uint32_t air = games::stateOfBlock(0);
        uint32_t S = games::stateOfBlock(44), Q = games::stateOfBlock(155), T = games::stateOfBlock(167),
                 L = games::stateOfBlock(169), G = games::stateOfBlock(95);
        for (int y = 0; y < 7; y++)
            for (int z = 0; z < 17; z++)
                for (int x = 0; x < 17; x++) {
                    char c = KB_ARENA[y][z][x];
                    if (c == '.') continue;
                    uint32_t st = remove ? air : c == 'S' ? S : c == 'Q' ? Q : c == 'T' ? T : c == 'L' ? L : G;
                    games::putBlock(l, ax + x - 8, ay - y, az + z - 8, st);
                }
    }

    bool startGame(mc::ServerPlayer* host) override {
        if (!collect(host)) return false;
        mc::Level* l = levelOf(host);
        if (!valid(l)) return false;
        double bx = haveLobby ? lx : hx, by = haveLobby ? ly : hy, bz = haveLobby ? lz : hz;
        ax = (int) floor(bx);
        az = (int) floor(bz);
        ay = (int) floor(by) + height;
        if (ay > 250) ay = 250;
        buildArena(l, false);
        built = true;
        // spots on the top layer, away from the holes
        static const int spots[8][2] = {{13, 8}, {3, 8}, {8, 13}, {8, 3}, {11, 11}, {5, 5}, {11, 5}, {5, 11}};
        mc::ServerPlayer* all[16];
        int n = games::allPlayers(all, 16), k = 0;
        for (int i = 0; i < n; i++) {
            games::PState* s = stateOf(all[i]);
            if (!s) continue;
            games::give(all[i], 280, 1, 19, level); // stick, Knockback
            games::effect(all[i], EFF_RESISTANCE, 4, 1000000);
            games::effect(all[i], EFF_SATURATION, 0, 1000000);
            const int* sp = spots[k % 8];
            double off = (k / 8) * 0.6;
            double tx = ax + sp[0] - 8 + 0.5 + off, tz = az + sp[1] - 8 + 0.5;
            int    pi = (int) (s - ps);
            if (pi >= 0 && pi < 16) { kbx[pi] = tx; kbz[pi] = tz; }
            all[i]->teleportTo(tx, ay + 1, tz);
            k++;
        }
        grace = 40; // 2 s: a stray respawn can't leave anyone under the platform
        games::say("[VibeClient] KNOCKBACK: hit the players and drop them!");
        return true;
    }
    // Keep every eliminated player locked into spectator, even inside a real
    // minigame round - so the minigame's own lives can't respawn them back onto
    // the arena. One fall = out, whatever the lives setting says.
    void lockSpectators() {
        mc::ServerPlayer* all[16];
        int n = games::allPlayers(all, 16);
        for (int i = 0; i < n; i++) {
            games::PState* s = stateOf(all[i]);
            if (s && !s->alive && !all[i]->isSpectator()) games::setMode(all[i], 3);
        }
    }
    // Put everyone back where the minigame lobby was (survival, clean), so the
    // round ends in the lobby rather than leaving the arena behind.
    void returnToLobby() {
        mc::ServerPlayer* all[16];
        int n = games::allPlayers(all, 16);
        double bx = haveLobby ? lx : hx, by = haveLobby ? ly : hy, bz = haveLobby ? lz : hz;
        for (int i = 0; i < n; i++) {
            games::clean(all[i]);
            games::setMode(all[i], 0); // survival
            all[i]->teleportTo(bx + 0.5, by + 1, bz + 0.5);
        }
    }
    void onEnd() override {
        if (!built) return;
        built = false;
        mc::ServerPlayer* all[16];
        if (games::allPlayers(all, 1) == 1 && valid(levelOf(all[0]))) buildArena(levelOf(all[0]), true);
        returnToLobby();
    }
    void tickGame(mc::ServerPlayer*) override {
        mc::ServerPlayer* all[16];
        int n = games::allPlayers(all, 16);
        // Grace window right after start: anyone below the arena is put back on
        // their spot instead of being eliminated, so a late respawn from the
        // minigame engine can't drop them under the platform at the whistle.
        if (grace > 0) {
            grace--;
            for (int i = 0; i < n; i++) {
                games::PState* s = stateOf(all[i]);
                if (!s || !s->alive) continue;
                if (pos(all[i]).y < ay + 1 - depth) {
                    int pi = (int) (s - ps);
                    if (pi >= 0 && pi < 16) all[i]->teleportTo(kbx[pi], ay + 1, kbz[pi]);
                }
            }
            lockSpectators();
            return;
        }
        for (int i = 0; i < n; i++) {
            games::PState* s = stateOf(all[i]);
            if (s && s->alive && pos(all[i]).y < ay + 1 - depth) {
                eliminate(s, "fell");
                games::setMode(all[i], 3); // dead = spectator at once, ignore lives
            }
        }
        lockSpectators();
        if (alive() <= 1) {
            for (int i = 0; i < count; i++) {
                if (!ps[i].alive) continue;
                char nm[33], m[80];
                games::nameA(ps[i].name, nm);
                fmt(m, sizeof(m), "[VibeClient] %s wins Knockback!", nm);
                finish(m);
                return;
            }
            finish("[VibeClient] Nobody is left!");
        }
    }
};

// ------------------------------------------------------- small game rules
// HitEffects: every player hit gives the victim a random effect for 5 s.
struct HitEffects : Module {
    HitEffects() : Module("HitEffects", CAT_GAMES, "Hitting a player gives them a random effect. Host.", true) {}
};
// SoupPvP: punch with a mushroom stew to heal 3.5 hearts (stew becomes a bowl).
struct SoupPvP : Module {
    SoupPvP() : Module("SoupPvP", CAT_GAMES, "Swing a mushroom stew to heal 3.5 hearts. Host.", true) {}
};

// ----------------------------------------------------------------- LobbySync
// Your custom spawn decoration lives in your own map files, so guests load
// their own (vanilla) copy and never see it. As host, sweep a box around you
// and broadcast each block to everyone with a ClientboundBlockUpdatePacket -
// this overwrites their local copy without touching your world. Stand in the
// decorated spawn and hit Sync.
struct LobbySync : Module {
    ActionSetting syncNow{this, "Sync Now"};
    IntSetting    radius{this, "Radius", 24, 4, 64, 4, ""};
    IntSetting    heightUp{this, "Height Up", 20, 4, 64, 4, ""};
    IntSetting    heightDown{this, "Height Down", 8, 0, 32, 4, ""};
    bool running = false;
    int  x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0, cx = 0, cy = 0, cz = 0;

    LobbySync()
        : Module("LobbySync", CAT_WORLD,
                 "Pushes your decorated spawn to everyone. Host: stand in it and hit Sync Now.", false) {}

    void onServerTick(mc::ServerPlayer* sp) override {
        if (syncNow.take() && !running) {
            mc::Vec3& p = pos(sp);
            int bx = (int) floor(p.x), by = (int) floor(p.y), bz = (int) floor(p.z);
            x0 = bx - radius; x1 = bx + radius;
            z0 = bz - radius; z1 = bz + radius;
            y0 = by - heightDown; y1 = by + heightUp;
            if (y0 < 0) y0 = 0;
            if (y1 > 255) y1 = 255;
            cx = x0; cy = y0; cz = z0;
            running = true;
            games::say("[VibeClient] Syncing lobby to everyone...");
        }
        if (!running) return;
        mc::Level* l = levelOf(sp);
        mc::PlayerList* pl = games::plist();
        if (!valid(l) || !pl) { running = false; return; }
        int scanned = 0;
        while (running && scanned < 1024) {
            scanned++;
            if (blockId(l, cx, cy, cz) != B_AIR) {
                mc::BlockPos bpos(cx, cy, cz);
                mc::ClientboundBlockUpdatePacket* pk = gameNew<mc::ClientboundBlockUpdatePacket>(128, l, bpos);
                if (pk) pl->broadcastAll(mc_boost::shared_ptr<mc::Packet>(pk));
            }
            if (++cx > x1) {
                cx = x0;
                if (++cy > y1) {
                    cy = y0;
                    if (++cz > z1) {
                        running = false;
                        games::say("[VibeClient] Lobby synced.");
                    }
                }
            }
        }
    }
};

// --------------------------------------------------------------- PlayerIDs
// Grabber: writes every player's name + 160-bit PlayerUID (uuid / uuid2 /
// uuid3 at Player+0x784/0x798/0x7AC) to SD, with a ready-to-paste blocklist
// line per player. Works in ANY world - yours or someone else's - by walking
// the client level's entity list, so you can collect an abuser's UUID the
// moment you run into them. Reads only; sends nothing.
struct PlayerIDs : Module {
    int cd = 0;
    PlayerIDs()
        : Module("PlayerIDs", CAT_MISC,
                 "Dumps every player's name + account UUID to SD (wiiu/vibeclient/playerids.txt) in any world, for the blocklist.") {}

    void writeOne(FILE* f, mc::Player* pl, int& count) {
        wchar_t w[33];
        char    u8[160]; // UTF-8: up to 32 code points, 4 bytes each, + null
        int ln = playerName(pl, w, 33);          // display name first, as shown in-game
        if (ln <= 0) ln = playerRawName(pl, w, 33); // fall back to the raw name field
        if (ln <= 0) w[0] = 0;
        wideToUtf8(w, u8, sizeof(u8));
        const uint32_t* u  = (const uint32_t*) ((const char*) pl + 0x784);
        const uint32_t* u2 = (const uint32_t*) ((const char*) pl + 0x798);
        const uint32_t* u3 = (const uint32_t*) ((const char*) pl + 0x7AC);
        fprintf(f, "%s\n", u8[0] ? u8 : "(no name)");
        // Raw UTF-16/32 code points, so a name your editor can't render is still
        // identifiable (and tells us if the name field was ever read wrong).
        fprintf(f, "  name cp:");
        for (int i = 0; w[i] && i < 32; i++) fprintf(f, " %04X", (uint32_t) w[i]);
        fprintf(f, "\n");
        fprintf(f, "  uuid : %08X %08X %08X %08X %08X\n", u[0], u[1], u[2], u[3], u[4]);
        fprintf(f, "  uuid2: %08X %08X %08X %08X %08X\n", u2[0], u2[1], u2[2], u2[3], u2[4]);
        fprintf(f, "  uuid3: %08X %08X %08X %08X %08X\n", u3[0], u3[1], u3[2], u3[3], u3[4]);
        fprintf(f, "  { 0x%08X,0x%08X,0x%08X,0x%08X,0x%08X }, // %s\n\n",
                u[0], u[1], u[2], u[3], u[4], u8[0] ? u8 : "unknown");
        count++;
    }

    void dump(mc::LocalPlayer* lp) {
        FILE* f = fopen("fs:/vol/external01/wiiu/vibeclient/playerids.txt", "w");
        if (!f) { notifyError("PlayerIDs: can't write to SD"); return; }
        fprintf(f, "VibeClient player IDs. Paste the { ... } line into blocklist.h to bar an account.\n\n");
        int count = 0;
        if (valid(lp)) writeOne(f, (mc::Player*) lp, count); // you, first
        mc::Level* lvl = clientLevel();
        int n = 0;
        SharedPtrRaw* list = lvl ? levelList(lvl, LVL_ENTITIES, n) : nullptr;
        for (int i = 0; list && i < n; i++) {
            mc::Entity* e = list[i].ptr;
            if (!valid(e) || e == (mc::Entity*) lp) continue;
            if (!isPlayerType(typeOf(e))) continue;
            writeOne(f, (mc::Player*) e, count);
        }
        fclose(f);
        char msg[48];
        fmt(msg, sizeof(msg), "PlayerIDs: wrote %d to SD", count);
        notify(msg);
    }

    void onEnable(mc::LocalPlayer* p) override { cd = 0; dump(p); }
    void onPostTick(mc::LocalPlayer* p) override {
        if (++cd >= 200) { cd = 0; dump(p); } // refresh ~every 10s as people come and go
    }
};

// --------------------------------------------------------------- KillPlayer
// Host moderation: send the chosen player straight to the death screen with one
// toggle, even through godmode. On LCE damage is decided on the HOST, so a
// guest's client-side godmode can't stop your server from killing them; the one
// case that can is the invulnerable ability (what godmode sets - it makes
// hurt() a no-op). So this clears that flag on the target, then kills them with
// the game's own LivingEntity::kill (OUT_OF_WORLD damage, which skips the normal
// damage path), and zeroes their health as a backstop. Acts on players in YOUR
// world, like /kill. Dial the slot - the module line shows who it is - flip it
// on, it fires once and turns itself back off.
struct KillPlayer : Module {
    IntSetting slot{this, "Target", 1, 1, 16, 1, ""}; // 1-based index into the server player list

    KillPlayer()
        : Module("KillPlayer", CAT_CHAT,
                 "One-shot: kill the chosen player in your world, through godmode. Host.", true) {}

    // The player at the current 1-based slot, plus its name and the player count.
    mc::ServerPlayer* pick(char* nameOut, int* total) {
        mc::ServerPlayer* all[16];
        int n = games::allPlayers(all, 16);
        if (total) *total = n;
        int s = (int) slot;
        if (s < 1 || s > n) { if (nameOut) nameOut[0] = 0; return nullptr; }
        mc::ServerPlayer* t = all[s - 1];
        if (nameOut) { wchar_t w[33]; games::nameOf(t, w); games::nameA(w, nameOut); }
        return t;
    }

    void info(char* out, int size) override {
        char nm[33]; int total = 0;
        mc::ServerPlayer* t = pick(nm, &total);
        if (t && nm[0]) fmt(out, size, "%d/%d %s", (int) slot, total, nm);
        else            fmt(out, size, "slot %d (no player)", (int) slot);
    }

    void onServerEnable(mc::ServerPlayer* host) override {
        char nm[33]; int total = 0;
        mc::ServerPlayer* t = pick(nm, &total);
        enabled = false; // one-shot button: fire once, then flip back off
        if (!valid(t)) { notifyError("KillPlayer: no player in that slot"); return; }
        abilities((mc::Player*) t).isInvulnerable = false; // defeat flag-based godmode
        games::killPlayer(t);                              // LivingEntity::kill -> die()
        ((mc::LivingEntity*) t)->setHealth(0.0f);          // backstop if a kill was swallowed
        char m[80];
        fmt(m, sizeof(m), "[VibeClient] %s was killed.", nm[0] ? nm : "A player");
        games::say(m);
        (void) host;
    }
};

inline TeamBattle   g_teamBattle;
inline DefendLeader g_defendLeader;
inline Roles        g_roles;
inline BossBattle   g_bossBattle;
inline TntTag       g_tntTag;
inline Knockback    g_knockbackGame;
inline HitEffects   g_hitEffects;
inline SoupPvP      g_soupPvp;
inline LobbySync    g_lobbySync;
inline PlayerIDs    g_playerIds;
inline KillPlayer   g_killPlayer;

inline bool gamesWantHooks() {
    return g_teamBattle.enabled || g_defendLeader.enabled || g_roles.enabled || g_bossBattle.enabled ||
           g_tntTag.enabled || g_knockbackGame.enabled || g_hitEffects.enabled || g_soupPvp.enabled;
}

// --- called from the hooks (server thread)
inline bool gameOnAttack(mc::ServerPlayer* a, mc::Entity* v) {
    if (!valid(v)) return true;
    bool allow = true;
    if (g_activeGame && g_activeGame->running && !g_activeGame->endTimer) allow = g_activeGame->onAttack(a, v);
    if (allow && g_hitEffects.enabled && isPlayerType(typeOf(v))) {
        static const int pool[] = {EFF_SPEED, games::EFF_SLOWNESS, games::EFF_FATIGUE, games::EFF_NAUSEA,
                                   games::EFF_BLINDNESS, games::EFF_HUNGER, games::EFF_WEAKNESS, games::EFF_POISON,
                                   games::EFF_WITHER, EFF_LEVITATION, games::EFF_GLOWING, EFF_JUMP};
        games::effect((mc::ServerPlayer*) v, pool[games::rnd(12)], 0, 100);
    }
    return allow;
}

inline void gameOnDeath(mc::ServerPlayer* v) {
    if (g_activeGame && g_activeGame->running && !g_activeGame->endTimer) g_activeGame->onDeath(v);
}

inline void gameOnSwing(mc::ServerPlayer* sp) {
    if (!g_soupPvp.enabled) return;
    mc::LivingEntity* le = (mc::LivingEntity*) sp;
    float h = le->getHealth(), mx = code::Func<float, 0x0257F6A8, mc::LivingEntity*>()(le);
    if (h <= 0 || h >= mx) return;
    SharedPtrRaw held = {nullptr, 0};
    code::Func<void, 0x02580CBC, mc::LivingEntity*, SharedPtrRaw*>()(le, &held); // getMainHandItem
    if (!valid(held.ptr)) return;
    mc::Item* it = *(mc::Item**) ((uint8_t*) held.ptr + 0x10);
    bool stew    = it == mc::Item::byId(282);
    games::dropRef(held);
    if (!stew) return;
    le->setHealth(h + 7.0f > mx ? mx : h + 7.0f);
    SharedPtrRaw bowl;
    if (!games::makeItem(281, 1, bowl)) return;
    code::Func<void, 0x02580E14, mc::LivingEntity*, int, SharedPtrRaw*>()(le, mc::InteractionHand::MAIN_HAND, &bowl);
    kit::release(bowl);
}

} // namespace mods
} // namespace cl
