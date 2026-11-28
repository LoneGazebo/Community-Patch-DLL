# The patch at the lowest video settings: a sweep of GraphicsSettingsDX11.ini's quality levels (ticket 0860)

Written 2026-11-28 11:35-14:30 EST by impl-0860 (account B, branch `task-0860-low-options` from main c36082db7). Two
community reports of one night pointed at low settings: upstream issue 13695 (Overlay Detail Low ends every game start,
fixed on main by 0858: `overlay-system.md` 13) and a player's picture of a grey world with only a small dark red patch of
ground around the settler. Nobody had run the patch at the lowest settings. **Current state:** see section 1.

## 1. Result in five lines

1. **No level key makes the 64-bit server fail to draw the world** [L]: every key at its lowest value alone, all lowest
   together and the player's likely set (everything Low, Overlay Detail Medium) loaded, played two turns with a pan and a
   zoom each, and the server drew terrain, water, units, fog and (where in view) borders and the city.
2. **Overlay Detail Low (OverlayLevel 0) still ends every game on the beta 5 installer** (0858, known: `VPOVL_FAILED DESC`,
   the patch's popup) [L]; with main's server.exe and composite swapped in (0858's fix) it plays, all lowest included [L].
3. **Terrain Detail Level Minimum (TerrainDetailLevel 0) breaks the EXE's interface pictures, in stock as well** [L]:
   unit flags, resource and yield icons, the unit portrait and the top bar's icons are drawn as black or pale squares, as
   copies of one icon or as garbage, from the first frame in game, every load; the same with the patch (beta 5, two
   loads; main, all lowest) and without it (the installer removed, VP 5.5's 32-bit DLL alone). The EXE's own behaviour with
   VP 5.5's modpack interface, not the patch's; the server's world is unaffected. Section 4.
4. **The player's grey world is K15, not a low setting** [I, by picture]: the beta 5 layout with its proxy replaced by a
   plain 32-bit Vox Populi DLL (what a Vox Populi reinstall over the patch, or the mods' DLL loaded instead of the
   modpack's, does) while config.ini keeps the patch's settings gives flat dark red ground on the revealed plots, grey
   elsewhere with faint white swirls, the settler, resource icons and the interface: the player's description. The
   player's likely set with the patch running draws normally at turn 0 and turn 19.
5. **Fidelity differences, not failures** [C, L]: at FOWLevel 0 the server draws the cloud fog of level 1, where stock
   draws a black field with FOW_System's grey hex cells (`fog-of-war.md` 3.7; the server says so in render.log:
   "level 0 is drawn as level 1"; stock arm 4.1); at TerrainDetailLevel 0 stock's terrain is coarser while the server
   draws full detail; at ShadowLevel 0 stock may keep some ground darkening under units [I]. TextureQuality 0 and the
   player's set look like stock (4.1).

## 2. Setup [L]

- Instance **c5h-55-mpk** (Goldberg, VP 5.5 in the **modpack form**, EXE build 26577625, no CEG), MC-B's grant #20597,
  claim impl-0860. The **beta 5 installer** `0.1b5/VP64-Patch-0.1b5-for-VP5.5.exe` laid over VP 5.5's release DLL
  (fd2fc01f...) by `server/evidence/0860/drv_0860.sh install`: proxy 14a7ed93..., composite a0435a2e..., server.exe
  5bda9674..., options file as the installer writes it ([Renderer] ServerCities, Combat, FarmFields, Landmarks, Units = 1,
  Arc and Path = 0).
- **Main build** for the Overlay Low arms (MC-B #20597: "main build, not the shipped installer", DIAGNOSTIC): server.exe
  (27fc9b2f..., `build_server.py --config release --no-proxy` against `keep/pins-5.5-a98c277ed`, 102 s) and
  shell_composite.dll (21e98828..., `shell/build.cmd`, 137 s) from main c36082db7, swapped into the installed layout by
  `drv_0860.sh swap` (originals and the composite's manifest kept by SHA-256, `shell_manifest.py write`; put back by hash
  by `swapback`). The x64 DLL stayed the beta 5 one (pin a2627c8ac) [L: it ran; the proxy checks the x86 and x64 DLLs and
  the purity file by the pack's manifest, not server.exe, `proxy/src/proxy_pack.cpp`]. Trap: the beta 5 pin's plain
  source copy `keep/pins-5.5/src-x64-a2627c8ac` is refused by main's `deps/dll.lock` and `--unlocked` does not apply to a
  plain copy (`tools/x64-dll/build.py` `resolve_src`).
- `GraphicsSettingsDX11.ini` backed up once (SHA-256 f1d9cf01...); every arm starts from the backup with only its keys
  changed (`drv_0860.sh gfx ARM`); put back by hash at the end. The instance's defaults (the "base" arm): LeaderQuality 3,
  HDStrategicView 1, OverlayLevel 2, ShadowLevel 3, ReflectionLevel 1, TextureQuality 1, FOWLevel 3, TerrainDetailLevel 3,
  TerrainTessLevel 2, TerrainShadowQuality 3, TerrainWaterQuality 2, MSAASamples 1, windowed 2560 x 1440.
- **Lowest values** from the front end's `Assets/UI/Options/OptionsMenu.lua` tables [C]: every pulldown's entry 0 is
  Minimum, Off or Low (Leader Scene, Fog of War and Terrain Detail: 0 Minimum, 1 Low; Shadow and Terrain Shadow: 0 Off,
  1 Low; Overlay, Terrain Tessellation and Water: 0 Low; Texture Quality: 0 Low, 1 High); HDStrategicView is a check box;
  ReflectionLevel has no control in the options menu. The player's likely set (ticket log 02:4x): LeaderQuality 1,
  OverlayLevel 1, ShadowLevel 1, FOWLevel 1, TerrainDetailLevel 1, TerrainTessLevel 0, TerrainShadowQuality 1,
  TerrainWaterQuality 0, TextureQuality 0, HDStrategicView 0 (the check box assumed off), ReflectionLevel as is.
- Saves: `LOW0860-STD-T0019` (copy of the kept MPK55-STD-T0019: Standard Continents, Aztecs, loads at turn 20; no city in
  view) and `LOW0860-STD-T0000` (copy of the instance's own `AutoSave_Initial_0000 BC-4000`, the same game at turn 0 with
  the settler, MC-B #20627; the capital founded by Lua, `tools/instances/evidence/0766/found.lua`, so a city and its
  borders are in the pictures). Both removed by hash after.
- Each arm (`server/evidence/0860/arm_0860.sh`): the ini, a hidden launch with a watcher (modpack form:
  `C5_FRAME_CAP_AFTER=shell_composite.dll`), in game, a picture, then two turns each with a key pan, a wheel zoom out and
  in, pictures, `turns.py end` and the wait; the safe stop; logs collected and summarised (`sum_0860.sh`). Pictures are
  DIAGNOSTIC, in the Visual Checks feed under issue 0860, never in git. About 4-5 min per arm (load 94-140 s).

## 3. The table [L, 2026-11-28; the patch = beta 5 unless the arm says main]

| Arm | Keys changed | Game ends? | World drawn by the server | Interface | Notes |
|---|---|---|---|---|---|
| base | none | no, 2 turns | terrain, water, units, fog, selection ring | normal | the reference; 0 LOUD lines but the two usual `held_skip` at the fog's install |
| ovl0 | OverlayLevel 0 | **yes, at the load** (exit 5 `render-overlay`, the patch's popup, report) | - | - | 0858 on beta 5 (known, fixed on main) |
| ovl0-main | OverlayLevel 0, main's server + composite | no | all, selection ring at Low | normal | 0858's fix holds in the modpack form (13.7.4 had it not run) |
| shd0 | ShadowLevel 0 (Off) | no | all; no unit or terrain shadows | normal | the tap installs at quality 0 (`strength 0`) |
| fow0 | FOWLevel 0 (Minimum) | no | all; fog drawn as clouds (level 1) | normal | **unlike stock**: stock draws black with grey hex cells at 0 (4.1) |
| tdet0 | TerrainDetailLevel 0 (Minimum) | no | all, at full detail (stock coarser) | **broken: icons black/pale squares, wrong icons, garbage portrait; the same in stock** | twice (tdet0, tdet0-r2), from the first frame; section 4 |
| tess0 | TerrainTessLevel 0 (Low) | no | all | normal | |
| tshd0 | TerrainShadowQuality 0 (Off) | no | all | normal | |
| wat0 | TerrainWaterQuality 0 (Low) | no | all | normal | |
| tex0 | TextureQuality 0 (Low) | no | all; picture equal to base within the animation noise | normal | like stock at half scale (4.1) |
| ldr0 | LeaderQuality 0 (Minimum) | no | all | normal | no leader screen was opened: the leader scene itself not covered |
| hdsv0 | HDStrategicView 0 | no | all | normal | the strategic view was not entered: not covered |
| refl0 | ReflectionLevel 0 | no | all | normal | |
| all0-main | all eleven at 0, main's server + composite | no | all, borders at Overlay Low | **broken as tdet0** | |
| all0-mainT0 | the same, turn-0 copy, capital founded | no | all, city, borders, yield icons' places | **broken as tdet0** (yield icons pale squares) | |
| player | the player's likely set | no | all | normal | |
| player-T0 | the same, turn-0 copy, capital founded | no | all, city, borders, yield icons | normal | the player's situation (a settler at turn 0) does NOT give a grey world |
| base-T0 | none, turn-0 copy | no | all | normal | |
| k15-player-T0 | the player's set, the proxy replaced by a plain 32-bit VP DLL (K15) | no (a test-DLL assert box at a forced turn end, harness) | **no: flat dark red ground, grey around** | normal | the player's picture (1.4) |

## 4. Terrain Detail Level Minimum and the interface (stock's own; cause open)

What is seen [L]: with `TerrainDetailLevel = 0` and every other key at the defaults, from the first in-game frame the
EXE's interface draws unit flags and resource icons as black squares, the top bar's icons as copies of one icon (the gold
"$"), the unit portrait as coarse coloured blocks and the city screen's yield icons as pale squares; the world the server
draws (terrain, water, units, fog) is as at base. Same in two loads and with all keys at their lowest. No LOUD, FAILED or
REFUSED line in the composite's, proxy's or server's logs. `TerrainDetailLevel = 1` (the player's set) is clean.

What is known of the setting [C, `terrain-bake-passes.md` 3.x]: TerrainDetailLevel (`[0xD90F74]` in build 4390913) sets
the minimum size class of the EXE's terrain caches `[0xD90F30]` (256 at level 3). The patch turns the EXE's terrain off in
the view (the report's "systems off in the view: Terrain"), so the EXE's terrain caches are not drawn on the 64-bit path.

**Stock does the same** [L, arm tdet0-stock, 2026-11-28 13:31-13:36]: the installer removed (exit 0), the instance's own
32-bit test DLL vp55-ia (63e997c1..., Release-5.5 instance-aware), no proxy, no composite, no server, the same ini line
`TerrainDetailLevel = 0`: the same black flags, the same row of gold icons in the top bar, the same blocky portrait. So
it is the EXE's (or VP 5.5's interface's) behaviour at Terrain Detail Minimum, present without the patch. Not a crash; no
player path of the patch causes it. Why the terrain detail level reaches the interface's textures was not traced
[open; a guess, I: the EXE's texture budget or texture-size reduction derived from TerrainDetailLevel also applies to the
interface's icon atlases]. Whether stock Civilization V without Vox Populi shows it was not run.

The world at that level differs: stock draws its terrain coarser (its caches at the lowest size class), the server draws
its full-detail terrain whatever TerrainDetailLevel is [L by picture; the server reads no TerrainDetailLevel]. A fidelity
difference, as FOWLevel 0 (1.5).

### 4.1 Stock arms (the installer removed; the 32-bit test DLL vp55-ia; same save and ini as the patch's arm)

Launched with `--assert-policy record-and-continue` (the test DLL's continuable assert CvPlayer.cpp:34626 at a forced turn
end, runbook 3.5b, would otherwise hold the arm).

2026-11-28 13:31-14:03 [L]. "Pixels" = pixels of the first picture after the load (the map band, 1277 x 520 at half
scale) differing by more than 15 grey levels from the patch's arm with the same keys; base against base-stock (119k of
664k) is the floor: the clouds' and the water's animation phase.

| Stock arm | Keys | Compared with the patch's arm | Pixels | Read |
|---|---|---|---|---|
| base-stock | none | base | 118,984 | like stock (the floor) |
| tdet0-stock | TerrainDetailLevel 0 | tdet0 | 209,713 | the interface breaks the same way in stock; stock's terrain coarser than the server's |
| tex0-stock | TextureQuality 0 | tex0 | 129,421 | like stock at the floor; no difference seen at half scale |
| fow0-stock | FOWLevel 0 | fow0 | 428,273 | **unlike**: stock draws no clouds, a black field with grey hex cells (FOW_System's FOWCell) over the unexplored plots; the server draws the clouds of level 1 |
| shd0-stock | ShadowLevel 0 | shd0 | 125,681 | at the floor; by eye, stock keeps darker ground under the units' feet and trees that the server's picture lacks [I, half scale] |
| player-stockT0 | the player's set, turn 0 | player-T0 | 87,428 | like stock |

## 5. Not verified

- The leader scene at LeaderQuality 0 and the strategic view at HDStrategicView 0 were not opened (the arms' pictures
  are of the map only).
- No stock arm for TerrainTessLevel 0, TerrainShadowQuality 0, TerrainWaterQuality 0, ReflectionLevel 0,
  LeaderQuality 0, HDStrategicView 0, all lowest (the grant's time went to the arms of 4.1); their "like stock" is
  not checked. Half-scale pictures only; no pixel comparison at full size.
- A side effect to know before reusing the turn-0 route: loading a turn-0 save makes the game start a new autosave
  series, which moved or deleted the instance's older autosaves (`Saves/single/auto`, 0779's AutoSave_0001-0020 and
  Post_0001-0020; five kept by the game in `auto/prev`). `AutoSave_Initial_0000` was put back by hash; the kept
  MPK55-STD-T0019 in `Saves/single` was untouched. Copy the `auto` folder first if it matters.
- The mods form (c5h-55-c) was not swept; the modpack form only.
- The player's report for the grey world was a picture only (no report folder): that it is K15 is [I]; which of the
  K15 routes the player took (a Vox Populi reinstall over the patch, the mods' DLL loaded instead of the modpack's, or
  another) is not known.
- The beta 5 x64 DLL with main's server.exe is not a shipped combination; the ovl0-main and all0-main arms are
  DIAGNOSTIC for 0858's fix, not acceptance.

## 6. What follows (proposed to MC-B on desk 0136, 2026-11-28; ticket numbers are MC-B's)

1. **FOWLevel 0 drawn as stock draws it** (fidelity, D66): the server's fog at level 0 draws FOW_System's FOWCell hex
   cells on black instead of level 1's clouds (`fog-of-war.md` 3.7 has the programs; `srv_fow_scene.cpp` says "level 0
   is drawn as level 1"). Low priority: a look, no failure.
2. **TerrainDetailLevel 0 breaks the interface's icons, in stock too** (an EXE or VP 5.5 interface fault, not the
   patch's): root cause (which texture budget the level sets) and whether the patch can, by approved means (D228), give
   players the stock picture without it; also whether plain Civilization V without Vox Populi shows it. Low priority:
   stock behaviour, a player picks Low (1) more often than Minimum.
3. **The server ignores TerrainDetailLevel** (fidelity): stock's terrain at Minimum is coarser. Probably wanted (better
   than stock at no cost to the EXE), so a decision, not a fix: noted for the owner's pixel-faithful rule (D66).
4. **K15 on the player's report**: the player's grey world is K15 [I]. What the project can do: the reply to the
   player (switch the patch off with the helper, or reinstall the patch after Vox Populi, and activate nothing in MODS
   with the modpack form), and whether the installer or the helper can detect a game DLL that is not the proxy while
   config.ini keeps the savers (K15's mitigation is by design, D125).

No failure was small and inside this ticket's files, so nothing was fixed here.

## 7. Driver and the quick check

`server/evidence/0860/`: `drv_0860.sh` (phases install, remove, swap, swapback, putsave, rmsave, arms, gfx, gfxrestore,
launch, watch, pan, zoom, city, shot, turn, stop, collect), `arm_0860.sh` (one arm), `series_0860.sh` (several arms),
`sum_0860.sh` (a log summary), `k15_0860.sh` (the K15 state on and off by hash), `look_city.lua`, `build_0860.sh`,
`restore_0860.sh` (the end: ini and autosave back by hash, copies out, tree diff, verify).

**The quick check a fix ticket reruns** (claim and grant first; about 5 min per arm, loads 94-140 s on C:): from a
worktree root with `ROOT0860=<instance root>` and `C5_OWNER0860=<owner>`:
`bash server/evidence/0860/drv_0860.sh <inst> install` (or `swap <server bin> <shell bin>` over an installed layout),
`bash server/evidence/0860/drv_0860.sh <inst> putsave <a copy of MPK55-STD-T0019> LOW0860-STD-T0019`, then
`bash server/evidence/0860/series_0860.sh <inst> LOW0860-STD-T0019 <arms>` (`drv_0860.sh <inst> arms` lists them; `FOUND=1`
with a turn-0 copy founds a city; `LAUNCHOPT="--assert-policy record-and-continue"` for stock arms on the test DLL;
`BUILD0860=` labels the pictures); read `run/inst-<inst>/outcomes.txt` and `summary-<arm>.txt`; then
`bash server/evidence/0860/restore_0860.sh <inst>` and `drv_0860.sh <inst> remove`. The runbook line is proposed in the
ticket's hand-back (the runbook is outside this ticket's files).
