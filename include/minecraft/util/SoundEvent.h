#pragma once

#include <code/code.h>

#include "../client/resource/wstring.h"

namespace mc {
    class SoundEvent {
    public:
        static inline SoundEvent*& random_successful_hit = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FAC));
        static inline SoundEvent*& random_bow = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FB0));
        static inline SoundEvent*& mob_bat_idle = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FB4));
        static inline SoundEvent*& mob_bat_death = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FB8));
        static inline SoundEvent*& mob_bat_hurt = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FBC));
        static inline SoundEvent*& mob_bat_takeoff = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FC0));
        static inline SoundEvent*& mob_blaze_breath = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FC4));
        static inline SoundEvent*& fire_fire = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FC8));
        static inline SoundEvent*& mob_blaze_death = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FCC));
        static inline SoundEvent*& mob_blaze_hit = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FD0));
        static inline SoundEvent*& mob_ghast_fireball = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FD4));
        static inline SoundEvent*& entity_bobber_throw = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FD8));
        static inline SoundEvent*& entity_bobber_retrieve = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FDC));
        static inline SoundEvent*& item_bottle_empty = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FE0));
        static inline SoundEvent*& item_bottle_fill = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FE4));
        static inline SoundEvent*& item_bottle_fill_dragonbreath = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FE8));
        static inline SoundEvent*& block_brewing_stand_brew = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FEC));
        static inline SoundEvent*& item_bucket_empty = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FF0));
        static inline SoundEvent*& item_bucket_empty_lava = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FF4));
        static inline SoundEvent*& item_bucket_fill = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FF8));
        static inline SoundEvent*& item_bucket_fill_lava = *reinterpret_cast<SoundEvent**>(DPTR(0x104C3FFC));
        static inline SoundEvent*& item_bucket_fill_fish = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4000));
        static inline SoundEvent*& item_bucket_empty_fish = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4004));
        static inline SoundEvent*& mob_cat_meow = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4008));
        static inline SoundEvent*& mob_cat_hit = *reinterpret_cast<SoundEvent**>(DPTR(0x104C400C));
        static inline SoundEvent*& mob_cat_hiss = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4010));
        //static inline SoundEvent*& mob_cat_hit = *reinterpret_cast<SoundEvent**>(0x104C4014);
        static inline SoundEvent*& mob_cat_purr = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4018));
        static inline SoundEvent*& mob_cat_purreow = *reinterpret_cast<SoundEvent**>(DPTR(0x104C401C));
        static inline SoundEvent*& block_chest_close = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4020));
        static inline SoundEvent*& random_door_close = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4024));
        static inline SoundEvent*& block_chest_open = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4028));
        static inline SoundEvent*& mob_chicken_idle = *reinterpret_cast<SoundEvent**>(DPTR(0x104C402C));
        static inline SoundEvent*& mob_chicken_hurt = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4030));
        static inline SoundEvent*& mob_chicken_plop = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4034));
        //static inline SoundEvent*& mob_chicken_hurt = *reinterpret_cast<SoundEvent**>(0x104C4038);
        static inline SoundEvent*& mob_chicken_step = *reinterpret_cast<SoundEvent**>(DPTR(0x104C403C));
        static inline SoundEvent*& block_chorus_flower_death = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4040));
        static inline SoundEvent*& block_chorus_flower_grow = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4044));
        static inline SoundEvent*& mob_endermen_portal = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4048));
        static inline SoundEvent*& dig_cloth = *reinterpret_cast<SoundEvent**>(DPTR(0x104C404C));
        static inline SoundEvent*& step_cloth = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4050));
        //static inline SoundEvent*& step_cloth = *reinterpret_cast<SoundEvent**>(0x104C4054);
        //static inline SoundEvent*& dig_cloth = *reinterpret_cast<SoundEvent**>(0x104C4058);
        //static inline SoundEvent*& step_cloth = *reinterpret_cast<SoundEvent**>(0x104C405C);
        static inline SoundEvent*& random_click = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4060));
        static inline SoundEvent*& mob_cow_idle = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4064));
        static inline SoundEvent*& mob_cow_hurt = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4068));
        //static inline SoundEvent*& mob_cow_hurt = *reinterpret_cast<SoundEvent**>(0x104C406C);
        static inline SoundEvent*& entity_cow_milk = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4070));
        static inline SoundEvent*& mob_cow_step = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4074));
        static inline SoundEvent*& mob_creeper_death = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4078));
        static inline SoundEvent*& mob_creeper_hurt = *reinterpret_cast<SoundEvent**>(DPTR(0x104C407C));
        static inline SoundEvent*& random_fuse = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4080));
        //static inline SoundEvent*& random_click = *reinterpret_cast<SoundEvent**>(0x104C4084);
        //static inline SoundEvent*& random_click = *reinterpret_cast<SoundEvent**>(0x104C4088);
        //static inline SoundEvent*& random_bow = *reinterpret_cast<SoundEvent**>(0x104C408C);
        static inline SoundEvent*& mob_horse_donkey_idle = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4090));
        static inline SoundEvent*& mob_horse_donkey_angry = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4094));
        //static inline SoundEvent*& mob_chicken_plop = *reinterpret_cast<SoundEvent**>(0x104C4098);
        static inline SoundEvent*& mob_horse_donkey_death = *reinterpret_cast<SoundEvent**>(DPTR(0x104C409C));
        static inline SoundEvent*& mob_horse_donkey_hit = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40A0));
        //static inline SoundEvent*& random_bow = *reinterpret_cast<SoundEvent**>(0x104C40A4);
        static inline SoundEvent*& mob_guardian_elder_idle = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40A8));
        static inline SoundEvent*& mob_guardian_land_idle = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40AC));
        static inline SoundEvent*& mob_guardian_curse = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40B0));
        static inline SoundEvent*& mob_guardian_elder_death = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40B4));
        static inline SoundEvent*& mob_guardian_land_death = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40B8));
        static inline SoundEvent*& mob_guardian_flop = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40BC));
        static inline SoundEvent*& mob_guardian_elder_hit = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40C0));
        static inline SoundEvent*& mob_guardian_land_hit = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40C4));
        static inline SoundEvent*& item_elytra_flying = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40C8));
        static inline SoundEvent*& block_enchantment_table_enchant = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40CC));
        static inline SoundEvent*& block_enderchest_close = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40D0));
        static inline SoundEvent*& block_enderchest_open = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40D4));
        static inline SoundEvent*& mob_enderdragon_growl = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40D8));
        static inline SoundEvent*& mob_enderdragon_end = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40DC));
        static inline SoundEvent*& random_explode = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40E0));
        static inline SoundEvent*& mob_enderdragon_wings = *reinterpret_cast<SoundEvent**>(DPTR(0x104C40E4)); 
        //static inline SoundEvent*& mob_enderdragon_growl = *reinterpret_cast<SoundEvent**>(0x104C40E8);
        static inline SoundEvent*& random_fizz = *reinterpret_cast<SoundEvent**>(DPTR(0x104C430C));
        static inline SoundEvent*& ambient_weather_thunder = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4324));
        static inline SoundEvent*& note_bd = *reinterpret_cast<SoundEvent**>(DPTR(0x104C439C));
        static inline SoundEvent*& note_bassattack = *reinterpret_cast<SoundEvent**>(DPTR(0x104C43A0));
        static inline SoundEvent*& note_harp = *reinterpret_cast<SoundEvent**>(DPTR(0x104C43A4));
        static inline SoundEvent*& note_hat = *reinterpret_cast<SoundEvent**>(DPTR(0x104C43A8));
        static inline SoundEvent*& note_pling = *reinterpret_cast<SoundEvent**>(DPTR(0x104C43AC));
        //static inline SoundEvent*& random_click = *reinterpret_cast<SoundEvent**>(0x104C4370);
        static inline SoundEvent*& note_snare = *reinterpret_cast<SoundEvent**>(DPTR(0x104C43B0));
        static inline SoundEvent*& random_breath = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4478));
        static inline SoundEvent*& random_break = *reinterpret_cast<SoundEvent**>(DPTR(0x104C453C));
        static inline SoundEvent*& mob_wolf_howl = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4728));
        static inline SoundEvent*& MG01_celebration = *reinterpret_cast<SoundEvent**>(DPTR(0x104C47CC));
        static inline SoundEvent*& MG01_death = *reinterpret_cast<SoundEvent**>(DPTR(0x104C47D4));
        static inline SoundEvent*& MG01_gracezero = *reinterpret_cast<SoundEvent**>(DPTR(0x104C47DC));
        static inline SoundEvent*& MG01_lobby = *reinterpret_cast<SoundEvent**>(DPTR(0x104C47E0));
        static inline SoundEvent*& MG01_lobbyaccent = *reinterpret_cast<SoundEvent**>(DPTR(0x104C47E4));
        static inline SoundEvent*& MG01_lobbyzero = *reinterpret_cast<SoundEvent**>(DPTR(0x104C47E8));
        static inline SoundEvent*& MG01_gamestart = *reinterpret_cast<SoundEvent**>(DPTR(0x104C47EC));
        static inline SoundEvent*& MG02_gamestart = *reinterpret_cast<SoundEvent**>(DPTR(0x104C47F8));
        static inline SoundEvent*& MG03_emeraldPointTick = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4864));
        static inline SoundEvent*& block_note_xylophone = *reinterpret_cast<SoundEvent**>(DPTR(0x104C488C));
        static inline SoundEvent*& block_note_bell = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4890));
        static inline SoundEvent*& block_note_chime = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4894));
        static inline SoundEvent*& block_note_flute = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4898));
        static inline SoundEvent*& block_note_guitar = *reinterpret_cast<SoundEvent**>(DPTR(0x104C489C));
        static inline SoundEvent*& item_trident_riptide2 = *reinterpret_cast<SoundEvent**>(DPTR(0x104C4954));


        void getName(const mstd::wstring& name) {
            code::Func<void, 0x028E11EC, SoundEvent*, const mstd::wstring&>()(this, name);
        }

        static float getNoteBlockPitch(int count) {
            switch (count) {
            case 0:
                return 0.5f;
            case 12:
                return 1.0f;
            default:
                return powf(2, (-12 + mc::toFloat(count)) / 12);
            };
        }
    };
}