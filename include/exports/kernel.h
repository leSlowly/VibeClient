#pragma once

#include <code/tcpgecko.h>

EXPORT_DECL(void, DCFlushRange, const void* addr, uint32_t length);
EXPORT_DECL(void*, OSEffectiveToPhysical, const void*);
EXPORT_DECL(void, OSFatal, const char *msg);

// Wii U port: Cemu/TCPGecko syscall 0x2500 replaced with Aroma's KernelModule.
void SC0x25_KernelCopyData(unsigned int addr, unsigned int src, unsigned int len) {
    KernelCopyData(addr, src, len);
}

void InitKernelFunctionPointers() {
    uint32_t coreinit_handle;
    uint32_t* funcPointer = 0;
    OSDynLoad_Acquire("coreinit.rpl", &coreinit_handle);
    OS_FIND_EXPORT(coreinit_handle, DCFlushRange);
    OS_FIND_EXPORT(coreinit_handle, OSEffectiveToPhysical);
    OS_FIND_EXPORT(coreinit_handle, OSFatal);
}

// Wii U port: all writes go through cl_port::write32 (KernelCopyData + cache flush)
void kernelCopyData(unsigned char* destinationBuffer, unsigned char* sourceBuffer, unsigned int length) {
    uint32_t dst = (uint32_t) destinationBuffer;
    for (unsigned int i = 0; i + 4 <= length; i += 4) {
        uint32_t v;
        memcpy(&v, sourceBuffer + i, 4);
        cl_port::write32(dst + i, v);
    }
}

void kernelCopyInt(unsigned char* destinationBuffer, unsigned char* sourceBuffer, unsigned int length) {
    kernelCopyData(destinationBuffer, sourceBuffer, length);
}

void writeKernelMemory(const void* address, uint32_t value) {
    cl_port::write32((uint32_t) address, value);
}
