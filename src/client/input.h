#pragma once

// ---------------------------------------------------------------------------
// Controller input.
//
// The plugin replaces VPADRead (GamePad) and KPADRead/KPADReadEx (Pro
// Controller). Every sample the game reads passes through here, so we can:
//   * drive the ClickGUI (and hide all input from the game while it is open)
//   * let modules hold buttons / move sticks (AutoWalk, Sprint, AutoMine, ...)
// Buttons are converted to one shared layout first.
// ---------------------------------------------------------------------------

namespace cl {

namespace gui {
void onInput(uint32_t pressed, uint32_t held, uint32_t repeat, bool tapped, bool touching, float tx, float ty);
bool isOpen();
void toggle();
} // namespace gui

namespace input {

enum Btn : uint32_t {
    A     = 1u << 0,
    B     = 1u << 1,
    X     = 1u << 2,
    Y     = 1u << 3,
    UP    = 1u << 4,
    DOWN  = 1u << 5,
    LEFT  = 1u << 6,
    RIGHT = 1u << 7,
    L     = 1u << 8,
    R     = 1u << 9,
    ZL    = 1u << 10,
    ZR    = 1u << 11,
    PLUS  = 1u << 12,
    MINUS = 1u << 13,
    L3    = 1u << 14,
    R3    = 1u << 15,
};

constexpr uint32_t NAV = UP | DOWN | LEFT | RIGHT;

// --------------------------------------------------------- shared state

// Latest real input (before modules touch it). Read by modules.
inline volatile uint32_t g_hold = 0;
inline volatile float    g_lx = 0, g_ly = 0, g_rx = 0, g_ry = 0;

// What modules want. Built in the client tick, applied to every sample.
struct Inject {
    uint32_t hold;   // buttons to press
    uint32_t mask;   // buttons the game must not see
    bool     setLX, setLY;
    float    lx, ly;
    bool     zeroRX, zeroRY;
};
inline Inject g_inj     = {};
inline Inject g_injNext = {};

inline volatile uint64_t g_injTime = 0; // when g_inj was last published

// Sprint by double-tapping forward: start time of the tap sequence (0 = none)
inline volatile uint64_t g_sprintTapStart = 0;

// GUI bind: 0 = Minus + D-Pad Up, 1 = L3 + R3, 2 = hold Minus for 1 s
inline volatile int  g_bind       = 0;
inline volatile bool g_waitRelease = false; // after closing: hide input until all released

inline bool hideFromGame() {
    return gui::isOpen() || g_waitRelease;
}

// ------------------------------------------------------------- mapping

inline uint32_t fromVpad(uint32_t h) {
    uint32_t o = 0;
    if (h & VPAD_BUTTON_A) o |= A;
    if (h & VPAD_BUTTON_B) o |= B;
    if (h & VPAD_BUTTON_X) o |= X;
    if (h & VPAD_BUTTON_Y) o |= Y;
    if (h & VPAD_BUTTON_UP) o |= UP;
    if (h & VPAD_BUTTON_DOWN) o |= DOWN;
    if (h & VPAD_BUTTON_LEFT) o |= LEFT;
    if (h & VPAD_BUTTON_RIGHT) o |= RIGHT;
    if (h & VPAD_BUTTON_L) o |= L;
    if (h & VPAD_BUTTON_R) o |= R;
    if (h & VPAD_BUTTON_ZL) o |= ZL;
    if (h & VPAD_BUTTON_ZR) o |= ZR;
    if (h & VPAD_BUTTON_PLUS) o |= PLUS;
    if (h & VPAD_BUTTON_MINUS) o |= MINUS;
    if (h & VPAD_BUTTON_STICK_L) o |= L3;
    if (h & VPAD_BUTTON_STICK_R) o |= R3;
    return o;
}

inline uint32_t toVpad(uint32_t u) {
    uint32_t o = 0;
    if (u & A) o |= VPAD_BUTTON_A;
    if (u & B) o |= VPAD_BUTTON_B;
    if (u & X) o |= VPAD_BUTTON_X;
    if (u & Y) o |= VPAD_BUTTON_Y;
    if (u & UP) o |= VPAD_BUTTON_UP;
    if (u & DOWN) o |= VPAD_BUTTON_DOWN;
    if (u & LEFT) o |= VPAD_BUTTON_LEFT;
    if (u & RIGHT) o |= VPAD_BUTTON_RIGHT;
    if (u & L) o |= VPAD_BUTTON_L;
    if (u & R) o |= VPAD_BUTTON_R;
    if (u & ZL) o |= VPAD_BUTTON_ZL;
    if (u & ZR) o |= VPAD_BUTTON_ZR;
    if (u & PLUS) o |= VPAD_BUTTON_PLUS;
    if (u & MINUS) o |= VPAD_BUTTON_MINUS;
    if (u & L3) o |= VPAD_BUTTON_STICK_L;
    if (u & R3) o |= VPAD_BUTTON_STICK_R;
    return o;
}

inline uint32_t fromPro(uint32_t h) {
    uint32_t o = 0;
    if (h & WPAD_PRO_BUTTON_A) o |= A;
    if (h & WPAD_PRO_BUTTON_B) o |= B;
    if (h & WPAD_PRO_BUTTON_X) o |= X;
    if (h & WPAD_PRO_BUTTON_Y) o |= Y;
    if (h & WPAD_PRO_BUTTON_UP) o |= UP;
    if (h & WPAD_PRO_BUTTON_DOWN) o |= DOWN;
    if (h & WPAD_PRO_BUTTON_LEFT) o |= LEFT;
    if (h & WPAD_PRO_BUTTON_RIGHT) o |= RIGHT;
    if (h & WPAD_PRO_TRIGGER_L) o |= L;
    if (h & WPAD_PRO_TRIGGER_R) o |= R;
    if (h & WPAD_PRO_TRIGGER_ZL) o |= ZL;
    if (h & WPAD_PRO_TRIGGER_ZR) o |= ZR;
    if (h & WPAD_PRO_BUTTON_PLUS) o |= PLUS;
    if (h & WPAD_PRO_BUTTON_MINUS) o |= MINUS;
    if (h & WPAD_PRO_BUTTON_STICK_L) o |= L3;
    if (h & WPAD_PRO_BUTTON_STICK_R) o |= R3;
    return o;
}

inline uint32_t toPro(uint32_t u) {
    uint32_t o = 0;
    if (u & A) o |= WPAD_PRO_BUTTON_A;
    if (u & B) o |= WPAD_PRO_BUTTON_B;
    if (u & X) o |= WPAD_PRO_BUTTON_X;
    if (u & Y) o |= WPAD_PRO_BUTTON_Y;
    if (u & UP) o |= WPAD_PRO_BUTTON_UP;
    if (u & DOWN) o |= WPAD_PRO_BUTTON_DOWN;
    if (u & LEFT) o |= WPAD_PRO_BUTTON_LEFT;
    if (u & RIGHT) o |= WPAD_PRO_BUTTON_RIGHT;
    if (u & L) o |= WPAD_PRO_TRIGGER_L;
    if (u & R) o |= WPAD_PRO_TRIGGER_R;
    if (u & ZL) o |= WPAD_PRO_TRIGGER_ZL;
    if (u & ZR) o |= WPAD_PRO_TRIGGER_ZR;
    if (u & PLUS) o |= WPAD_PRO_BUTTON_PLUS;
    if (u & MINUS) o |= WPAD_PRO_BUTTON_MINUS;
    if (u & L3) o |= WPAD_PRO_BUTTON_STICK_L;
    if (u & R3) o |= WPAD_PRO_BUTTON_STICK_R;
    return o;
}

// ---------------------------------------------------- per-source tracking

enum Source { SRC_VPAD = 0, SRC_PRO0 = 1, SRC_COUNT = 5 };

inline uint32_t g_srcHold[SRC_COUNT] = {};
inline float    g_srcLX[SRC_COUNT]   = {};
inline float    g_srcLY[SRC_COUNT]   = {};
inline float    g_srcRX[SRC_COUNT]   = {};
inline float    g_srcRY[SRC_COUNT]   = {};
inline uint32_t g_srcOut[SRC_COUNT]  = {}; // last hold we gave the game (native bits)
inline uint32_t g_srcOurs[SRC_COUNT] = {}; // buttons we injected or hid last time (native bits)

// Edges for the buttons we control. Other buttons keep the game's own
// trigger/release values, so reading several samples never double-counts.
//   ours: buttons injected/hidden now or last time, prev: hold the game saw
inline void fixEdges(uint32_t& trigger, uint32_t& release, uint32_t hold, uint32_t prev, uint32_t ours, bool newest) {
    trigger &= ~ours;
    release &= ~ours;
    if (newest) {
        trigger |= hold & ~prev & ours;
        release |= prev & ~hold & ours;
    }
}

// Combined edge / repeat state for the GUI
inline uint32_t g_prevCombined = 0;
inline uint64_t g_navSince[16] = {};
inline uint64_t g_navLastRepeat[16] = {};
inline bool     g_prevTouch = false;
inline uint64_t g_minusSince = 0;
inline bool     g_minusFired = false;

inline uint32_t stickAsNav(float x, float y) {
    uint32_t o = 0;
    if (y > 0.6f) o |= UP;
    if (y < -0.6f) o |= DOWN;
    if (x < -0.6f) o |= LEFT;
    if (x > 0.6f) o |= RIGHT;
    return o;
}

inline int bitIndex(uint32_t b) {
    int i = 0;
    while (i < 16 && !(b & (1u << i))) i++;
    return i;
}

// Called for every read with the newest sample of one source.
inline void process(int src, uint32_t hold, float lx, float ly, float rx, float ry, bool touched, float tx, float ty) {
    g_srcHold[src] = hold;
    g_srcLX[src]   = lx;
    g_srcLY[src]   = ly;
    g_srcRX[src]   = rx;
    g_srcRY[src]   = ry;

    uint32_t combined = 0;
    float clx = 0, cly = 0, crx = 0, cry = 0;
    for (int i = 0; i < SRC_COUNT; i++) {
        combined |= g_srcHold[i];
        if (fabsf(g_srcLX[i]) > fabsf(clx)) clx = g_srcLX[i];
        if (fabsf(g_srcLY[i]) > fabsf(cly)) cly = g_srcLY[i];
        if (fabsf(g_srcRX[i]) > fabsf(crx)) crx = g_srcRX[i];
        if (fabsf(g_srcRY[i]) > fabsf(cry)) cry = g_srcRY[i];
    }
    g_hold = combined;
    g_lx = clx;
    g_ly = cly;
    g_rx = crx;
    g_ry = cry;

    uint32_t navHeld = (combined & NAV) | stickAsNav(clx, cly);
    uint32_t held    = (combined & ~NAV) | navHeld;
    uint32_t pressed = held & ~g_prevCombined;
    g_prevCombined   = held;

    // key repeat for directions
    uint64_t now    = nowMs();
    uint32_t repeat = 0;
    for (uint32_t b = UP; b <= RIGHT; b <<= 1) {
        int i = bitIndex(b);
        if (pressed & b) {
            g_navSince[i]      = now;
            g_navLastRepeat[i] = now;
        } else if ((held & b) && now - g_navSince[i] > 380 && now - g_navLastRepeat[i] > 85) {
            g_navLastRepeat[i] = now;
            repeat |= b;
        }
    }

    // open / close bind
    bool toggle = false;
    int  bind   = g_bind;
    if (bind == 0) {
        if ((held & MINUS) && (pressed & UP)) toggle = true;
    } else if (bind == 1) {
        if ((held & L3) && (held & R3) && (pressed & (L3 | R3))) toggle = true;
    } else {
        if (held & MINUS) {
            if (pressed & MINUS) {
                g_minusSince = now;
                g_minusFired = false;
            } else if (!g_minusFired && now - g_minusSince > 1000) {
                g_minusFired = true;
                toggle       = true;
            }
        }
    }

    // touch only comes from the GamePad
    // (other sources reuse the GamePad's last touch, so a drag isn't cut off)
    static float lastTx = 0, lastTy = 0;
    bool tapped = false;
    if (src == SRC_VPAD) {
        tapped      = touched && !g_prevTouch;
        g_prevTouch = touched;
        if (touched) { lastTx = tx; lastTy = ty; }
    }
    bool touching = g_prevTouch;
    tx = lastTx;
    ty = lastTy;

    if (toggle) {
        gui::toggle();
        if (!gui::isOpen()) g_waitRelease = true;
        return;
    }
    if (gui::isOpen()) {
        gui::onInput(pressed, held, repeat, tapped, touching, tx, ty);
        if (!gui::isOpen()) g_waitRelease = true;
    }
    if (g_waitRelease && combined == 0 && !g_prevTouch) g_waitRelease = false;
}

// Sprint double tap: forward released, pressed, released, then the user's
// own forward again. Returns the forced stick Y right now, or 2 if none.
inline float sprintTapStickY() {
    uint64_t start = g_sprintTapStart;
    if (start == 0) return 2.0f;
    uint64_t t = nowMs() - start;
    if (t < 60) return 0.0f;
    if (t < 120) return 1.0f;
    if (t < 180) return 0.0f;
    g_sprintTapStart = 0;
    return 2.0f;
}

// Injection only counts while the client keeps ticking (not in menus)
inline Inject currentInjection() {
    if (nowMs() - g_injTime > 250) return Inject{};
    return g_inj;
}

// Movement input for modules (zero while the GUI has the controller)
inline void moveInput(float& fwd, float& right) {
    if (hideFromGame()) {
        fwd = right = 0;
        return;
    }
    fwd   = g_ly;
    right = g_lx;
}

inline bool held(uint32_t b) {
    return !hideFromGame() && (g_hold & b);
}

// ------------------------------------------------------- VPAD (GamePad)

inline VPADTouchData g_lastTouch = {};

inline void onVpad(VPADStatus* buf, int count) {
    if (!buf || count <= 0) return;
    VPADStatus& s = buf[0];

    bool  touched = false;
    float tx = 0, ty = 0;
    if (s.tpNormal.touched && s.tpNormal.validity == VPAD_VALID) {
        VPADTouchData cal;
        VPADGetTPCalibratedPointEx(VPAD_CHAN_0, VPAD_TP_854X480, &cal, &s.tpNormal);
        touched = true;
        tx      = cal.x * (draw::SW / 854.0f);
        ty      = cal.y * (draw::SH / 480.0f);
    }

    process(SRC_VPAD, fromVpad(s.hold), s.leftStick.x, s.leftStick.y, s.rightStick.x, s.rightStick.y, touched, tx, ty);

    uint32_t out = 0;
    if (hideFromGame()) {
        for (int i = 0; i < count; i++) {
            buf[i].hold = buf[i].trigger = buf[i].release = 0;
            buf[i].leftStick.x = buf[i].leftStick.y = 0;
            buf[i].rightStick.x = buf[i].rightStick.y = 0;
            buf[i].tpNormal.touched = buf[i].tpFiltered1.touched = buf[i].tpFiltered2.touched = 0;
        }
        g_srcOut[SRC_VPAD]  = 0;
        g_srcOurs[SRC_VPAD] = 0;
        return;
    }

    Inject   inj    = currentInjection();
    float    tapY   = sprintTapStickY();
    uint32_t prev   = g_srcOut[SRC_VPAD];
    uint32_t mask   = toVpad(inj.mask), add = toVpad(inj.hold);
    uint32_t ours   = mask | add | g_srcOurs[SRC_VPAD];
    for (int i = 0; i < count; i++) {
        VPADStatus& b = buf[i];
        uint32_t h    = (b.hold & ~mask) | add;
        if (i == 0) out = h;
        fixEdges(b.trigger, b.release, h, prev, ours, i == 0);
        b.hold = h;
        if (inj.setLX) b.leftStick.x = inj.lx;
        if (inj.setLY) b.leftStick.y = inj.ly;
        if (tapY < 1.5f) b.leftStick.y = tapY;
        if (inj.zeroRX) b.rightStick.x = 0;
        if (inj.zeroRY) b.rightStick.y = 0;
    }
    g_srcOut[SRC_VPAD]  = out;
    g_srcOurs[SRC_VPAD] = mask | add;
}

// ------------------------------------------------- KPAD (Pro Controller)

inline void onKpad(int chan, KPADStatus* data, int count) {
    if (!data || count <= 0 || chan < 0 || chan > 3) return;
    int src = SRC_PRO0 + chan;
    KPADStatus& s = data[0];
    if (s.extensionType != WPAD_EXT_PRO_CONTROLLER) {
        g_srcHold[src] = 0;
        g_srcLX[src] = g_srcLY[src] = g_srcRX[src] = g_srcRY[src] = 0;
        return;
    }

    process(src, fromPro(s.pro.hold), s.pro.leftStick.x, s.pro.leftStick.y, s.pro.rightStick.x, s.pro.rightStick.y, false, 0, 0);

    if (hideFromGame()) {
        for (int i = 0; i < count; i++) {
            if (data[i].extensionType != WPAD_EXT_PRO_CONTROLLER) continue;
            data[i].pro.hold = data[i].pro.trigger = data[i].pro.release = 0;
            data[i].pro.leftStick.x = data[i].pro.leftStick.y = 0;
            data[i].pro.rightStick.x = data[i].pro.rightStick.y = 0;
        }
        g_srcOut[src]  = 0;
        g_srcOurs[src] = 0;
        return;
    }

    Inject   inj  = currentInjection();
    float    tapY = sprintTapStickY();
    uint32_t prev = g_srcOut[src];
    uint32_t mask = toPro(inj.mask), add = toPro(inj.hold);
    uint32_t ours = mask | add | g_srcOurs[src];
    uint32_t out  = prev;
    for (int i = 0; i < count; i++) {
        if (data[i].extensionType != WPAD_EXT_PRO_CONTROLLER) continue;
        auto& p    = data[i].pro;
        uint32_t h = (p.hold & ~mask) | add;
        if (i == 0) out = h;
        fixEdges(p.trigger, p.release, h, prev, ours, i == 0);
        p.hold = h;
        if (inj.setLX) p.leftStick.x = inj.lx;
        if (inj.setLY) p.leftStick.y = inj.ly;
        if (tapY < 1.5f) p.leftStick.y = tapY;
        if (inj.zeroRX) p.rightStick.x = 0;
        if (inj.zeroRY) p.rightStick.y = 0;
    }
    g_srcOut[src]  = out;
    g_srcOurs[src] = mask | add;
}

// Called at the end of every client tick: publish what modules asked for.
inline void publishInjection() {
    g_inj     = g_injNext;
    g_injNext = {};
    g_injTime = nowMs();
}

} // namespace input
} // namespace cl
