# VibeClient

Client for Minecraft: Wii U Edition on a real Wii U (Aroma plugin), built on CodeLib by david.xf (https://github.com/David-xF/CodeLib), ported from Cemu.

## Build

devkitPro (MSYS2) with wut + wups, plus these Aroma libraries in `$DEVKITPRO/wums`
(for each: `git clone`, `cd`, `make install`):

- https://github.com/wiiu-env/libnotifications
- https://github.com/wiiu-env/libkernel
- https://github.com/wiiu-env/libfunctionpatcher

```
make
```

`VibeClient.wps` → `SD:/wiiu/environments/aroma/plugins/`

Aroma modules needed (standard): KernelModule, NotificationModule, FunctionPatcherModule.

## Controls

Open the menu in game: **Minus + D-Pad Up** (change under Client > ClickGUI > Bind).

| Button | In the menu |
|---|---|
| D-Pad / left stick | move; Left/Right on a setting changes its value |
| L / R | previous / next column |
| A | toggle module, change setting, run action |
| X | open / close a module's settings |
| Y | reset the selected setting |
| B / + | back / close |
| Touch (GamePad) | tap a module to toggle, tap `:` for settings, tap left/right half of a number |

While the menu is open the game gets no input. Settings are saved when the menu closes and when you quit (`sd:/wiiu/environments/aroma/plugins/config/mcwiiu.json`).

## Modules

"Host" = only works in worlds you host (it runs on the integrated server). The menu shows this in the description line.

| Category | Module | What it does |
|---|---|---|
| Chat | Timestamps | time in front of chat messages |
| | WorldChat (host) | type with the GamePad keyboard (Minus + D-Pad Down or the "Type Message" action), sent to everyone in your world |
| Combat | Aura (host) | attacks players/hostile/passive mobs in range (filters, delay, multi) |
| | TriggerBot (host) | attacks what you look at |
| Miscellaneous | AntiAFK | jumps / turns every N seconds |
| | AntiHunger (host) | hunger stops draining |
| | Gamemode (host) | switches your game mode; off switches back |
| | Notifier | low health, players coming close |
| Movement | AutoWalk | holds forward |
| | BoatFly | fly with boats (D-Pad Up/Down) |
| | ElytraFly | full control while gliding |
| | EntitySpeed | faster horses/pigs/boats |
| | Flight | Vanilla (creative flight) or Motion (D-Pad Up/Down) |
| | Jesus | walk on water (sneak to sink) |
| | NoFall (host) | no fall damage |
| | Parkour | jump at block edges |
| | Safewalk | don't walk off edges |
| | Speed | Strafe (sets velocity) or Abilities (walk speed) |
| | Sprint | DoubleTap or StickClick |
| | Step | step up 1–3 blocks |
| | Velocity | cancels knockback after damage |
| Player | AntiLevitation | shulker levitation does nothing |
| | AutoMine | holds the mine button |
| | Effects (host) | potion effects of your choice |
| | Godmode (host) | no damage |
| | RotationLock | locks view to 45°/90° |
| Render | BreadCrumbs | your path |
| | Crosshair | custom crosshair |
| | ESP | boxes around players/mobs/items |
| | FullBright | full light table (client only) |
| | LogoutSpots | where players vanished near you |
| | Search | ores, spawners, chests |
| | Tracers | lines to players/mobs |
| World | AutoTunnel (host) | digs in front of you |
| | FastBreak (host) | Haste effect |
| | Nuker (host) | breaks blocks around you (All / Ores / Flatten) |
| | Scaffold (host) | places your held block under you |
| | SourceRemover (host) | removes water/lava around you |
| | Waypoints | add/remove/clear in its settings |
| Client | ClickGUI | bind, touch, text size |
| | Colors | accent color, background opacity |
| | Config | save now / reset all |
| | HUD | watermark, module list, coordinates, direction |

Not in this client: modules that need game functions CodeLib doesn't have addresses for (Reach, Xray, Freecam, Nametags, Timer, NoSlow, AutoTotem, ...), PvP-meta modules that don't exist on LCE (crystals, anchors, holes), and chat spam/automation aimed at other players.

## v0.6: code-list patches, DebugSettings, MenuTint, Kits

One-instruction patches from the AGME01 code list, each checked against the original instruction (if it doesn't match, the module refuses and says so) and restored when turned off:

| Module | Category | Patch |
|---|---|---|
| UnlockDLC | Misc | `DLCManager::IsDlcPackTemporarilyFree` 0x02AE8B30 |
| ItemInfo | Misc | hook on `ItemInstance::getTooltipLines` 0x02492B30, advanced = true |
| ChunkDisplay | Misc | `BlockRenderer` ctor 0x02FF8188 |
| Nametags | Render | `Minecraft::renderDebug` 0x031B2B4C |
| ShowBarriers | Render | `BarrierBlock::getRenderShape` 0x0205C430 |
| NoHand | Render | `MultiPlayerGameMode::isCutScene` 0x031AE8B4 |
| LiquidTarget | World | `LiquidBlock::mayPick` 0x025A9850 |
| NoMobCap | World | `Level::canCreateMore` 0x0256CDFC (own world) |
| LavaWalk | Movement | `Level::isInLava` 0x0255F788 |
| AirJump | Movement | `Entity::move` 0x0232F3A0 |
| OffhandAnything / ArmorAnything | Player | slot `mayPlace` 0x024FD7F4 / 0x0207F604 |
| CreativeAnywhere | Player | `GameType::isCreative` 0x02456F48 |
| Stack64 | Player | hook on `ItemInstance::copy` 0x02486E20 (non-empty copies only) |

**DebugSettings** (Misc) hooks `GameSettings::IsDebugSettingEnabled` (0x02F70970): Craft Anything (14), Lightning (13), Clouds (11), Server (29), Skin Packs (2).

**MenuTint** (Render): menu colour/opacity (.data 0x104C6C68) and hotbar colour incl. rainbow (.data 0x104CD77C).

**Kits** (Player, own world): God Sword / Pickaxe / Axe / Bow / Trident / Rod / Armor / Elytra and a potion set, with enchantment level Vanilla Max, 10, 50, 100, 255, 1000 or 32767, Unbreakable and custom names. Built with the game's own `ItemInstance`, `enchant`, `setHoverName`, NBT `Unbreakable`, `PotionUtils::setPotion` and `Inventory::add`.

Skipped from the list on purpose: host stealers, inventory stealing, crash items, NNID changer, kick / Friends-of-Friends bypass, chat spam, minigame cheats.

## HiddenItems (v0.5)

Rebuilds the extra creative-menu entries of the Cemu "Debug Client" (Misc > HiddenItems). Right after the Monster Spawner the creative menu gets: barrier, fire, end portal, end gateway, nether portal, command block, repeating command block, chain command block, purpur double slab, block 272, structure block, structure void, and 4J's `debug_fourj_item` (ID 2255, barrier icon; using it on a mob stops it from despawning).

The creative lists are built once at boot (`UIScene_CreativeMenu::staticCtor` from `Minecraft::main`), so this hook (`MenuBuilder::ITEM_BLOCKSTATE`, 0x02ECCD20) is installed at application start. **Turn it on, then restart Minecraft.**

DebugStick > Item can be set to "4J Debug Item" so the debug stick works on that item instead of a stick.

## DebugStick (v0.4)

Java's Debug Stick, built on the game's own block state code (World > DebugStick, your own world):

| Holding a stick | |
|---|---|
| Hit a block | select the next property (`Selected "facing" (north)`) |
| Use on a block | cycle the selected value (`"facing" set to east`) |
| Sneak + use | cycle backwards; also needed for doors, trapdoors, levers (normal use opens them, like Java) |

Blocks are set without neighbour updates (flag 2), so the state stays exactly as set. "Everyone" lets other players in your world use it too.

| Game function | Address |
|---|---|
| `Level::getBlockState` | 0x0254CA88 |
| `AbstractBlockState::cycle` | 0x020197D4 |
| `Item::useOn` (hooked, base used by the stick) | 0x024CFD2C |
| `MultiPlayerGameMode::startDestroyBlock` (hooked) | 0x03217A28 |

## Menu (v0.3)

| Input | Action |
|---|---|
| D-Pad / left stick | move; left/right on a setting changes it |
| L / R | previous / next column (skips empty ones while searching) |
| A | toggle module / change setting / run action |
| X | open / close settings |
| Y | reset the selected setting |
| ZL | search modules (on-screen keyboard) |
| B | back, then clear search, then close |
| Touch | tap module = toggle, tap arrow = settings, drag sliders, tap header = fold column, tap search bar = search |

Open/close and toggle animations, gliding selection, sliders, checkboxes, scrollbars, enabled count per column, a red dot on host-only modules when the world isn't yours. ClickGUI settings: Animations, Dim World.

## Changes in v0.2.1

| Fix | Detail |
|---|---|
| Crash when loading a world | `Minecraft+0x3C` is an array of the three levels, not a level. The entity snapshot and player tracker read garbage from it. The client level now comes from the local player (`Entity+0xF8`). |
| Entity types | `GetType` returns 64 bits (`r3` = 0, `r4` = type). The low word is used now; before, every entity read as type 0. |
| Game mode offset | CodeLib's `ServerPlayer::gamemode` (0x868) is wrong; the game uses `0x878`. AutoTunnel/Nuker would have crashed. |
| FullBright | The Wii U renderer ignores `Options::gamma`. It now fills the level's light table (`Dimension+0x14`, 16 floats) and restores it when turned off. |
| Chat packet | WorldChat sends type 0 (plain text) instead of CodeLib's stack address. |
| Aura / TriggerBot | Hold a reference on the target during `ServerPlayer::attack` (by-value `shared_ptr`). |
| Strings | Game strings are read by capacity (`+0x1C`), not length. Player names use the display name first, like the game. |
| Menu | Only opens inside a world, closes when the world stops (it used to swallow the controller on the title screen). |
| Input | Only injected or hidden buttons get rewritten press/release edges. |
| UI pass | The 2D overlay no longer turns depth testing back on inside the UI pass. |

## How it hooks the game

| Hook | Address | Used for |
|---|---|---|
| `LocalPlayer::tick` | 0x031E3A80 | client modules, entity snapshot |
| `ServerPlayer::tick` | 0x032C3114 | host modules |
| `LevelRenderer::renderEntities` | 0x031B8298 | 3D (ESP, Tracers, Search, ...) |
| call at 0x02D9CAD0 | (CodeLib "onFrameInGame") | 2D (menu, HUD); falls back to the 3D hook if it can't be installed |
| `Gui::addMessage` | 0x0313873C | Timestamps (installed only when used) |
| `VPADRead`, `KPADRead(Ex)` | system | menu input, input for AutoWalk/Sprint/AutoMine |

Entity offsets not named by CodeLib come from the LCE decompilation's field order (GRAnimated/MinecraftLCE), anchored on CodeLib fields; see `src/client/game.h`.

## Port changes to CodeLib

| Area | Cemu | Wii U port |
|---|---|---|
| Data pointers `0x10…` | Cemu addresses | `DPTR()` adds `+0x502200` (`#define CEMU` in `code/code.h` switches back) |
| `asm("0x104…")` statics | resolved by Cemu's assembler | references bound to the address |
| OSDynLoad | read from game import stubs | wut's real functions |
| OS function pointers | same names as OS functions | renamed to `cl_*` via `code/export_renames.h` |
| Writing code | direct writes | KernelModule `KernelCopyData` + cache flush |
| Game → plugin jumps | direct `b` | FunctionPatcher module (plugin is >32 MB away) |
| `HOOK` | patch at the call | patch at call + 4, stub in `cl_tramp_buf` |
| `replaceInstructions` | supported | not supported |
| `memoryInitialize()` | took all of MEM1 + bucket | disabled |
| `operator new` | always game allocator | game allocator only while Minecraft runs; plugin blocks are tagged |
| Entry | `0x02F37154 = b _onStart` | `GX2SwapScanBuffers` hook, 60 frames after start |

Untested on hardware: expect some modules to need fixes.
