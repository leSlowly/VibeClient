#pragma once

namespace mc {
    class Direction {
    public:
        #ifdef CEMU
            static inline Direction*& down = *reinterpret_cast<Direction**>(0x104C24A0);
            static inline Direction*& up = *reinterpret_cast<Direction**>(0x104C24A4);
            static inline Direction*& north = *reinterpret_cast<Direction**>(0x104C24A8);
            static inline Direction*& south = *reinterpret_cast<Direction**>(0x104C24AC);
            static inline Direction*& west = *reinterpret_cast<Direction**>(0x104C24B0);
            static inline Direction*& east = *reinterpret_cast<Direction**>(0x104C24B4);
        #else
            static inline Direction*& down = *reinterpret_cast<Direction**>(0x109C46A0);
            static inline Direction*& up = *reinterpret_cast<Direction**>(0x109C46A4);
            static inline Direction*& north = *reinterpret_cast<Direction**>(0x109C46A8);
            static inline Direction*& south = *reinterpret_cast<Direction**>(0x109C46AC);
            static inline Direction*& west = *reinterpret_cast<Direction**>(0x109C46B0);
            static inline Direction*& east = *reinterpret_cast<Direction**>(0x109C46B4);
        #endif
    };
}