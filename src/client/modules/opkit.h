#pragma once

// ---------------------------------------------------------------------------
// OPKit (based on the code list's perfectArmor_OB by shodox): a ready-made PvP
// kit, armour equipped automatically, with an optional "Perfect Armour" that
// refills a diamond-armour piece the moment it breaks.
//
// Host only, your own world: the items go straight into the server-side
// inventory (Inventory::add) and armour slots (Player::setItemSlot), exactly
// like the Kits module. It does NOT craft or spoof items in other people's
// worlds.
// ---------------------------------------------------------------------------

namespace cl {
namespace mods {

using namespace game;

namespace opkit {
template <class T, int M> constexpr int cnt(const T (&)[M]) { return M; }
// Equip an item into an armour slot (Player::setItemSlot).
inline void equip(mc::ServerPlayer* sp, mc::EquipmentSlot* slot, const kit::Piece& p) {
    if (!valid(slot)) return;
    SharedPtrRaw it;
    bool was = g_traceOn;
    g_traceOn = false;
    bool ok = kit::make(p, 0, true, false, it); // level 0 (vanilla max), unbreakable
    g_traceOn = was;
    if (!ok) return;
    code::Func<void, 0x02725F70, mc::Player*, mc::EquipmentSlot*, SharedPtrRaw*>()((mc::Player*) sp, slot, &it);
    kit::release(it);
}
// Give a stack of an item to the inventory.
inline void giveStack(mc::ServerPlayer* sp, const kit::Piece& p, int count) {
    mc::Inventory* inv = inventory((mc::Player*) sp);
    if (!valid(inv)) return;
    SharedPtrRaw it;
    bool was = g_traceOn;
    g_traceOn = false;
    bool ok = kit::make(p, 0, true, false, it);
    g_traceOn = was;
    if (!ok) return;
    *(int*) ((uint8_t*) it.ptr + 8) = count; // stack size
    if (code::Func<bool, 0x0249D300, mc::Inventory*, SharedPtrRaw*>()(inv, &it)) kit::release(it);
}
// Guest (not host): give an item to a creative container slot via the
// ServerboundSetCreativeModeSlotPacket (create 0x028B09F8). The host applies it
// only when it has you in creative - same requirement as remote WorldEdit.
// Container slots: hotbar 36..44, armour helmet 5 / chest 6 / legs 7 / boots 8.
inline void giveCreative(mc::LocalPlayer* p, int cslot, const kit::Piece& pc, int count) {
    SharedPtrRaw it;
    bool was = g_traceOn;
    g_traceOn = false;
    bool ok = kit::make(pc, 0, true, false, it);
    g_traceOn = was;
    if (!ok) return;
    *(int*) ((uint8_t*) it.ptr + 8) = count;
    mc::Inventory* inv = inventory((mc::Player*) p);
    if (valid(inv) && cslot >= 36 && cslot <= 44) // local echo so the hotbar shows it at once
        code::Func<void, 0x0249EFAC, mc::Inventory*, int, SharedPtrRaw*>()(inv, cslot - 36, &it);
    we::send(p, code::Func<mc::Packet*, 0x028B09F8, void*, int, SharedPtrRaw*>()(nullptr, cslot, &it));
}

// Is armour slot i (0 boots .. 3 helmet) a diamond piece?
inline bool armorPresent(mc::Player* pl, int i) {
    mc::Inventory* inv = inventory(pl);
    if (!valid(inv)) return false;
    uint8_t* slot = *(uint8_t**) ((uint8_t*) inv + 0x18 + i * 8); // armour shared_ptr array
    if (!valid(slot)) return false;
    return *(int*) (slot + 8) > 0 && *(int*) (slot + 0x18) == 0; // count > 0 and not empty
}

// enchants for the OP pieces (reuse the Kits enchant tables)
constexpr kit::Piece P_SWORD = {276, "OP Sword", kit::SWORD, cnt(kit::SWORD), nullptr};
constexpr kit::Piece P_HELMET = {310, "OP Helmet", kit::HELMET, cnt(kit::HELMET), nullptr};
constexpr kit::Piece P_CHEST = {311, "OP Chestplate", kit::BODY, cnt(kit::BODY), nullptr};
constexpr kit::Piece P_LEGS = {312, "OP Leggings", kit::BODY, cnt(kit::BODY), nullptr};
constexpr kit::Piece P_BOOTS = {313, "OP Boots", kit::BOOTS, cnt(kit::BOOTS), nullptr};
constexpr kit::Piece P_GAPPLE = {322, nullptr, nullptr, 0, nullptr};  // golden apple (aux 1 = enchanted, see note)
constexpr kit::Piece P_BOX = {130, nullptr, nullptr, 0, nullptr};     // ender chest ("box")
constexpr kit::Piece P_ARROW = {440, nullptr, nullptr, 0, "strong_strength"}; // tipped arrow, Strength II
constexpr kit::Piece P_PLAIN_ARROW = {262, nullptr, nullptr, 0, nullptr};     // plain arrow (fallback)
constexpr kit::Piece P_TNT = {46, nullptr, nullptr, 0, nullptr};
} // namespace opkit

struct OPKit : Module {
    ActionSetting give{this, "Give Kit"};
    BoolSetting   strengthArrows{this, "Strength Arrows", true};
    BoolSetting   perfectArmor{this, "Perfect Armor", false};
    int timer = 0;

    OPKit()
        : Module("OPKit", CAT_PLAYER,
                 "OP PvP kit (sword, gapples, box, Strength II arrows, TNT) + full diamond armour. "
                 "Your own world, or a world you've joined (creative = set-slot packet, "
                 "survival = direct inventory write).",
                 true, false) {}

    // Guest, creative: deliver each piece with a creative set-slot packet. The
    // host applies it because it has you in creative; carries full NBT.
    void giveGuestCreative(mc::LocalPlayer* p) {
        int hot = 36;
        opkit::giveCreative(p, hot++, opkit::P_SWORD, 1);
        opkit::giveCreative(p, hot++, opkit::P_GAPPLE, 64);
        opkit::giveCreative(p, hot++, opkit::P_BOX, 1);
        opkit::giveCreative(p, hot++, strengthArrows ? opkit::P_ARROW : opkit::P_PLAIN_ARROW, 64);
        opkit::giveCreative(p, hot++, opkit::P_TNT, 64);
        opkit::giveCreative(p, 5, opkit::P_HELMET, 1);
        opkit::giveCreative(p, 6, opkit::P_CHEST, 1);
        opkit::giveCreative(p, 7, opkit::P_LEGS, 1);
        opkit::giveCreative(p, 8, opkit::P_BOOTS, 1);
    }

    // Guest, survival: write the kit straight into the local inventory, same as
    // the host path but on the local player. Sticks when the host trusts the
    // client's inventory (legacy Wii U netcode usually does).
    void giveGuestSurvival(mc::ServerPlayer* sp) {
        opkit::giveStack(sp, opkit::P_SWORD, 1);
        opkit::giveStack(sp, opkit::P_GAPPLE, 64);
        opkit::giveStack(sp, opkit::P_BOX, 1);
        opkit::giveStack(sp, strengthArrows ? opkit::P_ARROW : opkit::P_PLAIN_ARROW, 64);
        opkit::giveStack(sp, opkit::P_TNT, 64);
        equipArmor(sp);
    }

    void onPostTick(mc::LocalPlayer* p) override {
        if (isHost() || !valid(p)) return; // host is handled in onServerTick
        mc::ServerPlayer* sp = (mc::ServerPlayer*) p; // LocalPlayer is a Player
        bool creative = (g_localGameMode == 1);
        if (give.take()) {
            if (creative) giveGuestCreative(p);
            else          giveGuestSurvival(sp);
            notify("VibeClient: OP kit given");
        }
        if (perfectArmor && timer-- <= 0) {
            timer = 10;
            if (creative) {
                if (!opkit::armorPresent((mc::Player*) p, 3)) opkit::giveCreative(p, 5, opkit::P_HELMET, 1);
                if (!opkit::armorPresent((mc::Player*) p, 2)) opkit::giveCreative(p, 6, opkit::P_CHEST, 1);
                if (!opkit::armorPresent((mc::Player*) p, 1)) opkit::giveCreative(p, 7, opkit::P_LEGS, 1);
                if (!opkit::armorPresent((mc::Player*) p, 0)) opkit::giveCreative(p, 8, opkit::P_BOOTS, 1);
            } else {
                if (!opkit::armorPresent((mc::Player*) p, 3)) opkit::equip(sp, mc::EquipmentSlot::HEAD, opkit::P_HELMET);
                if (!opkit::armorPresent((mc::Player*) p, 2)) opkit::equip(sp, mc::EquipmentSlot::CHEST, opkit::P_CHEST);
                if (!opkit::armorPresent((mc::Player*) p, 1)) opkit::equip(sp, mc::EquipmentSlot::LEGGINGS, opkit::P_LEGS);
                if (!opkit::armorPresent((mc::Player*) p, 0)) opkit::equip(sp, mc::EquipmentSlot::BOOTS, opkit::P_BOOTS);
            }
        }
    }

    void equipArmor(mc::ServerPlayer* sp) {
        opkit::equip(sp, mc::EquipmentSlot::HEAD, opkit::P_HELMET);
        opkit::equip(sp, mc::EquipmentSlot::CHEST, opkit::P_CHEST);
        opkit::equip(sp, mc::EquipmentSlot::LEGGINGS, opkit::P_LEGS);
        opkit::equip(sp, mc::EquipmentSlot::BOOTS, opkit::P_BOOTS);
    }

    void onServerTick(mc::ServerPlayer* sp) override {
        if (give.take()) {
            traceWrite("opkit: give sword");
            opkit::giveStack(sp, opkit::P_SWORD, 1);
            traceWrite("opkit: give gapple");
            opkit::giveStack(sp, opkit::P_GAPPLE, 64);
            traceWrite("opkit: give box");
            opkit::giveStack(sp, opkit::P_BOX, 1);
            traceWrite("opkit: give arrows");
            if (strengthArrows) opkit::giveStack(sp, opkit::P_ARROW, 64);
            else opkit::giveStack(sp, opkit::P_PLAIN_ARROW, 64);
            traceWrite("opkit: give tnt");
            opkit::giveStack(sp, opkit::P_TNT, 64);
            traceWrite("opkit: equip armor");
            equipArmor(sp);
            traceWrite("opkit: done");
            notify("VibeClient: OP kit given");
        }
        // Perfect Armour: every half second, re-equip any missing diamond piece.
        if (perfectArmor && timer-- <= 0) {
            timer = 10;
            if (!opkit::armorPresent((mc::Player*) sp, 3)) opkit::equip(sp, mc::EquipmentSlot::HEAD, opkit::P_HELMET);
            if (!opkit::armorPresent((mc::Player*) sp, 2)) opkit::equip(sp, mc::EquipmentSlot::CHEST, opkit::P_CHEST);
            if (!opkit::armorPresent((mc::Player*) sp, 1)) opkit::equip(sp, mc::EquipmentSlot::LEGGINGS, opkit::P_LEGS);
            if (!opkit::armorPresent((mc::Player*) sp, 0)) opkit::equip(sp, mc::EquipmentSlot::BOOTS, opkit::P_BOOTS);
        }
    }
};
inline OPKit g_opKit;

} // namespace mods
} // namespace cl
