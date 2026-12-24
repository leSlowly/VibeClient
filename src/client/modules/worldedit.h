#pragma once

// ---------------------------------------------------------------------------
// Building tools (batch 1: Inupong's WorldEdit / World Edit / Fill Command,
// Create Holograms). Host only: the changes are made on your world's server.
//
// WorldEdit: wooden axe = wand.
//   hit a block            -> position 1
//   use on a block         -> position 2
//   sneak + hit a block    -> pick that block (with its colour/variant) as material
//   No block picked: the block in your hand is the material.
//   Actions in the ClickGUI: Set, Clear, Walls, Hollow, Sphere, Copy, Paste, Undo.
//   With the axe in hand: D-Pad Up = Copy, Down = Paste, Left = Undo, Right = Set.
// ---------------------------------------------------------------------------

namespace cl {
namespace mods {

using namespace game;

namespace we {
constexpr int MAX_BLOCKS = 32768;
constexpr int PER_TICK   = 4096;
constexpr int WAND_ID    = 271; // wooden axe

inline uint32_t stateAt(mc::Level* l, int x, int y, int z) {
    mc::BlockPos bp(x, y, z);
    void* st = code::Func<void*, 0x0254CA88, mc::Level*, const mc::BlockPos&>()(l, bp); // Level::getBlockState
    return valid(st) ? (uint32_t) st : 0;
}
inline void setAt(mc::Level* l, int x, int y, int z, uint32_t st) {
    mc::BlockPos bp(x, y, z);
    l->setBlock(bp, st, 2, false);
}
inline uint32_t air() {
    mc::Block* b = mc::Block::byId(0);
    return valid(b) ? b->defaultBlockState() : 0;
}
inline bool sneaking(mc::Entity* e) { return code::Func<bool, 0x02340568, mc::Entity*>()(e); }

// --- not host: build with normal packets, like a player would
// ServerboundUseItemOnPacket(pos, face, hand, click xyz): placing against an
// air block puts the block right there. Creative START_DESTROY_BLOCK breaks
// instantly. In creative the hotbar slot is first set to the right item
// (ServerboundSetCreativeModeSlotPacket, slot 36 + hotbar index).
inline void* conn(mc::LocalPlayer* p) {
    void* c = *(void**) ((uint8_t*) p + 0x878);
    return valid(c) ? c : nullptr;
}
inline void send(mc::LocalPlayer* p, mc::Packet* pk) {
    void* c = conn(p);
    if (!c || !valid(pk)) return;
    mc_boost::shared_ptr<mc::Packet> sp(pk);
    code::Func<void, 0x0304A5D8, void*, const mc_boost::shared_ptr<mc::Packet>&>()(c, sp);
}
inline void* dirDown() { return *(void**) DPTR(0x104C24A0); }
inline void placeAt(mc::LocalPlayer* p, int x, int y, int z) {
    mc::BlockPos bp(x, y, z);
    send(p, code::Func<mc::Packet*, 0x028B25B8, void*, const mc::BlockPos&, void*, int, float, float, float>()(
                nullptr, bp, dirDown(), 0, 0.5f, 0.5f, 0.5f));
}
inline void breakAt(mc::LocalPlayer* p, int x, int y, int z) {
    mc::BlockPos bp(x, y, z);
    send(p, code::Func<mc::Packet*, 0x028AEC5C, void*, int, const mc::BlockPos&, void*, int>()(nullptr, 0, bp,
                                                                                                 dirDown(), 0));
}
// Pick-block item for a state (Block::getCloneItemInstance, r4 = return slot).
inline bool itemFor(uint32_t st, SharedPtrRaw& out) {
    void* b = *(void**) (st + 0xC);
    mc::Level* l = clientLevel();
    if (!valid(b) || !l) return false;
    mc::BlockPos bp(0, 0, 0);
    out = {nullptr, 0};
    code::Func<void, 0x020EADF8, void*, SharedPtrRaw*, mc::Level*, const mc::BlockPos&, uint32_t>()(b, &out, l, bp, st);
    return valid(out.ptr) && *(int*) ((uint8_t*) out.ptr + 8) > 0;
}
inline void dropRef(SharedPtrRaw& sp) {
    if (sp.cnt) code::Func<void, 0x0323E814, uint32_t*, int>()(&sp.cnt, 2);
}
// Put an item into the selected hotbar slot (creative only).
inline void holdItem(mc::LocalPlayer* p, SharedPtrRaw& it) {
    mc::Inventory* inv = inventory((mc::Player*) p);
    if (!valid(inv)) return;
    int sel = *(int*) ((uint8_t*) inv + 0x6C);
    code::Func<void, 0x0249EFAC, mc::Inventory*, int, SharedPtrRaw*>()(inv, sel, &it); // Inventory::setItem
    send(p, code::Func<mc::Packet*, 0x028B09F8, void*, int, SharedPtrRaw*>()(nullptr, 36 + sel, &it));
}

// undo: one step, the box of the last operation
inline uint32_t g_undo[MAX_BLOCKS];
inline int      g_undoBox[6];
inline int      g_undoCount = 0;
// clipboard
inline uint32_t g_clip[MAX_BLOCKS];
inline int      g_clipSize[3] = {0, 0, 0};
inline int      g_clipOff[3]  = {0, 0, 0}; // player position relative to the copied box
} // namespace we

enum WeOp { WE_NONE, WE_SET, WE_CLEAR, WE_WALLS, WE_HOLLOW, WE_SPHERE, WE_PASTE, WE_UNDO };

struct WorldEdit : Module {
    ActionSetting aSet{this, "Set"};
    ActionSetting aClear{this, "Clear"};
    ActionSetting aWalls{this, "Walls"};
    ActionSetting aHollow{this, "Hollow Box"};
    ActionSetting aSphere{this, "Sphere"};
    IntSetting    radius{this, "Radius", 5, 1, 15, 1, ""};
    BoolSetting   hollowSphere{this, "Hollow Sphere", false};
    ActionSetting aCopy{this, "Copy"};
    ActionSetting aPaste{this, "Paste"};
    BoolSetting   pasteAir{this, "Paste Air", false};
    ActionSetting aUndo{this, "Undo"};
    ActionSetting aUnpick{this, "Use Held Block"};

    volatile int p1[3] = {0, 0, 0}, p2[3] = {0, 0, 0};
    volatile bool have1 = false, have2 = false;
    volatile uint32_t picked = 0; // BlockState* picked with the wand

    // running job (server thread)
    int      op = WE_NONE;
    int      box[6];  // x1 y1 z1 x2 y2 z2 (inclusive)
    int      idx = 0, total = 0;
    uint32_t mat = 0;
    int      cx = 0, cy = 0, cz = 0; // sphere centre

    WorldEdit()
        : Module("WorldEdit", CAT_WORLD,
                 "Wooden axe: hit = pos 1, ZL = pos 2, sneak+hit = pick. D-Pad: Up copy, Down paste, Left undo, Right set.",
                 false) {}

    // Wand combos (client): while holding the wooden axe the D-Pad is WorldEdit's.
    // Up = Copy, Down = Paste, Left = Undo, Right = Set. ZL (use) = pos 2 from
    // the crosshair, so it works in any world.
    uint32_t prevPad = 0;
    void onPostTick(mc::LocalPlayer* p) override {
        bool wand = holdingWand() && !input::hideFromGame();
        uint32_t h = wand ? input::g_hold : 0;
        uint32_t pressed = h & ~prevPad;
        prevPad = h;
        if (!wand) return;
        input::g_injNext.mask |= input::UP | input::DOWN | input::LEFT | input::RIGHT | input::ZL;
        if (pressed & input::UP) aCopy.press();
        if (pressed & input::DOWN) aPaste.press();
        if (pressed & input::LEFT) aUndo.press();
        if (pressed & input::RIGHT) aSet.press();
        if (pressed & input::ZL) {
            // Minecraft (LocalPlayer+0x8B4) -> hitResult (+0x14C): pos 0/4/8, type +0xC (1 = block)
            uint8_t* mcp = *(uint8_t**) ((uint8_t*) p + 0x8B4);
            uint8_t* hr  = valid(mcp) ? *(uint8_t**) (mcp + 0x14C) : nullptr;
            if (valid(hr) && *(int*) (hr + 0xC) == 1) {
                mc::BlockPos bp(*(int*) hr, *(int*) (hr + 4), *(int*) (hr + 8));
                use(bp);
            }
        }
    }

    // ---------------------------------------------------------- not host
    // Same actions, built with packets within reach (move around for big jobs).
    FloatSetting reach{this, "Reach", 4.5f, 3.0f, 6.0f, 0.5f};
    IntSetting   speed{this, "Speed", 2, 1, 10, 1, "/t"};
    int      rOp = WE_NONE, rBox[6], rTotal = 0, rDone = 0, rPass = 0;
    uint32_t rTarget[we::MAX_BLOCKS / 1]; // what each position should become (0 = leave it)
    uint8_t  rState[we::MAX_BLOCKS];      // 0 todo, 1 sent, 2 ok
    uint32_t rHeld = 0;                   // state we last put in the hand
    bool     rUseHeld = false;            // place whatever is in the hand (no item switching)
    uint64_t rMsg  = 0;

    bool remoteStart(int o, const int* b, uint32_t m, mc::LocalPlayer* p) {
        int total = volume(b);
        if (total > we::MAX_BLOCKS) {
            char msg[96];
            fmt(msg, sizeof(msg), "WorldEdit: %d blocks is too many (max %d)", total, we::MAX_BLOCKS);
            notify(msg);
            return false;
        }
        mc::Level* l = clientLevel();
        if (!l) return false;
        // reuse the host job fields for blockFor()
        for (int i = 0; i < 6; i++) box[i] = rBox[i] = b[i];
        op  = o;
        mat = m;
        if (o == WE_SPHERE) { /* cx/cy/cz already set */ }
        int sx = b[3] - b[0] + 1, sz = b[5] - b[2] + 1;
        if (o != WE_UNDO) {
            for (int i = 0; i < 6; i++) we::g_undoBox[i] = b[i];
            we::g_undoCount = total;
        }
        for (int i = 0; i < total; i++) {
            int x = b[0] + i % sx, z = b[2] + (i / sx) % sz, y = b[1] + i / (sx * sz);
            uint32_t old = we::stateAt(l, x, y, z);
            uint32_t t   = blockFor(x, y, z, i, old);
            if (o != WE_UNDO) we::g_undo[i] = (t && t != old) ? old : 0;
            rTarget[i] = (t && t != old) ? t : 0;
            rState[i]  = rTarget[i] ? 0 : 2;
        }
        op     = WE_NONE; // the host engine stays idle
        rOp      = o;
        rUseHeld = (o == WE_SET || o == WE_WALLS || o == WE_HOLLOW || o == WE_SPHERE) && !picked;
        rTotal   = total;
        rDone  = 0;
        rPass  = 0;
        rHeld  = 0;
        (void) p;
        return true;
    }

    void remoteTick(mc::LocalPlayer* p) {
        mc::Level* l = clientLevel();
        if (!l || rOp == WE_NONE) return;
        bool creative = g_localGameMode == 1;
        uint32_t airSt = we::air();
        mc::Vec3& me = pos(p);
        double ex = me.x, ey = me.y + 1.62, ez = me.z, r2 = (double) reach.value * reach.value;
        int sx = rBox[3] - rBox[0] + 1, sz = rBox[5] - rBox[2] + 1;
        int actions = 0, left = 0, outOfReach = 0;
        for (int i = 0; i < rTotal; i++) {
            if (rState[i] == 2) continue;
            int x = rBox[0] + i % sx, z = rBox[2] + (i / sx) % sz, y = rBox[1] + i / (sx * sz);
            uint32_t cur = we::stateAt(l, x, y, z), t = rTarget[i];
            if (cur == t || (rUseHeld && t != airSt && cur != airSt && rState[i] == 1)) {
                rState[i] = 2; // (held block: its variant may differ from the default state)
                continue;
            }
            left++;
            if (rState[i] == 1 || rState[i] == 3) {
                // a break went out: once the spot is clear it can be placed
                if (rState[i] == 3 && cur == airSt) rState[i] = 0;
                else continue;
            }
            if (actions >= speed) continue;
            double dx = x + 0.5 - ex, dy = y + 0.5 - ey, dz = z + 0.5 - ez;
            if (dx * dx + dy * dy + dz * dz > r2) {
                outOfReach++;
                continue;
            }
            int  cid         = blockId(l, x, y, z);
            bool replaceable = cid == 0 || isLiquid(cid) || cid == 31 || cid == 32 || cid == 78 || cid == 106 ||
                               cid == 51 || cid == 175;
            if (t == airSt) {
                if (isLiquid(cid) || !creative) { // can't break liquids / not in survival
                    rState[i] = 2;
                    continue;
                }
                we::breakAt(p, x, y, z);
                rState[i] = 1;
                actions++;
                continue;
            }
            if (!replaceable) { // something solid has to go first
                if (!creative) continue;
                we::breakAt(p, x, y, z);
                rState[i] = 3;
                actions++;
                continue;
            }
            if (creative && !rUseHeld && rHeld != t) {
                SharedPtrRaw it;
                if (!we::itemFor(t, it)) {
                    rState[i] = 2; // no item for this block (e.g. fire): skip it
                    continue;
                }
                we::holdItem(p, it);
                we::dropRef(it);
                rHeld = t;
            }
            we::placeAt(p, x, y, z);
            rState[i] = 1;
            actions++;
        }
        if (left == 0 || (actions == 0 && outOfReach == 0 && left > 0)) {
            // everything sent: check again (the server may have refused some)
            bool retry = false;
            for (int i = 0; i < rTotal; i++)
                if (rState[i] == 1 || rState[i] == 3) rState[i] = 0, retry = true;
            if (left == 0 || !retry || ++rPass > 2) {
                char msg[96];
                if (left == 0) fmt(msg, sizeof(msg), "WorldEdit: done");
                else fmt(msg, sizeof(msg), "WorldEdit: stopped, %d blocks couldn't be placed%s", left,
                         creative ? "" : " (creative works best)");
                notify(msg);
                if (rOp != WE_UNDO) we::g_undoCount = rTotal;
                else we::g_undoCount = 0;
                rOp = WE_NONE;
            }
            return;
        }
        rDone = rTotal - left;
        if (outOfReach && actions == 0 && nowMs() - rMsg > 4000) {
            rMsg = nowMs();
            char msg[96];
            fmt(msg, sizeof(msg), "WorldEdit: %d blocks left, move closer", left);
            notify(msg);
        }
    }

    // Not host: actions are handled here (client thread).
    void onPreTick(mc::LocalPlayer* p) override {
        if (isHost()) return;
        if (rOp != WE_NONE) {
            remoteTick(p);
            return;
        }
        mc::Level* l = clientLevel();
        if (!l) return;
        int b[6];
        if (aUnpick.take()) {
            picked = 0;
            notify("WorldEdit: using the block in your hand");
        }
        bool set = aSet.take(), clear = aClear.take(), walls = aWalls.take(), hollow = aHollow.take();
        bool sphere = aSphere.take(), copy = aCopy.take(), paste = aPaste.take(), undo = aUndo.take();
        uint32_t m = 0;
        if (set || walls || hollow || sphere) {
            m = material((mc::ServerPlayer*) p); // works on any LivingEntity
            if (!m) {
                notify("WorldEdit: hold a block or pick one (sneak + hit with the axe)");
                return;
            }
        }
        if (set || walls || hollow) {
            if (selection(b)) remoteStart(set ? WE_SET : walls ? WE_WALLS : WE_HOLLOW, b, m, p);
        } else if (clear) {
            if (g_localGameMode != 1) notify("WorldEdit: clearing needs creative mode in other worlds");
            else if (selection(b)) remoteStart(WE_CLEAR, b, 0, p);
        } else if (sphere) {
            if (!have1) notify("WorldEdit: set pos 1 (the centre) first");
            else {
                cx = p1[0], cy = p1[1], cz = p1[2];
                int r = radius;
                int bb[6] = {cx - r, cy - r, cz - r, cx + r, cy + r, cz + r};
                remoteStart(WE_SPHERE, bb, m, p);
            }
        } else if (copy) {
            doCopy(l, (mc::Entity*) p);
        } else if (paste) {
            if (!we::g_clipSize[0]) notify("WorldEdit: nothing copied yet");
            else if (g_localGameMode != 1) notify("WorldEdit: pasting needs creative mode in other worlds");
            else {
                int bb[6];
                pasteBox((mc::Entity*) p, bb);
                remoteStart(WE_PASTE, bb, 0, p);
            }
        } else if (undo) {
            if (!we::g_undoCount) notify("WorldEdit: nothing to undo");
            else remoteStart(WE_UNDO, we::g_undoBox, 0, p);
        }
    }

    void doCopy(mc::Level* l, mc::Entity* who) {
        int b[6];
        char msg[96];
        if (!selection(b)) return;
        int v = volume(b);
        if (v > we::MAX_BLOCKS) {
            fmt(msg, sizeof(msg), "WorldEdit: %d blocks is too many to copy", v);
            notify(msg);
            return;
        }
        int i = 0;
        for (int y = b[1]; y <= b[4]; y++)
            for (int z = b[2]; z <= b[5]; z++)
                for (int x = b[0]; x <= b[3]; x++) we::g_clip[i++] = we::stateAt(l, x, y, z);
        we::g_clipSize[0] = b[3] - b[0] + 1;
        we::g_clipSize[1] = b[4] - b[1] + 1;
        we::g_clipSize[2] = b[5] - b[2] + 1;
        mc::Vec3& pp = pos(who);
        we::g_clipOff[0] = b[0] - (int) floor(pp.x);
        we::g_clipOff[1] = b[1] - (int) floor(pp.y);
        we::g_clipOff[2] = b[2] - (int) floor(pp.z);
        fmt(msg, sizeof(msg), "WorldEdit: copied %d blocks", v);
        notify(msg);
    }
    void pasteBox(mc::Entity* who, int* bb) {
        mc::Vec3& pp = pos(who);
        bb[0] = (int) floor(pp.x) + we::g_clipOff[0];
        bb[1] = (int) floor(pp.y) + we::g_clipOff[1];
        bb[2] = (int) floor(pp.z) + we::g_clipOff[2];
        bb[3] = bb[0] + we::g_clipSize[0] - 1;
        bb[4] = bb[1] + we::g_clipSize[1] - 1;
        bb[5] = bb[2] + we::g_clipSize[2] - 1;
    }

    bool holdingWand() {
        mc::LocalPlayer* p = localPlayer();
        return enabled && p && pvp::heldItem((mc::LivingEntity*) p) == mc::Item::byId(we::WAND_ID);
    }

    // client: wand hit
    void hit(const mc::BlockPos& pos) {
        mc::LocalPlayer* p = localPlayer();
        char m[96];
        if (p && we::sneaking((mc::Entity*) p)) {
            mc::Level* l = clientLevel();
            uint32_t st  = l ? we::stateAt(l, pos.x, pos.y, pos.z) : 0;
            if (st) {
                picked = st;
                fmt(m, sizeof(m), "WorldEdit: picked the block at %d %d %d", pos.x, pos.y, pos.z);
                notify(m);
            }
            return;
        }
        p1[0] = pos.x, p1[1] = pos.y, p1[2] = pos.z;
        have1 = true;
        fmt(m, sizeof(m), "WorldEdit: pos 1 = %d %d %d", pos.x, pos.y, pos.z);
        notify(m);
    }
    // server: wand use (host only)
    void use(const mc::BlockPos& pos) {
        p2[0] = pos.x, p2[1] = pos.y, p2[2] = pos.z;
        have2 = true;
        char m[96];
        fmt(m, sizeof(m), "WorldEdit: pos 2 = %d %d %d", pos.x, pos.y, pos.z);
        notify(m);
    }

    bool selection(int* b) {
        if (!have1 || !have2) {
            notify("WorldEdit: set pos 1 and pos 2 with the wooden axe first");
            return false;
        }
        for (int i = 0; i < 3; i++) {
            b[i]     = p1[i] < p2[i] ? p1[i] : p2[i];
            b[i + 3] = p1[i] > p2[i] ? p1[i] : p2[i];
        }
        return true;
    }
    static int volume(const int* b) { return (b[3] - b[0] + 1) * (b[4] - b[1] + 1) * (b[5] - b[2] + 1); }

    uint32_t material(mc::ServerPlayer* sp) {
        if (picked) return picked;
        mc::Item* it = pvp::heldItem((mc::LivingEntity*) sp);
        if (!valid(it)) return 0;
        mc::Block* b = code::Func<mc::Block*, 0x020E634C, mc::Item*>()(it); // Block::byItem
        if (!valid(b) || b == mc::Block::byId(0)) return 0;
        return b->defaultBlockState();
    }

    bool startJob(int o, const int* b, uint32_t m) {
        for (int i = 0; i < 6; i++) box[i] = b[i];
        total = volume(box);
        if (total > we::MAX_BLOCKS) {
            char msg[96];
            fmt(msg, sizeof(msg), "WorldEdit: %d blocks is too many (max %d)", total, we::MAX_BLOCKS);
            notify(msg);
            return false;
        }
        op  = o;
        mat = m;
        idx = 0;
        if (o != WE_UNDO) {
            for (int i = 0; i < 6; i++) we::g_undoBox[i] = box[i];
            we::g_undoCount = 0;
        }
        return true;
    }

    // what goes at (x, y, z) for the running job; 0 = leave it
    uint32_t blockFor(int x, int y, int z, int i, uint32_t old) {
        switch (op) {
        case WE_SET: return mat;
        case WE_CLEAR: return we::air();
        case WE_WALLS:
            return (x == box[0] || x == box[3] || z == box[2] || z == box[5]) ? mat : 0;
        case WE_HOLLOW:
            return (x == box[0] || x == box[3] || y == box[1] || y == box[4] || z == box[2] || z == box[5]) ? mat : 0;
        case WE_SPHERE: {
            int dx = x - cx, dy = y - cy, dz = z - cz, r = radius;
            int d2 = dx * dx + dy * dy + dz * dz;
            if (d2 > r * r + r) return 0;
            if (hollowSphere && d2 < (r - 1) * (r - 1) + (r - 1)) return 0;
            return mat;
        }
        case WE_PASTE: {
            uint32_t c = we::g_clip[i];
            if (!c || (!pasteAir && c == we::air())) return 0;
            return c;
        }
        case WE_UNDO: return we::g_undo[i] ? we::g_undo[i] : 0;
        }
        (void) old;
        return 0;
    }

    void onServerTick(mc::ServerPlayer* sp) override {
        mc::Level* l = levelOf(sp);
        if (!valid(l)) return;
        int b[6];
        char msg[96];
        if (op == WE_NONE) {
            if (aUnpick.take()) {
                picked = 0;
                notify("WorldEdit: using the block in your hand");
            }
            bool set = aSet.take(), clear = aClear.take(), walls = aWalls.take(), hollow = aHollow.take();
            bool sphere = aSphere.take(), copy = aCopy.take(), paste = aPaste.take(), undo = aUndo.take();
            if (set || walls || hollow) {
                uint32_t m = material(sp);
                if (!m) notify("WorldEdit: hold a block or pick one (sneak + hit with the axe)");
                else if (selection(b)) startJob(set ? WE_SET : walls ? WE_WALLS : WE_HOLLOW, b, m);
            } else if (clear) {
                if (selection(b)) startJob(WE_CLEAR, b, 0);
            } else if (sphere) {
                uint32_t m = material(sp);
                if (!m) notify("WorldEdit: hold a block or pick one (sneak + hit with the axe)");
                else if (!have1) notify("WorldEdit: set pos 1 (the centre) first");
                else {
                    cx = p1[0], cy = p1[1], cz = p1[2];
                    int r = radius;
                    int bb[6] = {cx - r, cy - r, cz - r, cx + r, cy + r, cz + r};
                    startJob(WE_SPHERE, bb, m);
                }
            } else if (copy) {
                doCopy(l, (mc::Entity*) sp);
            } else if (paste) {
                if (!we::g_clipSize[0]) notify("WorldEdit: nothing copied yet");
                else {
                    int bb[6];
                    pasteBox((mc::Entity*) sp, bb);
                    startJob(WE_PASTE, bb, 0);
                }
            } else if (undo) {
                if (!we::g_undoCount) notify("WorldEdit: nothing to undo");
                else startJob(WE_UNDO, we::g_undoBox, 0);
            }
            return;
        }

        // run the job, a slice per tick (box order: y, z, x)
        int sx = box[3] - box[0] + 1, sz = box[5] - box[2] + 1;
        int end = idx + we::PER_TICK < total ? idx + we::PER_TICK : total;
        for (; idx < end; idx++) {
            int x = box[0] + idx % sx, z = box[2] + (idx / sx) % sz, y = box[1] + idx / (sx * sz);
            if (y < 0 || y > 255) continue;
            uint32_t old = we::stateAt(l, x, y, z);
            if (op != WE_UNDO) we::g_undo[idx] = 0;
            uint32_t nw = blockFor(x, y, z, idx, old);
            if (!nw || nw == old) continue;
            if (op != WE_UNDO) we::g_undo[idx] = old;
            we::setAt(l, x, y, z, nw);
        }
        if (idx >= total) {
            if (op != WE_UNDO) we::g_undoCount = total;
            else we::g_undoCount = 0;
            fmt(msg, sizeof(msg), "WorldEdit: done (%d blocks checked)", total);
            notify(msg);
            op = WE_NONE;
        }
    }

    void info(char* out, int size) override {
        if (op != WE_NONE) fmt(out, size, "%d%%", total ? idx * 100 / total : 0);
        else if (rOp != WE_NONE) fmt(out, size, "%d%%", rTotal ? rDone * 100 / rTotal : 0);
        else if (have1 && have2) {
            int b[6];
            for (int i = 0; i < 3; i++) {
                b[i]     = p1[i] < p2[i] ? p1[i] : p2[i];
                b[i + 3] = p1[i] > p2[i] ? p1[i] : p2[i];
            }
            fmt(out, size, "%d", volume(b));
        } else out[0] = 0;
    }

    void onRender3D(float) override {
        if (!have1 && !have2) return;
        draw::begin3D(true);
        if (have1) draw::boxOutline(p1[0], p1[1], p1[2], p1[0] + 1, p1[1] + 1, p1[2] + 1, 0xE03030, 255, 2.5f);
        if (have2) draw::boxOutline(p2[0], p2[1], p2[2], p2[0] + 1, p2[1] + 1, p2[2] + 1, 0x3060E0, 255, 2.5f);
        if (have1 && have2) {
            double x1 = p1[0] < p2[0] ? p1[0] : p2[0], x2 = (p1[0] > p2[0] ? p1[0] : p2[0]) + 1;
            double y1 = p1[1] < p2[1] ? p1[1] : p2[1], y2 = (p1[1] > p2[1] ? p1[1] : p2[1]) + 1;
            double z1 = p1[2] < p2[2] ? p1[2] : p2[2], z2 = (p1[2] > p2[2] ? p1[2] : p2[2]) + 1;
            draw::boxOutline(x1, y1, z1, x2, y2, z2, accentRGB(), 200, 1.5f);
        }
        draw::end3D();
    }
};
inline WorldEdit g_worldEdit;

// Server side of the wand (from the useOn hooks): only the host's own use counts.
inline bool weWandUse(void* item, mc::Player* pl, mc::Level* level, const mc::BlockPos& pos) {
    if (!g_worldEdit.enabled || item != (void*) mc::Item::byId(we::WAND_ID) || level == clientLevel()) return false;
    if (!valid(pl) || !isHostPlayer((mc::ServerPlayer*) pl)) return false;
    g_worldEdit.use(pos);
    return true;
}

// ---------------------------------------------------------------- Holograms
// Floating text: an invisible marker armor stand with its name shown
// (EntityIO::newEntity(30) + Entity::setCustomName / setInvisible /
// setNoGravity, ArmorStand::setMarker, ServerLevel::addEntity).
inline wchar_t       g_holoText[64];
inline volatile bool g_holoPending = false;

inline int hologramKeyboardDone(void*, bool) {
    mc::CInput* in = mc::CInput::GetInput();
    if (!valid(in)) return 0;
    wchar_t buf[64];
    memset(buf, 0, sizeof(buf));
    in->GetText(buf, 63);
    if (!buf[0]) return 0;
    for (int i = 0; i < 64; i++) g_holoText[i] = buf[i];
    g_holoText[63] = 0;
    g_holoPending  = true;
    return 0;
}

struct Holograms : Module {
    ActionSetting place{this, "Place Hologram"};
    ActionSetting removeNear{this, "Remove Nearby"};
    FloatSetting  height{this, "Height", 1.0f, 0.0f, 3.0f, 0.25f};
    Holograms()
        : Module("Holograms", CAT_WORLD, "Floating text where you stand (§ colour codes work). Host.", true) {}

    void onPostTick(mc::LocalPlayer*) override {
        if (!place.take()) return;
        mc::CInput* in = mc::CInput::GetInput();
        if (valid(in)) in->RequestKeyboard(L"Hologram text", L"", 0, 60, hologramKeyboardDone, nullptr, mc::CInput::KeyboardMode::FULL);
    }

    void onServerTick(mc::ServerPlayer* sp) override {
        mc::Level* l = levelOf(sp);
        if (!valid(l)) return;
        if (removeNear.take()) {
            mc::Vec3& me = pos(sp);
            int n = 0, removed = 0;
            SharedPtrRaw* ents = levelList(l, LVL_ENTITIES, n);
            for (int i = 0; ents && i < n; i++) {
                mc::Entity* e = ents[i].ptr;
                if (!valid(e) || typeOf(e) != T_ARMOR_STAND) continue;
                mc::Vec3& ep = pos(e);
                double dx = ep.x - me.x, dy = ep.y - me.y, dz = ep.z - me.z;
                if (dx * dx + dy * dy + dz * dz > 9.0) continue;
                code::Func<void, 0x0232B538, mc::Entity*>()(e); // Entity::remove
                removed++;
            }
            char m[64];
            fmt(m, sizeof(m), "Holograms: removed %d", removed);
            notify(m);
        }
        if (!g_holoPending) return;
        g_holoPending = false;

        SharedPtrRaw ent = {nullptr, 0};
        code::Func<void, 0x023A7E04, SharedPtrRaw*, int, mc::Level*>()(&ent, 30, l); // EntityIO::newEntity(armor stand)
        mc::Entity* e = ent.ptr;
        if (!valid(e)) {
            notify("Holograms: couldn't create the armor stand");
            return;
        }
        mc::Vec3& me = pos(sp);
        code::Func<void, 0x0233474C, mc::Entity*, double, double, double, float, float>()(e, me.x, me.y + height - 1.0,
                                                                                          me.z, 0.0f, 0.0f); // moveTo
        static WStr name, none;
        name.set("");
        name.appendW(g_holoText, 63);
        none.set("");
        code::Func<void, 0x023467E4, mc::Entity*, const mstd::wstring&, const mstd::wstring&, bool>()(e, name.ws(),
                                                                                                    none.ws(), false);
        code::Func<void, 0x02347228, mc::Entity*, bool>()(e, true);  // setCustomNameVisible
        code::Func<void, 0x02340C74, mc::Entity*, bool>()(e, true);  // setInvisible
        code::Func<void, 0x023314A4, mc::Entity*, bool>()(e, true);  // setNoGravity
        code::Func<void, 0x0208D860, mc::Entity*, bool>()(e, true);  // ArmorStand::setMarker
        code::Func<void, 0x032C06DC, mc::Level*, SharedPtrRaw*>()(l, &ent); // ServerLevel::addEntity
        code::Func<void, 0x0323E814, uint32_t*, int>()(&ent.cnt, 2);     // drop our reference
        notify("Holograms: placed");
    }
};
inline Holograms g_holograms;

} // namespace mods
} // namespace cl
