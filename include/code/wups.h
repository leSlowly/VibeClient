#pragma once

// CodeLib's own hook system (not the real WUPS!), ported to the Wii U.
//
// Plugin code is too far away from the game code for a direct branch, so
// every jump from the game into the plugin goes through Aroma's
// FunctionPatcher module (cl_port::fpPatch), which keeps its jump stubs in
// low memory that the game can reach with an absolute branch.
//
//   REPLACE(addr, name)     replace a whole function (addr = function start)
//   HOOK(addr, func, off)   addr must be a call (bctrl/bl); func runs right after the
//                           call returns (r3 = its return value). The patch
//                           itself sits at addr + 4.
//   writeMem(addr, value)   patch a single instruction / word (via kernel)

#include "mem.h"
#include <xf/Vector.h>

void writeMem(uint32_t addr, uint32_t value) {
    cl_port::write32(addr, value);
}

uint32_t branchTo(uint32_t origin, void* to) {
    uint32_t b = cl_port::makeBranch(origin, (uint32_t) to);
    if (b == 0) cl_port::fail("branch target out of range");
    return b;
}

// ---------------------------------------------------------------------------
// HOOK
// ---------------------------------------------------------------------------
#define CL_MAX_HOOKS 128
const int MaxTest = CL_TRAMP_WORDS;
int __test_index  = 0;
#define instructionBuffer cl_tramp_buf

extern "C" {
    // FunctionPatcher writes the "run the replaced instruction, then continue
    // at addr + 8" trampoline address of each hook in here.
    uint32_t cl_hook_real[CL_MAX_HOOKS];
}
static int sHookCount = 0;

static bool reserveWords(int count) {
    if (__test_index + count > MaxTest) {
        cl_port::fail("trampoline buffer full");
        return false;
    }
    return true;
}

#define DECL_HOOK(func, ...) \
    void hook_##func(__VA_ARGS__)

void _TEST(uint32_t addr, uint32_t funcPtr, int offset) {
    uint32_t call = cl_port::read32(addr);
    bool isCall   = (call == 0x4E800421) || ((call >> 26) == 18 && (call & 1)); // bctrl or bl
    if (!isCall) {
        cl_port::fail("HOOK: target is not a call (wrong game version?)");
        return;
    }
    uint32_t next = cl_port::read32(addr + 4);
    if (offset == 0) {
        // The instruction after the call gets moved into FunctionPatcher's
        // trampoline. It must not be PC-relative or read CTR.
        if (cl_port::isRelativeBranch(next) || (next & 0xFC1FFFFF) == 0x7C0902A6) {
            cl_port::fail("HOOK: instruction after bctrl can't be moved");
            return;
        }
    }
    if (sHookCount >= CL_MAX_HOOKS) {
        cl_port::fail("HOOK: too many hooks");
        return;
    }
    if (!reserveWords(8)) return;

    uint32_t* slot = &cl_hook_real[sHookCount++];
    *slot          = 0;
    uint32_t stub  = (uint32_t) &instructionBuffer[__test_index];

    // Entered from FunctionPatcher with r11/CTR/cr0 clobbered, which are all
    // dead right after a call returns.
    writeMem(stub + 0x00, 0x3D800000 | (funcPtr >> 16));        // lis   r12, hook@h
    writeMem(stub + 0x04, 0x618C0000 | (funcPtr & 0xFFFF));     // ori   r12, r12, hook@l
    writeMem(stub + 0x08, 0x7D8903A6);                          // mtctr r12
    writeMem(stub + 0x0C, 0x4E800421);                          // bctrl (hook)
    if (offset == 0) {
        uint32_t s  = (uint32_t) slot;
        uint32_t ha = ((s + 0x8000) >> 16) & 0xFFFF;
        writeMem(stub + 0x10, 0x3D800000 | ha);                 // lis   r12, slot@ha
        writeMem(stub + 0x14, 0x818C0000 | (s & 0xFFFF));       // lwz   r12, slot@l(r12)
        writeMem(stub + 0x18, 0x7D8903A6);                      // mtctr r12
        writeMem(stub + 0x1C, 0x4E800420);                      // bctr -> moved instruction, then addr + 8
    } else {
        cl_port::writeFarJump(stub + 0x10, addr + 0x4 + offset); // skip `offset` bytes
    }
    __test_index += 8;

    cl_port::fpPatch(addr + 4, stub, slot);
}

#define HOOK(addr, func, offset) \
    _TEST(addr, (uint32_t) hook_##func, offset);

// ---------------------------------------------------------------------------
// REPLACE
// ---------------------------------------------------------------------------
// Call real_<name>(...) inside my_<name> to run the original function.
#define REPLACE(sAddr, name) REPLACE_EX(sAddr, name, 0)
#define REPLACE_EX(sAddr, name, ins_list) \
    cl_port::fpPatch((uint32_t) (sAddr), (uint32_t) &(my_##name), (uint32_t*) &(real_##name));

#undef DECL_FUNCTION // the real WUPS / FunctionPatcher define their own; CodeLib uses this one
#define DECL_FUNCTION(res, name, ...)      \
    res (*real_##name)(__VA_ARGS__) = 0;   \
    res my_##name(__VA_ARGS__)

// ---------------------------------------------------------------------------
// replaceInstructions: not supported on console. The jump into the plugin
// clobbers r11/CTR/cr0, which can be live at an arbitrary instruction.
// Use HOOK on a nearby bctrl, or REPLACE the whole function instead.
// ---------------------------------------------------------------------------
void replaceInstructions(uint32_t addr, xf::Vector<uint32_t> _instructions) {
    (void) addr;
    (void) _instructions;
    cl_port::fail("replaceInstructions is not supported on Wii U");
}

void InitWups() {
}

// Call on every application start, before any HOOK/REPLACE.
void cl_wups_reset() {
    __test_index         = 0;
    sHookCount           = 0;
    cl_port::g_errors    = 0;
    cl_port::g_lastError = nullptr;
}
