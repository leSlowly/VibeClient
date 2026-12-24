#pragma once

// ---------------------------------------------------------------------------
// Patch modules: one-instruction game patches (from the AGME01 code list),
// each checked against the original instruction before it is written and
// restored when the module is turned off. Addresses verified in the RPX.
// ---------------------------------------------------------------------------

namespace cl {
namespace mods {

// The kernel copy (KernelCopyData) crashes on hardware, so patches don't
// write game code themselves. FunctionPatcher (which already works for all
// hooks) puts a jump at `addr` to a small stub in the plugin. The stub runs
// the patched instruction and jumps back. The jump uses r11, CTR and cr0,
// which are checked to be unused after every site (ChunkDisplay and AirJump
// need their own stubs, see below).
struct CodePatch {
    uint32_t addr;
    uint32_t orig; // instruction expected at addr
    void (*stub)();
};

// Stub: one instruction, then jump to addr + 4.
#define CL_STUB(name, ins, back)                                                     \
    extern "C" void name();                                                            \
    asm(".section .text." #name ",\"ax\"\n.global " #name "\n.align 2\n" #name ":\n"   \
        ".long " #ins "\n"                                                             \
        "lis 11, (" #back ")@h\n"                                                      \
        "ori 11, 11, (" #back ")@l\n"                                                  \
        "mtctr 11\nbctr\n.previous\n");

// Asm helpers for hand-written stubs. VJMP returns through r11/CTR (both
// already clobbered by FunctionPatcher's jump), VJMP12 through r12/CTR where
// r11 is still needed, VJMPLR through r11/LR where the game still needs CTR
// (only inside non-leaf functions, whose LR is saved on the stack).
asm(".macro VJMP a\n lis 11, (\\a)@h\n ori 11, 11, (\\a)@l\n mtctr 11\n bctr\n.endm\n"
    ".macro VJMP12 a\n lis 12, (\\a)@h\n ori 12, 12, (\\a)@l\n mtctr 12\n bctr\n.endm\n"
    ".macro VJMPLR a\n lis 11, (\\a)@h\n ori 11, 11, (\\a)@l\n mtlr 11\n blr\n.endm\n");

// Stub with hand-written body (asm text, one instruction per line).
#define CL_ASM(name, body)                                                             \
    extern "C" void name();                                                            \
    asm(".section .text." #name ",\"ax\"\n.global " #name "\n.align 2\n" #name ":\n"   \
        body ".previous\n");

// One set of patches that is applied or removed together.
struct PatchGroup {
    const CodePatch*      patches;
    int                   count;
    bool                  applied = false;
    bool                  broken  = false; // original didn't match: never touch it
    uint32_t              gen     = 0;
    PatchedFunctionHandle handles[8]   = {};
    uint32_t              realDummy[8] = {};

    PatchGroup(const CodePatch* p, int cnt) : patches(p), count(cnt > 8 ? 8 : cnt) {}

    void sync(bool want, const char* name) {
        if (applied && gen != cl_port::g_fpGen) { // removed when the game closed
            applied = false;
            for (auto& h : handles) h = 0;
        }
        if (want == applied || broken) return;
        cl::traceWrite("patch toggle: ", name, want ? " on" : " off");
        if (want) {
            for (int i = 0; i < count; i++) {
                if (cl_port::read32(patches[i].addr) != patches[i].orig) {
                    broken = true;
                    char msg[96];
                    fmt(msg, sizeof(msg), "VibeClient: %s doesn't match this game version", name);
                    notifyError(msg);
                    return;
                }
            }
            for (int i = 0; i < count; i++) {
                handles[i] = cl_port::fpPatchH(patches[i].addr, (uint32_t) patches[i].stub, &realDummy[i]);
                if (!handles[i]) {
                    for (int j = 0; j < i; j++) cl_port::fpRemoveOne(handles[j]), handles[j] = 0;
                    broken = true;
                    cl::traceWrite("patch failed: ", name);
                    return;
                }
            }
            gen = cl_port::g_fpGen;
        } else {
            for (int i = 0; i < count; i++) cl_port::fpRemoveOne(handles[i]), handles[i] = 0;
        }
        cl::traceWrite("patch toggle done: ", name);
        applied = want;
    }
};

struct PatchModule : Module {
    PatchGroup group;

    PatchModule(const char* n, Category c, const char* d, const CodePatch* p, int cnt, bool host = false)
        : Module(n, c, d, host), group(p, cnt) {}

    virtual void sync() { group.sync(enabled, name); }
};

CL_STUB(stub_02AE8B30, 0x38600001, 0x02AE8B34)
CL_STUB(stub_02AEF828, 0x38600001, 0x02AEF82C)
CL_STUB(stub_031B2B4C, 0x38600001, 0x031B2B50)
CL_STUB(stub_0205C430, 0x38600000, 0x0205C434)
CL_STUB(stub_031AE8B4, 0x38600001, 0x031AE8B8)
CL_STUB(stub_025A9850, 0x38600001, 0x025A9854)
CL_STUB(stub_0255F788, 0x3B200000, 0x0255F78C)
CL_STUB(stub_0256CDFC, 0x38600001, 0x0256CE00)
CL_STUB(stub_024FD7F4, 0x38600001, 0x024FD7F8)
CL_STUB(stub_0207F604, 0x38600001, 0x0207F608)
CL_STUB(stub_02456F48, 0x38000001, 0x02456F4C)

// ChunkDisplay: the patched "li r4,0" feeds a bctrl whose CTR was set earlier
// (from r12), so FunctionPatcher's jump can't sit there. The hook sits on the
// bctrl instead: set r4 = 1, restore CTR from r12, make the call, jump back.
extern "C" void stub_chunkDisplay();
asm(".section .text.stub_chunkDisplay,\"ax\"\n.global stub_chunkDisplay\n.align 2\nstub_chunkDisplay:\n"
    "li 4, 1\n"
    "mtctr 12\n"
    "bctrl\n"
    "lis 11, 0x02FF819C@h\n"
    "ori 11, 11, 0x02FF819C@l\n"
    "mtctr 11\nbctr\n.previous\n");

// AirJump: cr0 is set right before the patched "li r4,0" and tested after it,
// so the hook sits on the instruction that sets cr0 (clrlwi.) and the stub
// replays the three instructions with r4 = 1, then jumps to 0x0232F3A8.
extern "C" void stub_airJump();
asm(".section .text.stub_airJump,\"ax\"\n.global stub_airJump\n.align 2\nstub_airJump:\n"
    "clrlwi. 9, 9, 24\n"
    "li 4, 1\n"
    "stb 9, 0x15e(28)\n"
    "lis 11, 0x0232F3A8@h\n"
    "ori 11, 11, 0x0232F3A8@l\n"
    "mtctr 11\nbctr\n.previous\n");

#define CL_PATCH_MODULE(Type, var, name, cat, desc, host, ...)                                      \
    inline const CodePatch Type##_patches[] = {__VA_ARGS__};                                          \
    struct Type : PatchModule {                                                                       \
        Type() : PatchModule(name, cat, desc, Type##_patches,                                         \
                             (int) (sizeof(Type##_patches) / sizeof(Type##_patches[0])), host) {}     \
    };                                                                                                \
    inline Type var;

// --------------------------------------------------------------- Misc (debug)
CL_PATCH_MODULE(UnlockDLC, g_unlockDlc, "UnlockDLC", CAT_MISC,
                "Every DLC pack and DLC minigame counts as free.", false,
                {0x02AE8B30, 0x7FE3FB78, stub_02AE8B30},
                {0x02AEF828, 0x7FE3FB78, stub_02AEF828})
// ItemInfo is a hook (hooks.h): it passes "advanced" to
// ItemInstance::getTooltipLines only. The code list's version turned on 4J's
// global Art Tools switch, which other code checks every frame, and crashed.
struct ItemInfo : Module {
    ItemInfo() : Module("ItemInfo", CAT_MISC, "Advanced tooltips: item ID, durability and more.") {}
};
inline ItemInfo g_itemInfo;

// Craft3x3: opening the inventory's 2x2 crafting opens the 3x3 crafting menu
// instead (CMinecraftApp::LoadCrafting2x2Menu -> LoadCrafting3x3Menu), like
// the code list's "enhanced 3x3 craft". Hook in hooks.h. Experimental.
struct Craft3x3 : Module {
    Craft3x3() : Module("Craft3x3", CAT_PLAYER, "Inventory crafting opens a full 3x3 grid. Experimental: report if it crashes.") {}
};
inline Craft3x3 g_craft3x3;

// (The code list's "debug display" tooltip patch is left out: it forced the
// advanced-tooltip branches while the game's own flag stayed off and crashed.
// ItemInfo sets that flag properly.)
CL_PATCH_MODULE(ChunkDisplay, g_chunkDisplay, "ChunkDisplay", CAT_MISC,
                "Turns on the block renderer's chunk debug view.", false,
                {0x02FF8198, 0x4E800421, stub_chunkDisplay})

// ---------------------------------------------------------------- Render
CL_PATCH_MODULE(Nametags, g_nametags, "Nametags", CAT_RENDER,
                "Always show name tags (Minecraft::renderDebug).", false,
                {0x031B2B4C, 0x5403063E, stub_031B2B4C})
CL_PATCH_MODULE(ShowBarriers, g_showBarriers, "ShowBarriers", CAT_RENDER,
                "Barrier blocks are always visible.", false,
                {0x0205C430, 0x3860FFFF, stub_0205C430})
CL_PATCH_MODULE(NoHand, g_noHand, "NoHand", CAT_RENDER,
                "Hides your hand (the game's cutscene mode).", false,
                {0x031AE8B4, 0x38600000, stub_031AE8B4})
// (RedFog from the code list is left out: it patched the shared "return
// false" of BossHealthOverlay::shouldDarkenScreen, so the screen darkening ran
// with no boss present and crashed.)

// ------------------------------------------------------- Movement / World
CL_PATCH_MODULE(WaterWalk, g_waterWalk, "LiquidTarget", CAT_WORLD,
                "Liquids can be targeted like blocks: walk on water, place on it, break it.", false,
                {0x025A9850, 0x57C3063E, stub_025A9850})
CL_PATCH_MODULE(LavaWalk, g_lavaWalk, "LavaWalk", CAT_MOVEMENT,
                "Lava doesn't count as lava for you: no lava slowdown or damage.", false,
                {0x0255F788, 0x3B200001, stub_0255F788})
CL_PATCH_MODULE(AirJump, g_airJump, "AirJump", CAT_MOVEMENT,
                "Jump in mid-air.", false,
                {0x0232F39C, 0x5529063F, stub_airJump})
CL_PATCH_MODULE(NoMobCap, g_noMobCap, "NoMobCap", CAT_WORLD,
                "Removes the mob limit (Level::canCreateMore). Your own world.", true,
                {0x0256CDFC, 0x5523063E, stub_0256CDFC})
CL_PATCH_MODULE(OffhandAnything, g_offhandAny, "OffhandAnything", CAT_PLAYER,
                "Any item fits in the offhand slot.", false,
                {0x024FD7F4, 0x38600000, stub_024FD7F4})
CL_PATCH_MODULE(ArmorAnything, g_armorAny, "ArmorAnything", CAT_PLAYER,
                "Any item fits in the armor slots (blocks on your head).", false,
                {0x0207F604, 0x7FC3F378, stub_0207F604})
CL_PATCH_MODULE(CreativeAnywhere, g_creativeAny, "CreativeAnywhere", CAT_PLAYER,
                "GameType::isCreative is always true: creative inventory in adventure/survival.", false,
                {0x02456F48, 0x38000000, stub_02456F48})
// Stack64 is a hook (hooks.h), not a patch: the code list forced every copy
// to 64, including copies of the empty stack, which crashed.
struct Stack64 : Module {
    Stack64() : Module("Stack64", CAT_PLAYER, "Copied item stacks become 64 (empty stacks stay empty).") {}
};
inline Stack64 g_stack64;

inline PatchModule* const PATCH_MODULES[] = {&g_unlockDlc, &g_chunkDisplay, &g_nametags,
                                             &g_showBarriers, &g_noHand,        &g_waterWalk,    &g_lavaWalk,
                                             &g_airJump,   &g_noMobCap,   &g_offhandAny,    &g_armorAny,     &g_creativeAny};

inline void syncPatchesB1(); // batch 1 modules (patches_b1.h)

inline void syncPatches() {
    for (PatchModule* p : PATCH_MODULES) p->sync();
    syncPatchesB1();
}


// ---------------------------------------------------------- MenuTint
// The game's UI tint (four floats in .data, RPX 0x104C6C68) and the hotbar
// colour index (RPX 0x104CD77C). Plain data, written every tick while on.
inline const char* const TINTS[]   = {"White", "Black", "Red", "Green", "Blue", "Purple", "Yellow", "Accent"};
inline const char* const HOTBARS[] = {"Default", "Red", "Green", "Yellow", "Blue", "Rainbow"};

struct MenuTint : Module {
    EnumSetting color{this, "Color", 2, TINTS, 8};
    IntSetting  alpha{this, "Opacity", 100, 10, 100, 10, "%"};
    EnumSetting hotbar{this, "Hotbar", 0, HOTBARS, 6};
    MenuTint() : Module("MenuTint", CAT_RENDER, "Tints the game's menus and hotbar.") {}

    static float* tint() { return (float*) DPTR(0x104C6C68); }
    static int*   hotbarIdx() { return (int*) DPTR(0x104CD77C); }

    void onPostTick(mc::LocalPlayer*) override {
        static const float cols[7][3] = {{1, 1, 1}, {0.25f, 0.25f, 0.25f}, {1, 0.35f, 0.35f}, {0.4f, 1, 0.4f},
                                         {0.4f, 0.55f, 1}, {0.8f, 0.45f, 1}, {1, 1, 0.4f}};
        float* t = tint();
        if (color == 7) {
            uint32_t a = accentRGB();
            t[0] = ((a >> 16) & 0xFF) / 255.0f;
            t[1] = ((a >> 8) & 0xFF) / 255.0f;
            t[2] = (a & 0xFF) / 255.0f;
        } else {
            for (int i = 0; i < 3; i++) t[i] = cols[clampi(color, 0, 6)][i];
        }
        t[3] = alpha / 100.0f;
        static const int hb[] = {0xF, 9, 10, 11, 12};
        if (hotbar == 5) *hotbarIdx() = 8 + (int) ((nowMs() / 250) % 8);
        else *hotbarIdx() = hb[clampi(hotbar, 0, 4)];
    }
    void onDisable(mc::LocalPlayer*) override {
        float* t = tint();
        t[0] = t[1] = t[2] = t[3] = 1.0f;
        *hotbarIdx() = 0xF;
    }
};
inline MenuTint g_menuTint;

} // namespace mods
} // namespace cl
