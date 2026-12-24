#pragma once

// ---------------------------------------------------------------------------
// Crash trace: writes each step the first time it runs (per game launch) to
// sd:/wiiu/vibeclient_log.txt, closing the file after every line so it survives a
// crash. The last "enter" line without a matching "done" is where it died.
// ---------------------------------------------------------------------------

#include <coreinit/time.h>
#include <cstdio>
#include <cstdint>

namespace cl {

inline volatile uint32_t g_traceGen   = 1;    // bumped on every game launch
inline volatile bool     g_traceFresh = true; // next write starts a new file
inline volatile bool     g_traceOn    = true;

inline void traceWrite(const char* a, const char* b = nullptr, const char* c = nullptr) {
    if (!g_traceOn) return;
    FILE* f = fopen("fs:/vol/external01/wiiu/vibeclient_log.txt", g_traceFresh ? "w" : "a");
    if (!f) return;
    g_traceFresh = false;
    uint32_t ms  = (uint32_t) OSTicksToMilliseconds(OSGetTime());
    fprintf(f, "%10u  %s%s%s\n", (unsigned) ms, a, b ? b : "", c ? c : "");
    fflush(f);
    fclose(f);
}

} // namespace cl

// Logs this line once per game launch.
#define CL_TRACE(msg)                               \
    do {                                            \
        static uint32_t _clTraceGen = 0;            \
        if (_clTraceGen != cl::g_traceGen) {        \
            _clTraceGen = cl::g_traceGen;           \
            cl::traceWrite(msg);                    \
        }                                           \
    } while (0)
