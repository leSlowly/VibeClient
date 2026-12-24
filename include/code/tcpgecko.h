#pragma once

#include <inttypes.h>

#include "wiiu_port.h"
#include "export_renames.h"

#define EXPORT_DECL(res, func, ...) res(*func)(__VA_ARGS__) = 0;
#define EXPORT_VAR(type, var)       type var;

EXPORT_DECL(int, OSDynLoad_Acquire, const char* rpl, uint32_t* handle);
EXPORT_DECL(int, OSDynLoad_FindExport, uint32_t handle, int isData, const char* symbol, void* address);

#define EXPORT_FUNC_WRITE(func, val) *(uint32_t*)(((uint32_t)&func) + 0) = (uint32_t)val
#define OS_FIND_EXPORT(handle, func) funcPointer = 0;                                      \
                                     OSDynLoad_FindExport(handle, 0, #func, &funcPointer); \
                                     EXPORT_FUNC_WRITE(func, funcPointer);

// Wii U port: Cemu version read OSDynLoad out of the game's import stubs
// (Cemu-specific). On console we simply use wut's real functions.
void InitTCPGecko() {
    OSDynLoad_Acquire    = (int(*)(const char*, uint32_t*))            cl_port::realAcquire();
    OSDynLoad_FindExport = (int(*)(uint32_t, int, const char*, void*)) cl_port::realFindExport();
}
