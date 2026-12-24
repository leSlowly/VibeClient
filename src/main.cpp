// VibeClient: a client for Minecraft: Wii U Edition, built on CodeLib (david.xf)
// ported from Cemu to a real Wii U as an Aroma plugin.
//
// Open the menu in game with Minus + D-Pad Up (changeable under Client >
// ClickGUI). Modules live in src/client/modules/.

// 1) wut / WUPS / std headers FIRST. CodeLib renames OS function names with
//    macros (code/export_renames.h), so nothing may be included after it
//    that declares those names.
#include <wups.h>
#include <coreinit/mutex.h>
#include <coreinit/systeminfo.h>
#include <coreinit/time.h>
#include <coreinit/title.h>
#include <notifications/notifications.h>
#include <padscore/kpad.h>
#include <padscore/wpad.h>
#include <vpad/input.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

// 2) the port layer
#include <code/wiiu_port.h>
#include "client/trace.h"

WUPS_PLUGIN_NAME("VibeClient");
WUPS_PLUGIN_DESCRIPTION("Client for Minecraft: Wii U Edition. In game: Minus + D-Pad Up");
WUPS_PLUGIN_VERSION("v0.74");
WUPS_PLUGIN_AUTHOR("leSlowly");
WUPS_PLUGIN_LICENSE("GPL");
WUPS_USE_STORAGE("mcwiiu"); // old key kept so saved settings survive the rename
WUPS_USE_WUT_DEVOPTAB();

// 3) Hooks on system libraries (WUPS handles these). They only call into the
//    client code, which is defined further down.
void _main();
void cl_reportErrors();
void cl_onVpad(VPADStatus* buffers, int count);
void cl_onKpad(int chan, KPADStatus* data, int count);

static bool          sIsMinecraft = false;
static bool          sEntryDone   = false;
static uint32_t      sFrames      = 0;

#define CL_START_AFTER_FRAMES 60

// The game calls this once per frame: start CodeLib a moment after launch.
DECL_FUNCTION(void, GX2SwapScanBuffers, void) {
    real_GX2SwapScanBuffers();
    if (!sIsMinecraft || sEntryDone) return;
    if (++sFrames < CL_START_AFTER_FRAMES) return;
    sEntryDone        = true;
    cl_port::g_inGame = true; // the game is running now, its allocator is usable
    cl_port::g_portTrace = [](const char* a, const char* b, const char* c) { cl::traceWrite(a, b, c); };
    cl::traceWrite("VibeClient v0.74: starting CodeLib");
    _main();
}
WUPS_MUST_REPLACE_FOR_PROCESS(GX2SwapScanBuffers, WUPS_LOADER_LIBRARY_GX2, GX2SwapScanBuffers, WUPS_FP_TARGET_PROCESS_GAME);

// GamePad
DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus* buffers, uint32_t count, VPADReadError* error) {
    int32_t res = real_VPADRead(chan, buffers, count, error);
    if (sIsMinecraft && sEntryDone && chan == VPAD_CHAN_0 && res > 0 && (!error || *error == VPAD_READ_SUCCESS)) {
        cl_onVpad(buffers, res);
    }
    return res;
}
WUPS_MUST_REPLACE_FOR_PROCESS(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead, WUPS_FP_TARGET_PROCESS_GAME);

// Pro Controller
DECL_FUNCTION(int32_t, KPADReadEx, KPADChan chan, KPADStatus* data, uint32_t count, KPADError* error) {
    int32_t res = real_KPADReadEx(chan, data, count, error);
    if (sIsMinecraft && sEntryDone && res > 0) cl_onKpad((int) chan, data, res);
    return res;
}
WUPS_MUST_REPLACE_FOR_PROCESS(KPADReadEx, WUPS_LOADER_LIBRARY_PADSCORE, KPADReadEx, WUPS_FP_TARGET_PROCESS_GAME);

DECL_FUNCTION(int32_t, KPADRead, KPADChan chan, KPADStatus* data, uint32_t count) {
    int32_t res = real_KPADRead(chan, data, count);
    if (sIsMinecraft && sEntryDone && res > 0) cl_onKpad((int) chan, data, res);
    return res;
}
WUPS_MUST_REPLACE_FOR_PROCESS(KPADRead, WUPS_LOADER_LIBRARY_PADSCORE, KPADRead, WUPS_FP_TARGET_PROCESS_GAME);

// 4) CodeLib
#include <code/code.h>
#include <minecraft/mc.h>
#include <xf/DrawHelper.h>

// 5) The client
#include "client/util.h"
#include "client/game.h"
#include "client/render.h"
#include "client/sky.h"
#include "client/input.h"
#include "client/module.h"
#include "client/core.h"
#include "client/blocklist.h"
#include "client/whitelist.h"
#include "client/modules/movement.h"
#include "client/modules/player.h"
#include "client/modules/combat.h"
#include "client/modules/world.h"
#include "client/modules/hiddenitems.h"
#include "client/modules/render.h"
#include "client/modules/misc.h"
#include "client/modules/client.h"
#include "client/modules/patches.h"
#include "client/modules/patches_b1.h"
#include "client/modules/kits.h"
#include "client/modules/games.h"
#include "client/modules/pvp.h"
#include "client/modules/worldedit.h"
#include "client/modules/opkit.h"
#include "client/gui.h"
#include "client/hooks.h"

// HomeButtonUnlock: never let the game lock the HOME menu while the module is
// on (the game passes FALSE to disable it in online worlds).
DECL_FUNCTION(void, OSEnableHomeButtonMenu, BOOL enable) {
    if (cl::mods::g_homeButton.enabled) enable = TRUE;
    real_OSEnableHomeButtonMenu(enable);
}
WUPS_MUST_REPLACE_FOR_PROCESS(OSEnableHomeButtonMenu, WUPS_LOADER_LIBRARY_COREINIT, OSEnableHomeButtonMenu,
                             WUPS_FP_TARGET_PROCESS_GAME);

void cl_onVpad(VPADStatus* buffers, int count) {
    cl::input::onVpad(buffers, count);
}

void cl_onKpad(int chan, KPADStatus* data, int count) {
    cl::input::onKpad(chan, data, count);
}

// ---------------------------------------------------------------------------
// Setup thread (started from inside the game)
// ---------------------------------------------------------------------------
int c_main(void*) {
    cl::traceWrite("setup thread running");
    code::init();
    cl::traceWrite("code::init done");
    cl::initStrings();
    cl::traceWrite("initStrings done");
    cl::installHooks();
    cl::mods::syncPatches();
    cl_reportErrors();
    cl::traceWrite("setup done");
    return 0;
}

void _main() {
    mc::C4JThreadImpl* thread = new mc::C4JThreadImpl(c_main, nullptr, "Setup Thread", 0x200);
    thread->Run();
    thread->SetDeleteOnExit(true);
}

// ---------------------------------------------------------------------------
// Plugin glue
// ---------------------------------------------------------------------------

// Minecraft: Wii U Edition (EUR / USA / JPN), same as the Cemu rules.txt
static bool isMinecraft(uint64_t tid) {
    return tid == 0x00050000101DBE00ULL
        || tid == 0x00050000101D9D00ULL
        || tid == 0x00050000101D7500ULL;
}

void cl_reportErrors() {
    if (cl::g_hookReport[0]) {
        cl::notifyError(cl::g_hookReport);
    } else if (cl_port::g_errors > 0) {
        cl::notifyError(cl_port::g_lastError ? cl_port::g_lastError : "VibeClient: patch failed");
    } else {
        cl::notify("VibeClient loaded - Minus + D-Pad Up opens the menu");
    }
}

INITIALIZE_PLUGIN() {
    // VibeClient draws its own notification cards now (no Aroma notification box).
    cl_port::g_fpOk = (FunctionPatcher_InitLibrary() == FUNCTION_PATCHER_RESULT_SUCCESS);
    cl::sortModules();
    cl::loadConfig();
    cl::applyLockedModules();
}

DEINITIALIZE_PLUGIN() {
    cl_port::fpRemoveAll();
    if (cl_port::g_fpOk) FunctionPatcher_DeInitLibrary();
}

ON_APPLICATION_START() {
    cl_port::g_inGame = false;
    sEntryDone        = false;
    sFrames           = 0;
    sIsMinecraft      = isMinecraft(OSGetTitleID());
    if (!sIsMinecraft) return;
    cl::g_traceGen    = cl::g_traceGen + 1;
    cl::g_traceFresh  = true;

    cl_wups_reset();
    cl::gui::g_open           = false;
    cl::input::g_waitRelease  = false;
    cl::g_lastPlayer          = nullptr;
    cl::g_lastServerPl        = nullptr;
    cl::g_lastHostTick        = 0;
    cl::g_lastClientTick      = 0;
    cl::g_hookReport[0]       = 0;
    cl::g_chatHookTried       = false;
    cl::g_stackHookTried      = false;
    cl::g_tooltipHookTried    = false;
    cl::g_craftHookTried = false;
    cl::g_kickHookTried      = false;
    cl::g_gameHooksTried     = false;
    cl::g_pvpHooksTried      = false;
    cl::g_respawnHookTried   = false;
    cl::g_chatApiHookTried   = false;
    cl::g_weHookTried         = false;
    for (int i = 0; i < cl::g_moduleCount; i++) {
        cl::g_modules[i]->clientActive = false;
        cl::g_modules[i]->serverActive = false;
    }
    if (!cl_port::g_fpOk) cl::notifyError("VibeClient: FunctionPatcher module missing");
    // the creative menu is built at boot, before the delayed hooks
    cl::traceWrite(cl::mods::g_hiddenItems.enabled ? "app start: HiddenItems on" : "app start: HiddenItems off");
    cl::traceWrite(cl::mods::creativeKitsWanted() ? "app start: Kits creative on" : "app start: Kits creative off");
    if (cl_port::g_fpOk && (cl::mods::g_hiddenItems.enabled || cl::mods::creativeKitsWanted())) cl::installEarlyHooks();
}

ON_APPLICATION_REQUESTS_EXIT() {
    if (sIsMinecraft) cl::saveConfig();
}

ON_APPLICATION_ENDS() {
    cl_port::g_inGame = false;
    sIsMinecraft      = false;
    cl_port::fpRemoveAll(); // game patches must not leak into the next app
}
