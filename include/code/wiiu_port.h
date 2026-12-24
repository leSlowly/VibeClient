#pragma once

// ---------------------------------------------------------------------------
// Wii U (Aroma) port layer for CodeLib.
//
// Everything CodeLib did with Cemu-only tricks goes through here:
//   * DPTR():        Cemu data pointers -> console data pointers (+0x502200)
//   * write32():     writes to code memory via KernelModule (KernelCopyData)
//   * makeBranch():  relative branch, or absolute branch if out of range
//   * cl_tramp_buf:  executable trampoline memory inside the plugin's .text
//
// This header must be included BEFORE any CodeLib header (they rename
// OS function names with macros, see code/export_renames.h).
// ---------------------------------------------------------------------------

#include <stdint.h>
#include <string.h>

#include <coreinit/cache.h>
#include <coreinit/dynload.h>
#include <coreinit/memorymap.h>
#include <kernel/kernel.h>
#include <function_patcher/function_patching.h>

#ifdef CEMU
    #define DPTR(x) ((uint32_t) (x))
#else
    #define DPTR(x) ((uint32_t) (x) + 0x502200u)
#endif

// 16 KB of executable memory for hook stubs and REPLACE trampolines.
// It lives in .text, so it is executable; it is written via the kernel.
asm(".section .text.cl_tramp,\"ax\",@progbits\n"
    ".balign 32\n"
    ".globl cl_tramp_buf\n"
    "cl_tramp_buf:\n"
    ".space 0x4000\n"
    ".previous\n");
extern "C" uint32_t cl_tramp_buf[];
#define CL_TRAMP_WORDS (0x4000 / 4)

namespace cl_port {
    // true while Minecraft is the running application
    inline volatile bool g_inGame = false;

    // number of failed patches since the last application start
    inline int         g_errors    = 0;
    inline const char* g_lastError = nullptr;

    inline void fail(const char* why) {
        g_errors++;
        g_lastError = why;
    }

    inline bool isCode(uint32_t addr) {
        return addr < 0x10000000;
    }

    // Write one word anywhere. Code memory is read-only for user mode, so
    // it goes through KernelCopyData with physical addresses.
    // Set by main.cpp: logs every code write to the SD log, so a crash shows the step.
    inline void (*g_portTrace)(const char*, const char*, const char*) = nullptr;
    inline void portTrace(const char* step, uint32_t a, uint32_t b) {
        if (!g_portTrace) return;
        char buf[48];
        __builtin_snprintf(buf, sizeof(buf), "%08X %08X", (unsigned) a, (unsigned) b);
        g_portTrace("write32: ", step, buf);
    }

    inline void write32(uint32_t addr, uint32_t value) {
        if (!isCode(addr)) {
            *(volatile uint32_t*) addr = value;
            DCFlushRange((void*) addr, 4);
            return;
        }

        static uint32_t buf[8] __attribute__((aligned(0x20)));
        buf[0] = value;
        DCFlushRange(buf, 4);

        portTrace("start (addr value)", addr, value);
        uint32_t dst = OSEffectiveToPhysical(addr);
        uint32_t src = OSEffectiveToPhysical((uint32_t) buf);
        portTrace("phys (dst src)", dst, src);
        if (dst == 0 || src == 0) {
            fail("OSEffectiveToPhysical failed");
            return;
        }

        // Code pages are only touched by the kernel copy: no user-mode data
        // access (load / dcbf) on game code, which faults on hardware.
        KernelCopyData(dst, src, 4);
        portTrace("copied", dst, src);
        ICInvalidateRange((void*) addr, 4);
        portTrace("done", addr, 0);
    }

    // Plain load: reading game code works on hardware (v0.7 booted with this).
    inline uint32_t read32(uint32_t addr) {
        return *(volatile uint32_t*) addr;
    }

    // b / bl from `from` to `to`. Falls back to an absolute branch (ba / bla)
    // for targets below 0x02000000. Returns 0 if neither reaches.
    inline uint32_t makeBranch(uint32_t from, uint32_t to, bool link = false) {
        int32_t rel = (int32_t) (to - from);
        if (rel >= -0x2000000 && rel < 0x2000000) {
            return 0x48000000u | ((uint32_t) rel & 0x03FFFFFCu) | (link ? 1u : 0u);
        }
        if (to < 0x02000000u) {
            return 0x48000002u | (to & 0x03FFFFFCu) | (link ? 1u : 0u);
        }
        return 0;
    }

    // 4 words: lis r12 / ori r12 / mtctr r12 / bctr. Clobbers r12 and CTR,
    // which are volatile at every place CodeLib uses this.
    inline uint32_t writeFarJump(uint32_t at, uint32_t to) {
        write32(at + 0x0, 0x3D800000u | (to >> 16));
        write32(at + 0x4, 0x618C0000u | (to & 0xFFFFu));
        write32(at + 0x8, 0x7D8903A6u);
        write32(at + 0xC, 0x4E800420u);
        return 4;
    }

    // Is this instruction PC-relative (can't be copied to a trampoline)?
    inline bool isRelativeBranch(uint32_t ins) {
        uint32_t op = ins >> 26;
        bool aa = (ins >> 1) & 1;
        return (op == 18 || op == 16) && !aa;
    }

    // ---------------------------------------------------------------------
    // FunctionPatcher (Aroma module). It places its jump stubs below
    // 0x02000000, so game code can always reach them with an absolute branch.
    // Plugin code is too far away for a direct branch.
    // ---------------------------------------------------------------------
    inline bool                  g_fpOk = false;
    inline PatchedFunctionHandle g_handles[256];
    inline int                   g_handleCount = 0;

    // Patch `addr` so it jumps to `replaceAddr`. FunctionPatcher writes the
    // address of a "call the original" trampoline into *realPtr.
    // The jump clobbers r11, CTR and cr0.
    inline bool fpPatch(uint32_t addr, uint32_t replaceAddr, uint32_t* realPtr) {
        if (!g_fpOk) {
            fail("FunctionPatcher module not available");
            return false;
        }
        if (g_handleCount >= (int) (sizeof(g_handles) / sizeof(g_handles[0]))) {
            fail("too many patches");
            return false;
        }

        function_replacement_data_t d;
        memset(&d, 0, sizeof(d));
        d.version                    = FUNCTION_REPLACEMENT_DATA_STRUCT_VERSION;
        d.type                       = FUNCTION_PATCHER_REPLACE_BY_LIB_OR_ADDRESS;
        d.physicalAddr               = OSEffectiveToPhysical(addr);
        d.virtualAddr                = addr;
        d.replaceAddr                = replaceAddr;
        d.replaceCall                = realPtr;
        d.targetProcess              = FP_TARGET_PROCESS_GAME;
        d.ReplaceInRPL.function_name = "VibeClient";
        d.ReplaceInRPL.library       = LIBRARY_OTHER;

        if (d.physicalAddr == 0) {
            fail("OSEffectiveToPhysical failed");
            return false;
        }

        PatchedFunctionHandle handle = 0;
        bool patched                 = false;
        if (FunctionPatcher_AddFunctionPatch(&d, &handle, &patched) != FUNCTION_PATCHER_RESULT_SUCCESS) {
            fail("FunctionPatcher: AddFunctionPatch failed");
            return false;
        }
        g_handles[g_handleCount++] = handle;
        if (!patched) fail("FunctionPatcher: patch registered but not applied");
        return true;
    }

    // Bumped by fpRemoveAll, so code that keeps its own handles knows they're gone.
    inline volatile uint32_t g_fpGen = 1;

    // Like fpPatch, but returns the handle so the patch can be removed alone.
    inline PatchedFunctionHandle fpPatchH(uint32_t addr, uint32_t replaceAddr, uint32_t* realPtr) {
        int before = g_handleCount;
        if (!fpPatch(addr, replaceAddr, realPtr) || g_handleCount == before) return 0;
        return g_handles[g_handleCount - 1];
    }

    inline void fpRemoveOne(PatchedFunctionHandle h) {
        if (!h) return;
        FunctionPatcher_RemoveFunctionPatch(h);
        for (int i = 0; i < g_handleCount; i++) {
            if (g_handles[i] == h) {
                g_handles[i] = g_handles[--g_handleCount];
                break;
            }
        }
    }

    // Patches survive app switches, so they must be removed when Minecraft ends.
    inline void fpRemoveAll() {
        for (int i = 0; i < g_handleCount; i++) {
            FunctionPatcher_RemoveFunctionPatch(g_handles[i]);
        }
        g_handleCount = 0;
        g_fpGen++;
    }

    // The real OSDynLoad functions from wut, grabbed before CodeLib renames them.
    inline void* realAcquire()    { return (void*) &OSDynLoad_Acquire; }
    inline void* realFindExport() { return (void*) &OSDynLoad_FindExport; }
}
