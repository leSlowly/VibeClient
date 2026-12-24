#pragma once

// ---------------------------------------------------------------------------
// Code batch 1 (code lists from leSlowly's collection: Marioiscool246's crash
// fixes, the Inupong Discord codes and others). Every site is checked against
// the RPX: original instruction, and that r11 / CTR / cr0 (used by the jump
// back) are free afterwards. Where the game still needs CTR, the stub puts
// it back and returns through LR instead (VJMPLR).
// ---------------------------------------------------------------------------

namespace cl {
namespace mods {

// ===================================================================== stubs

// --- AntiCrash (Marioiscool246 and others)
// FishFoodItem::Type::getById: invalid fish IDs became null and crashed the
// caller. Map anything above 3 to 0 (cod) instead.
CL_ASM(stub_ac_fish,
       "cmplwi 0, 3\n ble 1f\n li 0, 0\n1:\n VJMP 0x0237692C\n")
// SkullBlockRenderer::renderSkull: skull type above 5 -> 0.
CL_ASM(stub_ac_skull,
       "fmr 31, 4\n cmplwi 5, 5\n ble 1f\n li 5, 0\n1:\n VJMP 0x0334DD1C\n")
// DoorBlock::neighborChanged: null block state from a piston -> leave.
CL_ASM(stub_ac_piston,
       "cmpwi 3, 0\n beq 1f\n lwz 5, 4(3)\n VJMP 0x022B4E04\n1:\n VJMP 0x022B50C4\n")
// Level::refreshFromLevelGen: null level generator -> skip the call.
CL_ASM(stub_ac_levelgen,
       "cmpwi 3, 0\n beq 1f\n lwz 12, 0(3)\n VJMP 0x0256CB60\n1:\n VJMP 0x0256CB80\n")
// BaseMobSpawner::tick: a spawner with no entity hit an assert (= crash on
// hardware). Leave through the function's own epilogue instead.
CL_ASM(stub_ac_spawner,
       "lwz 6, 0x18(1)\n cmpwi 6, 0\n beq 1f\n VJMP 0x0206A380\n1:\n VJMP 0x0206A518\n")
// GameMode::handleCraftItem: recipe index out of range for its group ->
// harmless recipe 7 of group 0 (Marioiscool246's ranges).
CL_ASM(stub_ac_craft,
       "mr 4, 6\n"
       " cmpwi 4, 0\n bne 2f\n cmplwi 31, 7\n blt 9f\n cmplwi 31, 500\n bgt 9f\n b 8f\n"
       "2:\n cmpwi 4, 1\n bne 3f\n cmplwi 31, 639\n bgt 9f\n b 8f\n"
       "3:\n cmpwi 4, 2\n bne 4f\n cmplwi 31, 3\n bgt 9f\n b 8f\n"
       "4:\n cmplwi 4, 3\n bgt 9f\n cmplwi 31, 36\n ble 8f\n"
       "9:\n li 31, 7\n li 4, 0\n"
       "8:\n VJMP 0x0314643C\n")
// std::vector<Slot*>::at: out-of-range slot index from a packet -> last slot
// instead of throwing (= crash). Empty vector keeps the original path.
CL_ASM(stub_ac_slot,
       "cmpwi 7, 0\n beq 1f\n cmpwi 0, 0\n beq 1f\n mr 27, 0\n addi 29, 27, -1\n VJMP 0x02032F80\n"
       "1:\n li 11, 15\n VJMP12 0x02032E5C\n")
// CMinecraftApp::HandleXuiActions: the action used for the forced-disconnect
// exploit goes to the no-op case.
CL_ASM(stub_ac_disconnect, "VJMP 0x02F36BC0\n")
// Custom skin / texture packets: ignore them (others' custom skins won't load).
CL_ASM(stub_blr, "blr\n")

// --- simple gameplay patches
CL_STUB(stub_sleep1, 0x38600001, 0x02055998)          // BedBlock::use: dimension check -> ok
CL_ASM(stub_sleep2, "VJMP 0x02055C7C\n")               // BedBlock::use: skip "bed explodes"
CL_STUB(stub_sleep3, 0x39200001, 0x02720C38)          // Player::startSleepInBed
CL_STUB(stub_repair, 0x38600004, 0x0249687C)          // ItemInstance::getBaseRepairCost = 4
CL_STUB(stub_invis1, 0x38600000, 0x0330E65C)          // PlayerRenderer::render
CL_STUB(stub_invis2, 0x38600000, 0x03310F5C)          // PlayerRenderer::renderShadow
CL_STUB(stub_invis3, 0x38600000, 0x0259ECBC)          // LevelChunk::getEntitiesOfClass
CL_ASM(stub_ret0, "li 3, 0\n blr\n")                   // function entry: return 0
CL_ASM(stub_breath,                                    // LivingEntity::baseTick: air check inverted
       "cmpwi 27, 0\n li 27, 1\n beq 1f\n VJMP 0x02570958\n1:\n VJMP 0x02570978\n")
CL_STUB(stub_blockhit, 0x38600000, 0x0319B164)        // LocalPlayer::handleMouseClick: blocking check
CL_ASM(stub_hostleave, "VJMP 0x02F7B0E4\n")            // UIScene_PauseMenu::tick
CL_STUB(stub_midgame1, 0x83FF4D20, 0x02C9A968)        // MasterGameMode::InitialGameType
CL_STUB(stub_midgame2, 0x83FF4D20, 0x02C9A994)
CL_STUB(stub_mg_useblock, 0x38600001, 0x02C57E98)     // MiniGameDef::MayUseBlock
CL_STUB(stub_mg_use, 0x38600001, 0x02C57E38)          // MiniGameDef::MayUse
CL_STUB(stub_mg_craft, 0x38600001, 0x02C5CC88)        // MiniGameDef::CanCraft
CL_STUB(stub_mg_place, 0x38600001, 0x02C57D78)        // MiniGameDef::MayPlace
CL_STUB(stub_mg_destroy, 0x38600001, 0x02C57DD8)      // MiniGameDef::MayDestroy
CL_STUB(stub_mg_portals, 0x38600000, 0x02C5EEDC)      // MiniGameDef::ArePortalsDisabled
CL_STUB(stub_tnt, 0x38600001, 0x029B5974)             // TntBlock::setPlacedBy: lit on place
CL_STUB(stub_names_srv, 0x280900C8, 0x032EF690)       // server: anvil name limit 30 -> 200
CL_STUB(stub_sign_load, 0x28070078, 0x02913D94)       // SignBlockEntity::load: 15 -> 120

// Sites between "mtctr" and "bctrl": restore CTR from its source, return via LR.
// UIScene_AnvilMenu::handleEditNamePressed: keyboard limit 30 -> 200
CL_ASM(stub_names_ui,
       "mtctr 6\n lis 8, 0x2e5\n lwz 6, 0xa4(30)\n mr 4, 29\n addi 8, 8, -0x746c\n li 7, 200\n"
       " VJMPLR 0x02E48F8C\n")
// UIScene_SignEntryMenu::handlePress: line limit 15 -> 120, keyboard mode 3 -> 2 (allows §)
CL_ASM(stub_sign_ui,
       "mtctr 8\n lis 8, 0x2f8\n mr 9, 30\n mr 3, 31\n addi 8, 8, 0x7f6c\n li 7, 120\n mr 4, 29\n li 10, 2\n"
       " VJMPLR 0x02F88114\n")
// ServerGamePacketListenerImpl::handleSignUpdate: 15 -> 120 (two lines)
CL_ASM(stub_sign_srv1, "li 6, 120\n mtctr 12\n VJMPLR 0x032EDC24\n")
CL_ASM(stub_sign_srv2, "li 6, 120\n mtctr 12\n VJMPLR 0x032EDD1C\n")
// UIScene_HUD::ShowArmorBar(true)
CL_ASM(stub_armorbar, "mr 4, 31\n mtctr 12\n VJMPLR 0x02E9B1B4\n")
// SplashPotionItem::use: don't take 2 from a stack
CL_ASM(stub_potfix, "li 4, 0\n mtctr 12\n VJMPLR 0x02912940\n")
// nn::swkbd::InputFormArg ctor: copy & paste allowed (+0x1E = 1)
CL_ASM(stub_kbd_ctor, "li 11, 1\n stb 11, 0x1e(3)\n VJMP 0x0340A78C\n")
// nn::swkbd::AppearArg::setInputForm: keep that flag
CL_ASM(stub_kbd_form, "VJMP12 0x0340A96C\n")
// AntiTexture (code list "Anti Texturenpaket"): the DLC-map texture-pack load
// branch is forced to its epilogue, so the custom pack never loads and the
// default pack stays - exactly like the free maps. Target 0x03398370 is a
// clean r29/r30/r31/LR epilogue (no r11/CTR), so VJMP is safe there.
CL_ASM(stub_antitex, "VJMP 0x03398370\n")
CL_STUB(stub_betterskin, 0x38600001, 0x031B9034)      // skin render: force the second layer on
// Ported from AGME01 anti-crash caves (branch targets decoded from the Gecko):
// a "ready"/"vote" packet received outside a minigame takes the safe path.
CL_ASM(stub_noready,
       "cmpwi 28, 0\n bne 1f\n VJMP 0x032F9904\n1:\n lwz 12, 0(30)\n VJMP 0x032F98E8\n")
CL_ASM(stub_novote,
       "cmpwi 25, 0\n li 3, 0\n ble 1f\n lwz 3, 0xC0(25)\n VJMP 0x032F95FC\n1:\n VJMP 0x032F9848\n")
// Minigame anti-grief: non-moderators can't pull creative items / craft in
// minigames. Verbatim ports of the AGME01 caves (calls Player::isModerator
// 0x0272B714 and the check at 0x0318D024; branch targets decoded from the Gecko).
CL_ASM(stub_mg_nocreative,
       "lis 12,0x0272\n ori 12,12,0xB714\n mtctr 12\n mr 3,30\n bctrl\n"
       "cmpwi 3,0\n beq 1f\n lis 12,0x0314\n VJMP 0x032EC1DC\n"
       "1:\n lis 12,0x0318\n ori 12,12,0xD024\n mtctr 12\n li 3,0xF\n li 4,1\n bctrl\n"
       "cmpwi 3,0\n bne 2f\n lis 12,0x0314\n VJMP 0x032EC1DC\n"
       "2:\n VJMP 0x032ED5A4\n")
CL_ASM(stub_mg_nocraft,
       "lwz 3,0x6C(30)\n lis 12,0x0272\n ori 12,12,0xB714\n mtctr 12\n bctrl\n"
       "cmpwi 3,0\n beq 1f\n lwz 12,0(25)\n VJMP 0x032F20C8\n"
       "1:\n lis 12,0x0318\n ori 12,12,0xD024\n mtctr 12\n li 3,0xF\n li 4,1\n bctrl\n"
       "cmpwi 3,0\n bne 2f\n lwz 12,0(25)\n VJMP 0x032F20C8\n"
       "2:\n VJMP 0x032F2E80\n")

// ================================================================== modules

#define CL_PATCHES(var, ...) inline const CodePatch var[] = {__VA_ARGS__};
#define CL_COUNT(a) ((int) (sizeof(a) / sizeof(a[0])))

CL_PATCHES(P_SLEEP, {0x02055994, 0x4E800421, stub_sleep1}, {0x020559C4, 0x408202B8, stub_sleep2},
           {0x02720C34, 0x893F0168, stub_sleep3})
CL_PATCHES(P_REPAIR, {0x02496878, 0x7FE3FB78, stub_repair})
CL_PATCHES(P_NAMES, {0x02E48F74, 0x7CC903A6, stub_names_ui}, {0x032EF68C, 0x2809001E, stub_names_srv})
CL_PATCHES(P_SIGNS, {0x02F880F4, 0x7D0903A6, stub_sign_ui}, {0x032EDC20, 0x38C0000F, stub_sign_srv1},
           {0x032EDD18, 0x38C0000F, stub_sign_srv2}, {0x02913D90, 0x2807000F, stub_sign_load})
CL_PATCHES(P_INVIS, {0x0330E658, 0x4E800421, stub_invis1}, {0x03310F58, 0x4E800421, stub_invis2},
           {0x0259ECB8, 0x4E800421, stub_invis3})
CL_PATCHES(P_WATER, {0x0229E8F4, 0x88630010, stub_ret0})
CL_PATCHES(P_BREATH, {0x0257094C, 0x2C1B0000, stub_breath})
CL_PATCHES(P_NOWEB, {0x02724BEC, 0x8803070D, stub_blr})
CL_PATCHES(P_ARMORBAR, {0x02E9B1B0, 0x7FC4F378, stub_armorbar})
CL_PATCHES(P_BLOCKHIT, {0x0319B160, 0x4E800421, stub_blockhit})
CL_PATCHES(P_PASTE, {0x0340A788, 0x9803001E, stub_kbd_ctor}, {0x0340A968, 0x998300DE, stub_kbd_form})
CL_PATCHES(P_UNCENSOR, {0x02346D34, 0x7C0802A6, stub_ret0}, {0x0248E580, 0x9421FFC0, stub_ret0},
           {0x028B1BD0, 0x88630028, stub_ret0}, {0x0291370C, 0x8863004B, stub_ret0},
           {0x029136F4, 0x8863004A, stub_ret0}, {0x0216BA18, 0x7C0802A6, stub_ret0})
CL_PATCHES(P_POTFIX, {0x0291293C, 0x38800001, stub_potfix})
CL_PATCHES(P_HOSTLEAVE, {0x02F7AFE4, 0x41820100, stub_hostleave})
// Relocated data reference (lwz r31, GameType::SPECTATOR): on hardware the
// offset is the RPX one + 0x2200, so the original is checked as 0x...4D30.
CL_PATCHES(P_MIDGAME, {0x02C9A964, 0x83FF4D30, stub_midgame1}, {0x02C9A990, 0x83FF4D30, stub_midgame2})
CL_PATCHES(P_MGBUILD, {0x02C57E94, 0x57E3063E, stub_mg_useblock}, {0x02C57E34, 0x57E3063E, stub_mg_use},
           {0x02C5CC84, 0x88630128, stub_mg_craft}, {0x02C57D74, 0x57E3063E, stub_mg_place},
           {0x02C57DD4, 0x57E3063E, stub_mg_destroy}, {0x02C5EED8, 0x38600001, stub_mg_portals})
CL_PATCHES(P_TNT, {0x029B5970, 0x4E800421, stub_tnt})
CL_PATCHES(P_ANTITEX, {0x033982B4, 0x41820080, stub_antitex})
CL_PATCHES(P_BETTERSKIN, {0x031B9030, 0x4E800421, stub_betterskin})
CL_PATCHES(P_NOREADY, {0x032F98E4, 0x819E0000, stub_noready})
CL_PATCHES(P_NOVOTE, {0x032F95F8, 0x807900C0, stub_novote})
CL_PATCHES(P_MG_NOCREATIVE, {0x032EC1D8, 0x3D800314, stub_mg_nocreative})
CL_PATCHES(P_MG_NOCRAFT, {0x032F20C4, 0x81790000, stub_mg_nocraft})

// AntiCrash groups
CL_PATCHES(P_AC_FISH, {0x02376924, 0x28000004, stub_ac_fish})
CL_PATCHES(P_AC_SKULL, {0x0334DD18, 0xFFE02090, stub_ac_skull})
CL_PATCHES(P_AC_PISTON, {0x022B4E00, 0x80A30004, stub_ac_piston})
CL_PATCHES(P_AC_LEVELGEN, {0x0256CB5C, 0x81830000, stub_ac_levelgen})
CL_PATCHES(P_AC_SPAWNER, {0x0206A37C, 0x80C10018, stub_ac_spawner})
CL_PATCHES(P_AC_CRAFT, {0x03146438, 0x7CC43378, stub_ac_craft})
CL_PATCHES(P_AC_SLOT, {0x02032E58, 0x3960000F, stub_ac_slot})
CL_PATCHES(P_AC_DISCONNECT, {0x02F322B8, 0x480037A0, stub_ac_disconnect})
CL_PATCHES(P_AC_SKINS, {0x029A1F30, 0x7C0802A6, stub_blr}, {0x029A263C, 0x7C0802A6, stub_blr},
           {0x0299FC24, 0x7C0802A6, stub_blr}, {0x029A127C, 0x7C0802A6, stub_blr})

#define CL_PMOD(Type, var, nm, cat, desc, host, patches)                                    \
    struct Type : PatchModule {                                                             \
        Type() : PatchModule(nm, cat, desc, patches, CL_COUNT(patches), host) {}            \
    };                                                                                      \
    inline Type var;

CL_PMOD(SleepAnywhere, g_sleepAny, "SleepAnywhere", CAT_WORLD,
        "Beds work in the Nether and End (no explosion). Host.", true, P_SLEEP)
CL_PMOD(NoTooExpensive, g_noTooExpensive, "NoTooExpensive", CAT_PLAYER,
        "Anvil repair cost stays low: never \"Too Expensive\". Host.", true, P_REPAIR)
CL_PMOD(LongNames, g_longNames, "LongNames", CAT_MISC,
        "Anvil names up to 200 characters (host must have it too).", false, P_NAMES)
CL_PMOD(BetterSigns, g_betterSigns, "BetterSigns", CAT_MISC,
        "Sign lines up to 120 characters and the § key for colour codes (host must have it too).", false,
        P_SIGNS)
CL_PMOD(SeeInvisible, g_seeInvisible, "SeeInvisible", CAT_RENDER,
        "Invisible players are drawn anyway.", false, P_INVIS)
CL_PMOD(NetherWater, g_netherWater, "NetherWater", CAT_WORLD,
        "Water can be placed in the Nether. Host.", true, P_WATER)
CL_PMOD(WaterBreathing, g_waterBreathing, "WaterBreathing", CAT_PLAYER,
        "No drowning: you keep your air underwater. Host.", true, P_BREATH)
CL_PMOD(NoWeb, g_noWeb, "NoWeb", CAT_MOVEMENT, "Cobwebs don't slow you down.", false, P_NOWEB)
CL_PMOD(ArmorBar, g_armorBar, "ArmorBar", CAT_RENDER, "Always show the armour bar (also in minigames).", false,
        P_ARMORBAR)
CL_PMOD(BlockHit, g_blockHit, "BlockHit", CAT_COMBAT, "Hit while blocking with a shield.", false, P_BLOCKHIT)
CL_PMOD(KeyboardPaste, g_keyboardPaste, "KeyboardPaste", CAT_MISC,
        "Copy and paste work in the on-screen keyboard.", false, P_PASTE)
CL_PMOD(Uncensor, g_uncensor, "Uncensor", CAT_CHAT,
        "Show signs, names and items from restricted accounts uncensored.", false, P_UNCENSOR)
CL_PMOD(SplashFix, g_splashFix, "SplashFix", CAT_COMBAT,
        "Throwing a splash potion takes one from the stack, not two. Host.", true, P_POTFIX)
CL_PMOD(HostLeave, g_hostLeave, "HostLeave", CAT_MISC, "Leave public minigames as the host.", false,
        P_HOSTLEAVE)
CL_PMOD(JoinMidGame, g_joinMidGame, "JoinMidGame", CAT_MISC,
        "Players can join your minigame while it's running. Host.", true, P_MIDGAME)
CL_PMOD(MinigameBuild, g_minigameBuild, "MinigameBuild", CAT_WORLD,
        "Use, place, break and craft in minigames; portals work.", false, P_MGBUILD)
CL_PMOD(InstantTNT, g_instantTnt, "InstantTNT", CAT_WORLD, "TNT is lit as soon as it's placed. Host.", true,
        P_TNT)
CL_PMOD(AntiTexture, g_antiTexture, "AntiTexture", CAT_RENDER,
        "Forces the default texture pack on DLC battle maps - ignores their custom pack, like the free maps.",
        false, P_ANTITEX)
CL_PMOD(BetterSkin, g_betterSkin, "BetterSkin", CAT_RENDER,
        "Renders player skins fully, including the outer (hat/jacket) layer.", false, P_BETTERSKIN)
CL_PMOD(NoReadyCrash, g_noReadyCrash, "NoReadyCrash", CAT_MISC,
        "Blocks the crash from a 'ready' packet sent outside a minigame.", false, P_NOREADY)
CL_PMOD(NoVoteCrash, g_noVoteCrash, "NoVoteCrash", CAT_MISC,
        "Blocks the crash from a vote packet sent outside a minigame.", false, P_NOVOTE)
CL_PMOD(BlockMGCreative, g_blockMgCreative, "BlockMGCreative", CAT_MISC,
        "Non-moderators can't pull items from the creative menu in minigames. Host.", true, P_MG_NOCREATIVE)
CL_PMOD(BlockMGCraft, g_blockMgCraft, "BlockMGCraft", CAT_MISC,
        "Non-moderators can't craft in minigames. Host.", true, P_MG_NOCRAFT)

// AntiCrash: one module, each fix its own setting (all on by default except
// Skins, which also hides other players' custom skins).
struct AntiCrash : Module {
    BoolSetting fish{this, "Fish", true};
    BoolSetting skull{this, "Skull", true};
    BoolSetting piston{this, "Piston Door", true};
    BoolSetting levelgen{this, "Level Gen", true};
    BoolSetting spawner{this, "Spawner", true};
    BoolSetting craft{this, "Craft", true};
    BoolSetting slot{this, "Inventory Slot", true};
    BoolSetting disconnect{this, "Forced Disconnect", true};
    BoolSetting dispenser{this, "Dispenser", true}; // hook-based (hooks.h), from OpenDiamond
    BoolSetting arrow{this, "Arrow", true};         // hook-based (hooks.h), from OpenDiamond
    BoolSetting golem{this, "Golem", true};         // hook-based (hooks.h), from OpenDiamond
    BoolSetting skins{this, "Block Custom Skins", false};
    PatchGroup  gFish{P_AC_FISH, CL_COUNT(P_AC_FISH)};
    PatchGroup  gSkull{P_AC_SKULL, CL_COUNT(P_AC_SKULL)};
    PatchGroup  gPiston{P_AC_PISTON, CL_COUNT(P_AC_PISTON)};
    PatchGroup  gLevelgen{P_AC_LEVELGEN, CL_COUNT(P_AC_LEVELGEN)};
    PatchGroup  gSpawner{P_AC_SPAWNER, CL_COUNT(P_AC_SPAWNER)};
    PatchGroup  gCraft{P_AC_CRAFT, CL_COUNT(P_AC_CRAFT)};
    PatchGroup  gSlot{P_AC_SLOT, CL_COUNT(P_AC_SLOT)};
    PatchGroup  gDisconnect{P_AC_DISCONNECT, CL_COUNT(P_AC_DISCONNECT)};
    PatchGroup  gSkins{P_AC_SKINS, CL_COUNT(P_AC_SKINS)};

    AntiCrash()
        : Module("AntiCrash", CAT_CLIENT,
                 "Blocks known crash exploits: invalid fish, skulls, piston doors, spawners, crafts, slots.") {
        enabled = true;
    }

    void sync() {
        bool on = enabled;
        gFish.sync(on && fish.value, "AntiCrash Fish");
        gSkull.sync(on && skull.value, "AntiCrash Skull");
        gPiston.sync(on && piston.value, "AntiCrash Piston");
        gLevelgen.sync(on && levelgen.value, "AntiCrash LevelGen");
        gSpawner.sync(on && spawner.value, "AntiCrash Spawner");
        gCraft.sync(on && craft.value, "AntiCrash Craft");
        gSlot.sync(on && slot.value, "AntiCrash Slot");
        gDisconnect.sync(on && disconnect.value, "AntiCrash Disconnect");
        gSkins.sync(on && skins.value, "AntiCrash Skins");
    }
};
inline AntiCrash g_antiCrash;

// AntiTeleport: cancels a server teleport that would drop you outside the world
// - below it, above build height, past Radius on X/Z, or to an invalid (NaN)
// spot - the classic teleport-crash / fling-under-the-map grief. The bad target
// is replaced with your current position, so you simply don't move. Hook on
// ClientboundPlayerPositionPacket::handle (hooks.h). Ported from OpenDiamond
// (Katope). Radius 432 = the edge of an LCE Classic (864x864) world; raise it
// for larger worlds, and leave it off there unless you're being griefed.
struct AntiTeleport : Module {
    IntSetting radius{this, "Radius", 432, 128, 8000, 64, ""};
    AntiTeleport()
        : Module("AntiTeleport", CAT_MISC,
                 "Blocks teleport-crash grief: cancels a server teleport that flings you out of the world.") {}
    void info(char* out, int size) override { fmt(out, size, "%d", radius.value); }
};
inline AntiTeleport g_antiTeleport;

// HostOnlyKick: in your world, kick requests from moderators are ignored;
// only you can kick. Hook on ServerGamePacketListenerImpl::handleKickPlayer
// (hooks.h). Same idea as the code list's "Moderator can not ban", but it
// finds you by name instead of a fixed pointer chain.
struct HostOnlyKick : Module {
    HostOnlyKick() : Module("HostOnlyKick", CAT_MISC, "In your world only you can kick players, not moderators.", true) {}
};
inline HostOnlyKick g_hostOnlyKick;

// HomeButtonUnlock: the game calls OSEnableHomeButtonMenu(false) in online
// worlds to lock the HOME menu. Replaced in main.cpp to never disable while
// this is on. May cause a disconnect when you open the menu - that's expected.
struct HomeButtonUnlock : Module {
    HomeButtonUnlock()
        : Module("HomeButtonUnlock", CAT_MISC,
                 "Keeps the HOME button working in online worlds (opening it may disconnect you).", false) {}
};
inline HomeButtonUnlock g_homeButton;

// MicMute: skip nn::pia::chat::VoiceProtocol::Send (the outgoing mic audio) so
// nobody hears you, while the receive path is untouched - you still hear
// everyone. Hook in hooks.h.
struct MicMute : Module {
    MicMute() : Module("MicMute", CAT_MISC, "Mutes your microphone - you still hear everyone else.", false) {}
};
inline MicMute g_micMute;

inline PatchModule* const PATCH_MODULES_B1[] = {
    &g_sleepAny,  &g_noTooExpensive, &g_longNames,  &g_betterSigns, &g_seeInvisible, &g_netherWater,
    &g_waterBreathing, &g_noWeb,     &g_armorBar,   &g_blockHit,    &g_keyboardPaste, &g_uncensor,
    &g_splashFix,      &g_hostLeave,  &g_joinMidGame, &g_minigameBuild, &g_instantTnt};

inline void syncPatchesPvp(); // pvp.h

inline void syncPatchesB1() {
    for (PatchModule* p : PATCH_MODULES_B1) p->sync();
    syncPatchesPvp();
    g_antiCrash.sync();
}

} // namespace mods
} // namespace cl
