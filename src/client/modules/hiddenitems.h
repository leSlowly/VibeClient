#pragma once

// ---------------------------------------------------------------------------
// HiddenItems: the extra creative-menu entries from the Cemu "Debug Client",
// rebuilt. Blocks and items that exist in the game but have no creative slot
// are added right after the Monster Spawner, using the game's own
// MenuBuilder::ITEM_BLOCKSTATE / MenuBuilder::ADD (same IDs as that client).
//
// The creative lists are built once at boot (UIScene_CreativeMenu::staticCtor,
// called from Minecraft::main), so the hook goes in at application start and
// a change only applies after restarting the game.
// ---------------------------------------------------------------------------

namespace cl {
namespace mods {

constexpr uint32_t ADDR_MENU_ITEM_BLOCKSTATE = 0x02ECCD20; // MenuBuilder::ITEM_BLOCKSTATE(BlockState const*)
constexpr uint32_t ADDR_MENU_ADD             = 0x02F0F424; // MenuBuilder::ADD(not_null_ptr<ItemInstance> const&)
constexpr uint32_t ADDR_ITEMINSTANCE_CT      = 0x024862D0; // ItemInstance(Item*, int count, int aux)

// Block IDs added after the spawner (the Debug Client's list, plus end
// gateway and the repeating / chain command blocks; IDs checked in
// Block::staticCtor): barrier, fire, end portal, end gateway, nether portal,
// command block, repeating command block, chain command block, purpur double
// slab, 272 (4J ID), structure block, structure void
inline const int HIDDEN_BLOCKS[] = {166, 51, 119, 209, 90, 137, 210, 211, 204, 272, 255, 217};
inline const int HIDDEN_ITEMS[]  = {2255}; // debug_fourj_item (4J's debug item)
constexpr int    SPAWNER_ID      = 52;

struct HiddenItems : Module {
    HiddenItems()
        : Module("HiddenItems", CAT_MISC,
                 "Adds hidden blocks (barrier, portals, command and structure blocks...) and 4J's debug item to the "
                 "creative menu after the spawner. Restart the game after changing.") {}
};

inline HiddenItems g_hiddenItems;

bool creativeKitsWanted();
void addCreativeKits(void* builder);

// Called from the ITEM_BLOCKSTATE hook (boot, main thread). `add` is the
// game's original ITEM_BLOCKSTATE. Only game functions and the stack are
// used here: the game is still starting.
inline void addHiddenAfter(void* builder, uint32_t state, void (*addState)(void*, uint32_t)) {
    mc::Block* spawner = mc::Block::byId(SPAWNER_ID);
    if (!valid(spawner) || state != spawner->defaultBlockState()) return;
    traceWrite("HiddenItems: spawner found");
    if (!g_hiddenItems.enabled) {
        if (creativeKitsWanted()) addCreativeKits(builder);
        return;
    }

    for (int id : HIDDEN_BLOCKS) {
        mc::Block* b = mc::Block::byId(id);
        if (!valid(b)) continue;
        uint32_t st = b->defaultBlockState();
        if (valid((void*) st)) addState(builder, st);
    }
    for (int id : HIDDEN_ITEMS) {
        mc::Item* it = mc::Item::byId(id);
        if (!valid(it)) continue;
        // ItemInstance on the stack; ADD keeps its own copy (copy_not_shared)
        alignas(8) uint8_t inst[0x80];
        memset(inst, 0, sizeof(inst));
        code::Func<void*, ADDR_ITEMINSTANCE_CT, void*, mc::Item*, int, int>()(inst, it, 1, 0);
        SharedPtrRaw ref = {(mc::Entity*) inst, 0}; // not_null_ptr layout: {ptr, count}
        code::Func<void, ADDR_MENU_ADD, void*, SharedPtrRaw*>()(builder, &ref);
    }
    if (creativeKitsWanted()) addCreativeKits(builder);
    traceWrite("HiddenItems: done");
}

} // namespace mods
} // namespace cl
