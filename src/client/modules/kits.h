#pragma once

// ---------------------------------------------------------------------------
// Kits: enchanted / named / unbreakable items and potions, made with the
// game's own functions and put into your inventory by the server (your own
// world). Replaces the code list's hand-written NBT "mod menus".
//
//   ItemInstance(Item*, int count, int aux)   0x024862D0 (this = null: allocates)
//   shared_ptr<ItemInstance>(ItemInstance*)   0x021A3448 (real control block)
//   ItemInstance::enchant(Enchantment*, int)  0x02496058
//   ItemInstance::setHoverName(wstring const&) 0x0248F904
//   ItemInstance::getTag()                    0x02488888
//   CompoundTag::putBoolean(wstring const&, bool) 0x0221B23C ("Unbreakable")
//   Potion::byName(wstring const&)            0x02766224
//   PotionUtils::setPotion(not_null_ptr<ItemInstance>, Potion*) 0x02769F18
//     (returns not_null_ptr<ItemInstance> through a hidden pointer in r3)
//   Inventory::add(not_null_ptr<ItemInstance> const&) 0x0249D300
//   Enchantment::byId(int)                    0x022C8F28
// ---------------------------------------------------------------------------

namespace cl {
namespace mods {

namespace kit {

struct Ench {
    int id;
    int vanillaMax;
};

// LCE item attribute modifier (NBT "AttributeModifiers": ID, Slot, UUID,
// Amount, Operation; read by ItemInstance::getAttributeModifiers and
// SharedMonsterAttributes::loadAttributeModifier). Attribute IDs from
// SharedMonsterAttributes' static init: 0 max health, 2 knockback resistance,
// 3 movement speed, 4 attack damage, 7 attack speed, 8 armor, 9 toughness.
struct Attr {
    int         id;
    double      amount;
    int         op;   // 0 add, 1 multiply base, 2 multiply
    const char* slot; // mainhand, feet, legs, chest, head
};

struct Piece {
    int         item;
    const char* name;      // custom name, nullptr = none
    const Ench* ench;
    int         enchCount;
    const char* potion;    // potion name for potion items
    const char* entity = nullptr; // spawn egg entity
    const Attr* attrs  = nullptr;
    int         attrCount = 0;
};

// Java enchantment IDs (same in LCE)
constexpr Ench SWORD[]   = {{16, 5}, {19, 2}, {20, 2}, {21, 3}, {22, 3}, {34, 3}, {70, 1}};
constexpr Ench PICK[]    = {{32, 5}, {35, 3}, {34, 3}, {70, 1}};
constexpr Ench AXE[]     = {{32, 5}, {16, 5}, {34, 3}, {70, 1}};
constexpr Ench BOW[]     = {{48, 5}, {49, 2}, {50, 1}, {51, 1}, {34, 3}, {70, 1}};
constexpr Ench TRIDENT[] = {{65, 3}, {66, 5}, {68, 1}, {34, 3}, {70, 1}};
constexpr Ench ROD[]     = {{61, 3}, {62, 3}, {34, 3}, {70, 1}};
constexpr Ench HELMET[]  = {{0, 4}, {5, 3}, {6, 1}, {7, 3}, {34, 3}, {70, 1}};
constexpr Ench BODY[]    = {{0, 4}, {7, 3}, {34, 3}, {70, 1}};
constexpr Ench BOOTS[]   = {{0, 4}, {2, 4}, {8, 3}, {7, 3}, {34, 3}, {70, 1}};
constexpr Ench ELYTRA[]  = {{34, 3}, {70, 1}};

#define N(a) (int) (sizeof(a) / sizeof(a[0]))
constexpr Piece K_SWORD[]   = {{276, "God Sword", SWORD, N(SWORD), nullptr}};
constexpr Piece K_PICK[]    = {{278, "God Pickaxe", PICK, N(PICK), nullptr}};
constexpr Piece K_AXE[]     = {{279, "God Axe", AXE, N(AXE), nullptr}};
constexpr Piece K_BOW[]     = {{261, "God Bow", BOW, N(BOW), nullptr}, {262, nullptr, nullptr, 0, nullptr}};
constexpr Piece K_TRIDENT[] = {{454, "God Trident", TRIDENT, N(TRIDENT), nullptr}};
constexpr Piece K_ROD[]     = {{346, "God Rod", ROD, N(ROD), nullptr}};
constexpr Piece K_ARMOR[]   = {{310, "God Helmet", HELMET, N(HELMET), nullptr},
                               {311, "God Chestplate", BODY, N(BODY), nullptr},
                               {312, "God Leggings", BODY, N(BODY), nullptr},
                               {313, "God Boots", BOOTS, N(BOOTS), nullptr}};
constexpr Piece K_ELYTRA[]  = {{443, "God Elytra", ELYTRA, N(ELYTRA), nullptr}};
constexpr Piece K_POTIONS[] = {{438, nullptr, nullptr, 0, "strong_healing"},   {438, nullptr, nullptr, 0, "strong_regeneration"},
                               {438, nullptr, nullptr, 0, "strong_strength"},  {438, nullptr, nullptr, 0, "strong_swiftness"},
                               {373, nullptr, nullptr, 0, "long_fire_resistance"}, {373, nullptr, nullptr, 0, "long_night_vision"},
                               {373, nullptr, nullptr, 0, "long_water_breathing"}, {373, nullptr, nullptr, 0, "long_invisibility"}};

constexpr Attr A_TANK[]  = {{0, 40.0, 0, "chest"}, {8, 20.0, 0, "chest"}, {9, 10.0, 0, "chest"}, {2, 1.0, 0, "chest"}};
constexpr Attr A_SPEED[] = {{3, 0.6, 1, "feet"}, {8, 3.0, 0, "feet"}};
constexpr Attr A_GIANT[] = {{4, 1000.0, 0, "mainhand"}, {7, 100.0, 0, "mainhand"}};
constexpr Piece K_EGGS[]  = {{383, "Giant Egg", nullptr, 0, nullptr, "giant"},
                             {383, "Wither Egg", nullptr, 0, nullptr, "wither"},
                             {383, "Ender Dragon Egg", nullptr, 0, nullptr, "ender_dragon"},
                             {383, "Iron Golem Egg", nullptr, 0, nullptr, "villager_golem"},
                             {383, "Snow Golem Egg", nullptr, 0, nullptr, "snowman"},
                             {383, "Illusioner Egg", nullptr, 0, nullptr, "illusion_illager"}};
constexpr Piece K_TANK[]  = {{311, "Tank Chestplate", BODY, 4, nullptr, nullptr, A_TANK, 4}};
constexpr Piece K_SPEEDB[] = {{313, "Speed Boots", BOOTS, 6, nullptr, nullptr, A_SPEED, 2}};
constexpr Piece K_GIANTS[] = {{276, "Giant Slayer", SWORD, 7, nullptr, nullptr, A_GIANT, 2}};

struct Kit {
    const Piece* pieces;
    int          count;
};
constexpr Kit KITS[] = {{K_SWORD, N(K_SWORD)}, {K_PICK, N(K_PICK)},       {K_AXE, N(K_AXE)},
                        {K_BOW, N(K_BOW)},     {K_TRIDENT, N(K_TRIDENT)}, {K_ROD, N(K_ROD)},
                        {K_ARMOR, N(K_ARMOR)}, {K_ELYTRA, N(K_ELYTRA)},   {K_POTIONS, N(K_POTIONS)},
                        {K_EGGS, N(K_EGGS)},   {K_TANK, N(K_TANK)},       {K_SPEEDB, N(K_SPEEDB)},
                        {K_GIANTS, N(K_GIANTS)}};
constexpr int KIT_COUNT = (int) (sizeof(KITS) / sizeof(KITS[0]));
#undef N

inline const char* const KIT_NAMES[]   = {"God Sword", "God Pickaxe", "God Axe",    "God Bow",     "God Trident",
                                          "God Rod",   "God Armor",   "Elytra",     "Potions",     "Mob Eggs",
                                          "Tank Chestplate", "Speed Boots", "Giant Slayer"};
// creative-menu groups -> kits
enum { CG_WEAPONS, CG_TOOLS, CG_ARMOR, CG_POTIONS, CG_EGGS, CG_ATTRIBUTES, CG_COUNT };
inline const int KIT_GROUP[] = {CG_WEAPONS, CG_TOOLS, CG_WEAPONS, CG_WEAPONS, CG_WEAPONS, CG_TOOLS, CG_ARMOR,
                                CG_TOOLS,   CG_POTIONS, CG_EGGS, CG_ATTRIBUTES, CG_ATTRIBUTES, CG_ATTRIBUTES};
inline const char* const LEVEL_NAMES[] = {"Vanilla Max", "10", "50", "100", "255", "1000", "32767"};
inline const int         LEVELS[]      = {0, 10, 50, 100, 255, 1000, 32767};

inline void release(SharedPtrRaw& sp);

// Builds one item; returns a shared_ptr {ptr, count} the caller owns.
inline bool make(const Piece& p, int level, bool unbreakable, bool named, SharedPtrRaw& out) {
    char tl[64];
    fmt(tl, sizeof(tl), "kits: item %d", p.item);
    traceWrite(tl);
    mc::Item* item = mc::Item::byId(p.item);
    if (!valid(item)) { traceWrite("kits: no such item"); return false; }
    void* inst = code::Func<void*, 0x024862D0, void*, mc::Item*, int, int>()(nullptr, item, 1, 0);
    if (!valid(inst)) { traceWrite("kits: ItemInstance failed"); return false; }
    traceWrite("kits: ItemInstance ok");
    out = {nullptr, 0};
    code::Func<void, 0x021A3448, SharedPtrRaw*, void*>()(&out, inst);
    if (!valid(out.ptr)) { traceWrite("kits: shared_ptr failed"); return false; }
    traceWrite("kits: shared_ptr ok");

    for (int i = 0; i < p.enchCount; i++) {
        void* e = code::Func<void*, 0x022C8F28, int>()(p.ench[i].id);
        if (!valid(e)) continue;
        int lvl = level > 0 ? level : p.ench[i].vanillaMax;
        code::Func<void, 0x02496058, void*, void*, int>()(inst, e, lvl);
    }
    traceWrite("kits: enchant ok");
    if (p.potion) {
        static WStr pname;
        pname.set(p.potion);
        void* pot = code::Func<void*, 0x02766224, const mstd::wstring&>()(pname.ws());
        traceWrite(valid(pot) ? "kits: potion found" : "kits: potion name unknown");
        // setPotion returns the item (not_null_ptr) by value: r3 = return slot,
        // r4 = item, r5 = potion. The returned copy holds a reference: drop it.
        if (valid(pot)) {
            SharedPtrRaw ret = {nullptr, 0};
            code::Func<void, 0x02769F18, SharedPtrRaw*, SharedPtrRaw*, void*>()(&ret, &out, pot);
            release(ret);
        }
        traceWrite("kits: potion ok");
    }
    if (p.entity) {
        static WStr ent;
        ent.set(p.entity);
        alignas(8) uint8_t rl[0x80];
        memset(rl, 0, sizeof(rl));
        code::Func<void*, 0x03250B1C, void*, const mstd::wstring&>()(rl, ent.ws()); // ResourceLocation
        code::Func<void, 0x0290D3A4, SharedPtrRaw*, void*>()(&out, rl);             // SpawnEggItem::addSpawnEntity
        traceWrite("kits: spawn egg ok");
    }
    if (p.attrCount > 0) {
        static WStr kId, kSlot, kUuid, kAmount, kOp, kList, val;
        kId.set("ID");
        kSlot.set("Slot");
        kUuid.set("UUID");
        kAmount.set("Amount");
        kOp.set("Operation");
        kList.set("AttributeModifiers");
        void* list = code::Func<void*, 0x02573958, void*, int>()(nullptr, 10); // ListTag
        if (valid(list)) {
            for (int i = 0; i < p.attrCount; i++) {
                const Attr& a = p.attrs[i];
                void* c = code::Func<void*, 0x022182C0, void*>()(nullptr); // CompoundTag
                if (!valid(c)) continue;
                code::Func<void, 0x0221AE10, void*, const mstd::wstring&, int>()(c, kId.ws(), a.id);
                val.set(a.slot);
                code::Func<void, 0x022189DC, void*, const mstd::wstring&, const mstd::wstring&>()(c, kSlot.ws(), val.ws());
                code::Func<void, 0x0221AE10, void*, const mstd::wstring&, int>()(c, kUuid.ws(), 0);
                code::Func<void, 0x0221B01C, void*, const mstd::wstring&, double>()(c, kAmount.ws(), a.amount);
                code::Func<void, 0x0221AE10, void*, const mstd::wstring&, int>()(c, kOp.ws(), a.op);
                code::Func<void, 0x02573F8C, void*, void*>()(list, c); // ListTag::add
            }
            // ItemInstance::addTagElement(wstring by value, Tag*)
            code::Func<void, 0x0248E0D8, void*, const mstd::wstring*, void*>()(inst, &kList.ws(), list);
        }
        traceWrite("kits: attributes ok");
    }
    if (named && p.name) {
        static WStr nm;
        nm.set(p.name);
        // Not ItemInstance::setHoverName: after naming it calls
        // shared_from_this(), which asserts (and crashes) on these items.
        // Do its two steps directly: display tag, then Name.
        static WStr kDisplay, kName;
        kDisplay.set("display");
        kName.set("Name");
        void* disp = code::Func<void*, 0x0248E20C, void*, const mstd::wstring&>()(inst, kDisplay.ws()); // getOrCreateTagElement
        if (valid(disp)) code::Func<void, 0x022189DC, void*, const mstd::wstring&, const mstd::wstring&>()(disp, kName.ws(), nm.ws());
        traceWrite("kits: name ok");
    }
    if (unbreakable && p.enchCount > 0) {
        void* tag = code::Func<void*, 0x02488888, void*>()(inst); // created by enchant()
        if (valid(tag)) {
            static WStr key;
            key.set("Unbreakable");
            code::Func<void, 0x0221B23C, void*, const mstd::wstring&, bool>()(tag, key.ws(), true);
        }
        traceWrite("kits: unbreakable ok");
    }
    return true;
}

// drop our reference after the inventory took its own (never down to 0 here)
inline void release(SharedPtrRaw& sp) {
    uint32_t* cnt = (uint32_t*) sp.cnt;
    if (!valid(cnt)) return;
    uint32_t c = __atomic_load_n(cnt, __ATOMIC_SEQ_CST);
    while (c > 1 && !__atomic_compare_exchange_n(cnt, &c, c - 1, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) {
    }
}

} // namespace kit

struct Kits : Module {
    EnumSetting   which{this, "Kit", 0, kit::KIT_NAMES, kit::KIT_COUNT};
    EnumSetting   level{this, "Level", 0, kit::LEVEL_NAMES, 7};
    BoolSetting   unbreakable{this, "Unbreakable", true};
    BoolSetting   named{this, "Custom Name", true};
    ActionSetting give{this, "Give"};
    // in the creative menu (after the spawner); read at boot, restart to apply
    BoolSetting   cWeapons{this, "Creative: Weapons", false};
    BoolSetting   cTools{this, "Creative: Tools", false};
    BoolSetting   cArmor{this, "Creative: Armor", false};
    BoolSetting   cPotions{this, "Creative: Potions", false};
    BoolSetting   cEggs{this, "Creative: Mob Eggs", false};
    BoolSetting   cAttrs{this, "Creative: Attributes", false};

    Kits()
        : Module("Kits", CAT_PLAYER,
                 "God items, potions, mob eggs and attribute gear. Give puts a kit in your inventory (own world); "
                 "the Creative toggles add them to the creative menu after a restart.",
                 true) {}

    bool groupOn(int g) const {
        switch (g) {
        case kit::CG_WEAPONS: return cWeapons;
        case kit::CG_TOOLS: return cTools;
        case kit::CG_ARMOR: return cArmor;
        case kit::CG_POTIONS: return cPotions;
        case kit::CG_EGGS: return cEggs;
        case kit::CG_ATTRIBUTES: return cAttrs;
        }
        return false;
    }
    bool anyCreative() const { return cWeapons || cTools || cArmor || cPotions || cEggs || cAttrs; }

    void onServerTick(mc::ServerPlayer* sp) override {
        if (!give.take()) return;
        traceWrite("kits: Give pressed");
        mc::Inventory* inv = inventory((mc::Player*) sp);
        if (!valid(inv)) return;
        int             w   = clampi(which, 0, kit::KIT_COUNT - 1);
        const kit::Kit& k   = kit::KITS[w];
        int             lvl = kit::LEVELS[clampi(level, 0, 6)];
        int             given = 0, full = 0;
        for (int i = 0; i < k.count; i++) {
            SharedPtrRaw item;
            if (!kit::make(k.pieces[i], lvl, unbreakable, named, item)) continue;
            traceWrite("kits: adding to inventory");
            bool ok = code::Func<bool, 0x0249D300, mc::Inventory*, SharedPtrRaw*>()(inv, &item);
            traceWrite(ok ? "kits: added" : "kits: inventory full");
            if (ok) {
                given++;
                kit::release(item);
            } else {
                full++; // our reference stays: the item is leaked, not freed while in use
            }
        }
        char msg[64];
        if (full) fmt(msg, sizeof(msg), "VibeClient: %d item(s) given, inventory full", given);
        else fmt(msg, sizeof(msg), "VibeClient: %s given", kit::KIT_NAMES[w]);
        traceWrite("kits: done");
        notify(msg);
    }
};
inline Kits g_kits;

inline bool creativeKitsWanted() { return g_kits.anyCreative(); }

// Called during the creative menu build (boot, after the spawner). The items
// are built like Give does; MenuBuilder::ADD keeps its own copy.
inline void addCreativeKits(void* builder) {
    int lvl = kit::LEVELS[clampi(g_kits.level, 0, 6)];
    for (int k = 0; k < kit::KIT_COUNT; k++) {
        if (!g_kits.groupOn(kit::KIT_GROUP[k])) continue;
        for (int i = 0; i < kit::KITS[k].count; i++) {
            SharedPtrRaw item;
            if (!kit::make(kit::KITS[k].pieces[i], lvl, g_kits.unbreakable, g_kits.named, item)) continue;
            code::Func<void, ADDR_MENU_ADD, void*, SharedPtrRaw*>()(builder, &item);
        }
    }
    traceWrite("kits: creative menu entries added");
}

} // namespace mods
} // namespace cl
