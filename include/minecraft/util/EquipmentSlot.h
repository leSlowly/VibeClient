#pragma once

#include <code/code.h>

#include "../client/resource/wstring.h"

namespace mc {
    class EquipmentSlot {
    public:
        static inline EquipmentSlot*& RIGHT_HAND = *reinterpret_cast<EquipmentSlot**>(DPTR(0x104C2778));
        static inline EquipmentSlot*& LEFT_HAND = *reinterpret_cast<EquipmentSlot**>(DPTR(0x104C277C));
        static inline EquipmentSlot*& BOOTS = *reinterpret_cast<EquipmentSlot**>(DPTR(0x104C2780));
        static inline EquipmentSlot*& LEGGINGS = *reinterpret_cast<EquipmentSlot**>(DPTR(0x104C2784));
        static inline EquipmentSlot*& CHEST = *reinterpret_cast<EquipmentSlot**>(DPTR(0x104C2788));
        static inline EquipmentSlot*& HEAD = *reinterpret_cast<EquipmentSlot**>(DPTR(0x104C278C));

        uint32_t field_0x0;
        uint32_t field_0x4;
        uint32_t field_0x8;
        uint32_t field_0xC;
        mstd::wstring str;
    };
}