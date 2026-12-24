#pragma once

// ---------------------------------------------------------------------------
// Small helpers for the client. Everything is header-only because CodeLib is
// built as one translation unit.
// ---------------------------------------------------------------------------

#include <stdarg.h>

namespace cl {

// ------------------------------------------------------------------ strings

// Wide strings are 16-bit here (-fshort-wchar, like the game). newlib's wide
// functions assume 32-bit wchar_t, so they are never used: text is formatted
// as char and widened by hand.

// Value of the first word of a real game wstring (see initStrings()).
inline uint32_t g_wstrHeader = 0;

// A wstring laid out exactly like the game's (CodeLib's mstd::wstring) that
// never allocates. Lets us hand text to game functions (Font, chat) every
// frame without leaking game memory. Only for functions that read the string.
struct WStr {
    uint32_t header;
    wchar_t  sso[8];
    wchar_t* ptr;
    uint32_t length;
    uint32_t capacity;
    wchar_t  buf[160];

    WStr() { set(""); }
    explicit WStr(const char* s) { set(s); }

    void set(const char* s) {
        uint32_t n = 0;
        while (s && s[n] && n < 159) {
            buf[n] = (wchar_t) (unsigned char) s[n];
            n++;
        }
        buf[n] = 0;
        finish(n);
    }

    void setW(const wchar_t* s, uint32_t max = 159) {
        uint32_t n = 0;
        while (s && s[n] && n < max && n < 159) {
            buf[n] = s[n];
            n++;
        }
        buf[n] = 0;
        finish(n);
    }

    void append(const char* s) {
        uint32_t n = length;
        while (s && *s && n < 159) buf[n++] = (wchar_t) (unsigned char) *s++;
        buf[n] = 0;
        finish(n);
    }

    void appendW(const wchar_t* s, uint32_t max = 159) {
        uint32_t n = length;
        uint32_t i = 0;
        while (s && s[i] && i < max && n < 159) buf[n++] = s[i++];
        buf[n] = 0;
        finish(n);
    }

    void finish(uint32_t n) {
        header = g_wstrHeader;
        length = n;
        if (n <= 7) {
            memcpy(sso, buf, (n + 1) * sizeof(wchar_t));
            ptr      = nullptr;
            capacity = 7;
        } else {
            ptr      = buf;
            capacity = n;
        }
    }

    const mstd::wstring& ws() const {
        return *reinterpret_cast<const mstd::wstring*>(this);
    }
};

// printf into a char buffer
inline void fmt(char* out, int size, const char* f, ...) {
    va_list args;
    va_start(args, f);
    vsnprintf(out, size, f, args);
    va_end(args);
}

// Reads a game wstring defensively. Layout (RPX): text inline at +0x4 while
// the capacity (+0x1C) is below 8, otherwise in the buffer at +0x14. The
// capacity decides, not the length (a shrunk string keeps its buffer).
inline bool validHeapPtr(const void* p) {
    uint32_t a = (uint32_t) p;
    return a >= 0x10000000u && a < 0x50000000u && (a & 1) == 0;
}

inline int readGameWString(const mstd::wstring& s, wchar_t* out, int max) {
    out[0] = 0;
    uint32_t len = s.length;
    uint32_t cap = s.length2;
    if (len == 0 || len > 256 || cap < len || cap > 0x100000) return 0;
    const wchar_t* src = (cap >= 8) ? s.pointer : s.str;
    if (cap >= 8 && !validHeapPtr(src)) return 0;
    int n = 0;
    while (n < (int) len && n < max - 1 && src[n]) {
        out[n] = src[n];
        n++;
    }
    out[n] = 0;
    return n;
}

inline void wideToChar(const wchar_t* in, char* out, int max) {
    int n = 0;
    while (in && in[n] && n < max - 1) {
        wchar_t c = in[n];
        out[n]    = (c < 0x80) ? (char) c : '?';
        n++;
    }
    out[n] = 0;
}

// UTF-8 encode a game wide string (wchar_t is a 32-bit code point on this
// target), so non-Latin gamertags survive into a text file instead of becoming
// '?'. Returns the number of bytes written.
inline int wideToUtf8(const wchar_t* in, char* out, int max) {
    int o = 0;
    for (int i = 0; in && in[i]; i++) {
        uint32_t cp = (uint32_t) in[i];
        if (cp < 0x80) {
            if (o + 1 >= max) break;
            out[o++] = (char) cp;
        } else if (cp < 0x800) {
            if (o + 2 >= max) break;
            out[o++] = (char) (0xC0 | (cp >> 6));
            out[o++] = (char) (0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            if (o + 3 >= max) break;
            out[o++] = (char) (0xE0 | (cp >> 12));
            out[o++] = (char) (0x80 | ((cp >> 6) & 0x3F));
            out[o++] = (char) (0x80 | (cp & 0x3F));
        } else {
            if (o + 4 >= max) break;
            out[o++] = (char) (0xF0 | (cp >> 18));
            out[o++] = (char) (0x80 | ((cp >> 12) & 0x3F));
            out[o++] = (char) (0x80 | ((cp >> 6) & 0x3F));
            out[o++] = (char) (0x80 | (cp & 0x3F));
        }
    }
    out[o] = 0;
    return o;
}

inline bool wideEq(const wchar_t* a, const wchar_t* b) {
    if (!a || !b) return false;
    int i = 0;
    while (a[i] && b[i]) {
        if (a[i] != b[i]) return false;
        i++;
    }
    return a[i] == b[i];
}

// -------------------------------------------------------------------- math

constexpr float PI_F = 3.14159265358979f;

inline float toRad(float deg) { return deg * (PI_F / 180.0f); }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int   clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int   floorToInt(double v) {
    int i = (int) v;
    return (v < (double) i) ? i - 1 : i;
}

// --------------------------------------------------------------------- time

inline uint64_t nowMs() {
    return (uint64_t) OSTicksToMilliseconds(OSGetTime());
}

// HH:MM or HH:MM:SS of the console's clock
inline void timeString(char* out, int size, bool seconds) {
    OSCalendarTime ct;
    OSTicksToCalendarTime(OSGetTime(), &ct);
    if (seconds) fmt(out, size, "%02d:%02d:%02d", ct.tm_hour, ct.tm_min, ct.tm_sec);
    else         fmt(out, size, "%02d:%02d", ct.tm_hour, ct.tm_min);
}

// ------------------------------------------------------------ notifications
// VibeClient draws its own notification cards (notif::draw, in hooks.h) instead
// of using Aroma's notification box, so they match the client's look.
inline bool g_notifOk = false; // kept for the (now unused) Aroma lib init

namespace notif {

constexpr int      MAX      = 6;
constexpr uint64_t LIFETIME = 4000; // ms on screen before it fades out

struct Item {
    char     title[20];
    char     msg[112];
    uint64_t born;
    bool     error;
    bool     used;
};
inline Item g_items[MAX] = {};
inline int  g_head = 0;

inline void copyStr(char* dst, const char* src, int cap) {
    int i = 0;
    for (; src && src[i] && i < cap - 1; i++) dst[i] = src[i];
    dst[i] = 0;
}

inline bool streq(const char* a, const char* b) {
    for (int i = 0;; i++) {
        if (a[i] != b[i]) return false;
        if (!a[i]) return true;
    }
}

inline void push(const char* title, const char* msg, bool error) {
    const char* t   = (title && title[0]) ? title : "VibeClient";
    const char* m   = msg ? msg : "";
    uint64_t    now = nowMs();
    // Anti-flicker: code that notifies every tick (e.g. WorldEdit while a tool is
    // held) would otherwise stack a new card each frame. Collapse a repeat of the
    // same text, or any push within 120ms of the last, into the most recent card
    // and just refresh it in place.
    int   last = (g_head - 1 + MAX) % MAX;
    Item& prev = g_items[last];
    bool  fresh = prev.used && (now - prev.born) < LIFETIME;
    bool  same  = fresh && prev.error == error && streq(prev.title, t) && streq(prev.msg, m);
    bool  burst = fresh && (now - prev.born) < 120;
    Item& it = (same || burst) ? prev : g_items[g_head];
    if (!(same || burst)) g_head = (g_head + 1) % MAX;
    copyStr(it.title, t, sizeof(it.title));
    copyStr(it.msg, m, sizeof(it.msg));
    it.born  = now;
    it.error = error;
    it.used  = true;
}

// "Module: text" becomes title "Module" + message "text" for a tidy card.
inline void pushSplit(const char* msg, bool error) {
    if (!msg) { push(error ? "Error" : "VibeClient", "", error); return; }
    const char* sep = nullptr;
    for (const char* s = msg; *s && s[1]; s++)
        if (s[0] == ':' && s[1] == ' ') { sep = s; break; }
    int tl = sep ? (int) (sep - msg) : 0;
    if (sep && tl > 0 && tl < 19) {
        char t[20];
        for (int i = 0; i < tl; i++) t[i] = msg[i];
        t[tl] = 0;
        push(t, sep + 2, error);
    } else {
        push(error ? "Error" : "VibeClient", msg, error);
    }
}

} // namespace notif

inline void notify(const char* msg)      { notif::pushSplit(msg, false); }
inline void notifyError(const char* msg) { notif::pushSplit(msg, true); }

} // namespace cl
