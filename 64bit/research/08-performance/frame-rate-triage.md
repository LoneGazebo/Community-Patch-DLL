# Frame-rate triage of the "up to 5x lower than stock" reports (ticket 0867, D303)

Written 2026-11-28 from 13:41 EST by impl-0867 (account B, branch `task-0867-frame-triage` from main 20ce5b31a).
Marks: `[C]` read in the code, `[L]` measured live, `[I]` inferred. Every time is EST. Build in every row: **beta 5,
`VP64-Patch-0.1b5-for-VP5.5.exe`** (MC-B #20816: what players had; 0.1b5h1 was released later the same day, MC-B 15:2x), laid by its own installer
(silent, test mode, the instance only) on a VP 5.5 copy; stock = the same copy with its own VP 5.5 instance-aware 32-bit
DLL and nothing laid. **Current state: section 1.**

## 1. Result in short

1. **The 4-5x is not reproduced on any NVIDIA machine** `[L]`. Laptop (Quadro P3000, 1530 x 835): stock / beta 5 ratio
   1.00-1.39 over Tiny T8, Large T200 (21 civs), Huge T350, the High and 0860's Low set, at rest and panning, VSync off
   and on (section 5.1). Workstation (RTX 4080, 1440p, all High; impl-0686m, #21013): 1.19 at rest and 1.42 dragging on
   the Large T200 (5.3). Worst case everywhere: the many-civ Large map, +4.37 ms a frame at rest [+1.52, +7.21]
   and +5.18 panning [+4.64, +5.72] on the laptop (two pairs each).
2. **VSync quantization is ruled out at 60 Hz** (laptop and oldpc: equal frame rates with VSync on), and a cross-adapter
   hand-over on a hybrid laptop is ruled out by the code and the logs (3).
3. **Where the product's extra frame goes on NVIDIA**: the wait for the server's picture (Large: 56-59 % of the gap; the
   units stage is the server's largest stage there, 3.4-3.9 ms, against 0.34-0.61 ms panning on the Huge view and not among its six largest
   stages at rest: it grows with
   the units on screen `[I: two saves, not a sweep]`) and the EXE's own 1.6-2.0 ms (the copy,
   the publication, the tail; 0754's list). The first ~80 s after a Huge load cost ~1.9 ms more (the server's idle bakes).
4. **What can make 4x is on a path our machines do not take** `[I]`: every hardware report names an AMD GPU. Two
   vendor-dependent paths are on the EXE's critical path: the composite's per-present read of driver-mapped dynamic
   buffers (80x apart between the two GPUs of one laptop, 6.1) and the hand-over's CPU sync fallback (3 ms a frame on the
   laptop, 2.8 on oldpc, 5.2). Multiplayer was not measured (7).
5. **Next**: the AMD arm (P1, a reporter's diagnostic report read with `an0867.py --report`, or an AMD machine), then
   the units stage (P2) and the copy's last driver reads (P3); a multiplayer case (P4). Section 8.

## 2. The reports

- The owner (D303, 2026-11-28 13:4x): frame-rate drops "of up to 5x" reported.
- First report with data (MC, ticket log 14:0x, relayed by MC-B #20809): AMD Radeon RX 9070 XT, Ryzen 5 5800X3D, 32 GB;
  a MULTIPLAYER game mid-game (many cities and units), 2560 x 1440 windowed, every video option High, AA off, VSync on.
  In-game overlay, the same view: patch 33 FPS at GPU 18 % and CPU 30 %, stock 140 FPS at GPU 31 % and CPU 49 %. A 4.2x
  drop on a high-end GPU that the patch leaves mostly idle: the frame waits, it is not GPU-bound.
- Before this ticket (beta 4): a constant cost per frame, workstation +3.06 ms, laptop +5.5 ms at rest (0748, 5043;
  `research/07-architecture-decisions/architect-2026-11-25-frame-gap-route.md` section 3): about a third of the frame
  rate on both machines, never 2x.

## 3. Method `[C: the scripts]`

- **One job = one pair** (`perf/evidence/0867/job0867.py`, a quiet headed testbed job on the laptop's VP 5.5 copy
  `tb1-55`): capture_job's `stock_prep` once (the harness's standard files, the CP DLL and VP64Options.ini backed up by
  SHA-256; a save copy `TBCAP-<save>`), then two launches in the job's order (`sp` stock first, `ps` product first):
  - stock: the copy as it is (VP 5.5's instance-aware 32-bit DLL `63e997c1...`, which carries the Lua channel);
  - product: `provision.py set-dll` VP 5.5's own DLL (`fd2fc01f...`, the player's state the installer checks and keeps
    as its fallback), the installer silently in test mode with `/DIR` and `/GAMEDIR` of the copy only
    (`research/06-tooling-and-workflows/evidence/2600/run_installer.py`), its options as the installer lays them (the
    release's defaults), the launch, the composite's log and the newest `Logs/VP64/run/<id>/` folder copied out, the
    installer's removal, `set-dll` back to the copy's DLL and a hash check;
  - both: `GraphicsSettingsDX11.ini` set to the case (section 4), `cli.py launch --timing` (no harness frame cap), in
    game, then `meas0867.py`; the harness's safe stop. At the end `stock_restore` (every file back by hash, the front end
    restored, the save copy removed, `provision.py verify`). Every job so far ended exit 0 with `dll_end_equal` true.
- **The windows** (`perf/evidence/0867/meas0867.py`, the same in both arms): capture_job's set-up Lua (AI autoplay off,
  quick movement and quick combat on, the selection cleared, `UI.LookAt` the active player's capital), 15 s still, then
  `rest` (30 s, nothing posted) and `pan` (30 s of posted left-button drags on the ground, 35 % -> 75 % of the client
  width at 55 % height over 1 s, alternating right and left, 0.3 s apart: 9-10 drags a window; no focus taken).
- **Frames per second**: the game's own `Events.LocalMachineAppUpdate` hook in the InGame state (os.clock() deltas, 1 ms
  steps, idle-frame-rate.md section 0): fps = frames / their summed time, exact as a mean. The composite's own `stats`
  `ft_mean` agrees with it to 0.01-0.03 ms in the product arms (Tiny 8.75 / 8.755, Huge 16.65 / 16.73 ms) `[L]`.
- **The product's time split, from the shipped logs alone** (`perf/evidence/0867/an0867.py`; no ini change, the shipped
  `lockstep_csv=0`): per 1 s line inside the window (the first second dropped):
  - frame = the composite's `stats` `ft_mean` (Present to Present);
  - wait = `lockstep 1s:` `waits` x `wait_mean_us` / `pub_uv`: the EXE's wait for the server's picture, per present;
  - EXE side = frame - wait (the EXE's own work with the head, the tail and Present);
  - server = render.log `pass 1s:` `busy_mean` per pass and its stage means (`idle` is the source's idle slice, the
    background bakes; `wait` is not busy).
- **The adapter** `[C, server/src/render/srv_render_host.cpp CreateDevice and the polls]`: the server takes the
  composite's adapter LUID from the header when the composite has connected, and re-creates its device on it when it
  differs ("device re-created on its adapter"). On the laptop (Intel HD 630 + Quadro P3000) every product run used the
  Quadro and logged no re-creation `[L]`: the hybrid-graphics laptop is not a cross-adapter case.
- **The back buffer on the laptop is 1530 x 835, not 1920 x 1080** `[L: render.log "ring sink: generation 1: 4 slots
  1530x835", every product run]`: `WindowResX/Y = 1920 x 1080` is set, but the laptop's 4K panel runs at 250 %
  scaling and the DPI-unaware game window is fitted to the scaled desktop (client 3825 x 2087 physical px). Changing the
  panel's scaling is a system setting (AGENTS.md 4), so the laptop rows are at 1530 x 835. 1440p is the workstation's
  case, measured by account A's impl-0686m (MC-B #20891, #20890), not here.

## 4. The cases

| Key | What | Saves (VP 5.5, mods form; copies, never the originals) |
|---|---|---|
| `base` | the VP 5.5 copy's own `GraphicsSettingsDX11.ini`: every quality key at its highest (OverlayLevel 2, ShadowLevel 3, FOWLevel 3, TerrainDetailLevel 3, TerrainTessLevel 2, TerrainShadowQuality 3, TerrainWaterQuality 2, TextureQuality 1, HDStrategicView 1, LeaderQuality 3), MSAASamples 1: "every option High, AA off" | |
| `low` | ticket 0860's "player's likely set": LeaderQuality 1, OverlayLevel 1 (Overlay Detail Medium), ShadowLevel 1, FOWLevel 1, TerrainDetailLevel 1, TerrainTessLevel 0, TerrainShadowQuality 1, TerrainWaterQuality 0, TextureQuality 0, HDStrategicView 0 (read from impl-0860's `video-settings-sweep.md` section 2, its worktree, 2026-11-28 14:0x, MC-B #20816: the same keys) | |
| all-Low | not run on beta 5: OverlayLevel 0 ends every game start on the beta 5 installer (0858, known; 0860's item 2), and TerrainDetailLevel 0 breaks the interface in stock as well (0860's item 3) | |
| early | Tiny Continents T8 | `REL55-TINY_0008` (56 x 36, 4 majors) |
| late, Large | Large Communitu_79a, 21 majors, T200: the mid-game "multiplayer-sized" map | `HI-0771-LC21B55-T200` |
| late, Huge | Huge Continental Drift T350, 22 majors | `VP55-HUGE_0350-B` (128 x 80) |
| vsync | `WaitForVSync` 0 (uncapped, every row unless marked `von`) or 1 (the laptop's 60 Hz panel) | |
| windows | `early` (30 s from the set-up, the server's post-load bakes), `rest` and `pan` after 90 s still (the `laptop2` and `laptop3` sets; the first set had 15 s and no early window) | |

Standard size: no VP 5.5 Standard save exists in the mods form (the one Standard 5.5 save, MPK55-STD-T0019, is the
modpack form, `research/06-tooling-and-workflows/headless-and-parallel-testing.md` 6.5); the Tiny T8 and Large T200
rows bracket it.

## 5. Results on the laptop

`[L]` Laptop (i7-7700HQ 4 cores, Quadro P3000 + Intel HD 630, 60 Hz 4K panel at 250 %, EXE build 4390913 `ba0c491b...`,
on mains, quiet headed testbed jobs one at a time, `alone=True undisturbed=False` in every proof: Defender and
MemCompression, foreign 0.17-0.22 cores), copy `tb1-55`, 2026-11-28 14:00-16:3x EST, beta 5 `VP64-Patch-0.1b5-for-VP5.5.exe`
installer-laid, back buffer 1530 x 835, CP + VP + EUI, Vibrant Textures (every tb instance, D94). Fetched jobs:
`F:/c5-64bit-work/0867/laptop`, `laptop2`, `laptop3` (never committed); per-launch rows `perf/evidence/0867/rows.tsv`,
summary `perf/evidence/0867/summary.json`, both by
`python -I -X utf8 perf/evidence/0867/an0867.py F:/c5-64bit-work/0867/laptop F:/c5-64bit-work/0867/laptop2 F:/c5-64bit-work/0867/laptop3 --json ... --tsv ...`.

### 5.1 Frames per second, stock against beta 5, and the product's split (one launch per arm unless n is given)

Case key: save-gfx-vsync[-composite key]-settle (s15: the first set, 15 s still; s90: early 30 s, then 90 s still). fps
from the game's frame hook, mean over launches (n and sd when more than one); ratio = stock fps / product fps;
"product - stock" = the frame-time difference in ms, paired by job (mean [95 % t interval] when two pairs); the split
columns are the product's, ms a frame (copy = the composite's read-back at Unmap per present; busy = the server's per
pass; top = the server's largest stage in the case's first launch).

| case | window | stock fps | beta 5 fps | ratio | product - stock ms | frame | wait | EXE side | copy | server busy | top stage |
|---|---|---|---|---|---|---|---|---|---|---|---|
| HI-0771-LC21B55-T200-base-voff-s90 | early | 67.1 (n=2, sd 4.0) | 48.2 (n=2, sd 8.6) | 1.39 | +6.16 [-19.83, +32.15] | 21.13 | 1.87 | 19.26 | 0.70 | 9.14 | units 3.22 |
| HI-0771-LC21B55-T200-base-voff-s90 | pan | 66.1 (n=2, sd 3.5) | 49.2 (n=2, sd 2.1) | 1.34 | +5.18 [+4.64, +5.72] | 20.35 | 3.01 | 17.33 | 0.75 | 8.98 | units 3.91 |
| HI-0771-LC21B55-T200-base-voff-s90 | rest | 72.8 (n=2, sd 5.0) | 55.2 (n=2, sd 1.9) | 1.32 | +4.37 [+1.52, +7.21] | 18.08 | 2.66 | 15.41 | 0.60 | 8.06 | units 3.42 |
| REL55-TINY_0008-base-voff-s15 | pan | 124.7 | 114.2 | 1.09 | +0.73 | 8.75 | 0.94 | 7.80 | 0.18 | 2.95 | handover 0.52 |
| REL55-TINY_0008-base-voff-s15 | rest | 126.5 | 120.0 | 1.05 | +0.43 | 8.32 | 0.69 | 7.63 | 0.18 | 2.79 | handover 0.53 |
| REL55-TINY_0008-base-von-s15 | pan | 59.9 | 59.8 | 1.00 | +0.03 | 16.73 | 0.85 | 15.88 | 0.14 | 2.62 | draw 0.44 |
| REL55-TINY_0008-base-von-s15 | rest | 60.0 | 59.9 | 1.00 | +0.01 | 16.69 | 0.71 | 15.98 | 0.15 | 2.50 | draw 0.46 |
| VP55-HUGE_0350-B-base-voff-ring_sync=cpu-s90 | early | 66.3 | 46.5 | 1.43 | +6.45 | 21.41 | 7.64 | 13.78 | 0.47 | 20.75 | idle 6.34 |
| VP55-HUGE_0350-B-base-voff-ring_sync=cpu-s90 | pan | 73.6 | 53.8 | 1.37 | +4.99 | 18.57 | 4.46 | 14.11 | 0.45 | 8.14 | handover 2.01 |
| VP55-HUGE_0350-B-base-voff-ring_sync=cpu-s90 | rest | 72.9 | 55.7 | 1.31 | +4.24 | 17.97 | 3.36 | 14.61 | 0.43 | 7.90 | handover 1.85 |
| VP55-HUGE_0350-B-base-voff-s15 | pan | 75.9 | 59.8 | 1.27 | +3.55 | 16.65 | 2.45 | 14.20 | 0.50 | 8.96 | predraw 1.58 |
| VP55-HUGE_0350-B-base-voff-s15 | rest | 71.9 | 58.7 | 1.22 | +3.12 | 17.06 | 4.29 | 12.77 | 0.51 | 16.30 | idle 5.55 |
| VP55-HUGE_0350-B-base-voff-s90 | early | 69.9 (n=2, sd 3.8) | 58.0 (n=2, sd 2.1) | 1.21 | +2.93 [+1.48, +4.38] | 17.28 | 4.17 | 13.12 | 0.51 | 16.49 | idle 5.45 |
| VP55-HUGE_0350-B-base-voff-s90 | pan | 75.6 (n=2, sd 5.0) | 62.7 (n=2, sd 2.8) | 1.21 | +2.72 [+1.21, +4.23] | 15.98 | 1.45 | 14.54 | 0.51 | 6.94 | draw 1.22 |
| VP55-HUGE_0350-B-base-voff-s90 | rest | 76.4 (n=2, sd 3.2) | 64.0 (n=2, sd 4.0) | 1.20 | +2.57 [-1.30, +6.44] | 15.64 | 0.56 | 15.08 | 0.52 | 6.76 | prepare 1.28 |
| VP55-HUGE_0350-B-base-von-s90 | early | 52.8 | 56.2 | 0.94 | -1.12 | 17.88 | 2.43 | 15.44 | 0.35 | 11.57 | idle 5.00 |
| VP55-HUGE_0350-B-base-von-s90 | pan | 54.1 | 54.9 | 0.99 | -0.26 | 17.91 | 1.15 | 16.76 | 0.38 | 5.98 | predraw 1.31 |
| VP55-HUGE_0350-B-base-von-s90 | rest | 54.8 | 57.6 | 0.95 | -0.89 | 17.35 | 0.31 | 17.04 | 0.38 | 5.57 | prepare 1.12 |
| VP55-HUGE_0350-B-low-voff-s90 | early | 77.2 | 61.7 | 1.25 | +3.26 | 16.23 | 3.60 | 12.63 | 0.47 | 15.44 | idle 5.76 |
| VP55-HUGE_0350-B-low-voff-s90 | pan | 81.3 | 66.0 | 1.23 | +2.86 | 15.18 | 1.22 | 13.97 | 0.50 | 6.54 | predraw 1.28 |
| VP55-HUGE_0350-B-low-voff-s90 | rest | 86.7 | 69.8 | 1.24 | +2.80 | 14.33 | 0.30 | 14.03 | 0.51 | 6.11 | prepare 1.25 |

Reading the table `[L; I where marked]`:

- **Nowhere on this machine is the patch 2x or worse.** The ratio stock / product is 1.00-1.39 (1.43 in the early window
  of the forced CPU sync); the largest gap is the Large T200 with 21 civilisations (two pairs: 72.8 against 55.2 fps at
  rest, 1.32; 66.1 against 49.2 panning, 1.34), then Huge T350 (1.20-1.27), then Tiny T8 (1.05-1.09). With VSync on at 60 Hz the gap is gone (Tiny
  60.0 / 59.9, Huge 54.8 / 57.6 at rest): stock's own frame already misses vblanks there, and the frame rate is not quantized to 30 (no 60 -> 30 halving
  of the product) `[L]`; 0686's interim says the same for NVIDIA at 60 Hz (MC-B #20890).
- **Where the product's extra frame time goes** (gap = product frame - stock frame):
  - Large T200 rest, first pair (job `150028-4363`), gap 4.59 ms: the wait for the server's picture 2.57 ms (56 %), the
    EXE's side 1.97 ms over stock's whole frame (43 %), of which the composite's read-back copy 0.60 ms (both pairs:
    wait 2.66, copy 0.60). The server's busy time 7.87 ms a pass with the
    **units stage first (3.42 ms)**; panning: gap 5.14 ms, wait 3.02 (59 %), units 3.91 ms.
  - Huge T350 rest after the bakes, first pair (job `144616-6451`), gap 2.27 ms (both pairs +2.57): wait 0.62 ms (27 %), EXE side 1.63 ms (72 %), copy 0.52 ms; server busy
    6.50 ms, no stage over 1.3 ms.
  - So the wait (the server's frame S longer than the EXE's own work E) grows with the units on screen `[I: two saves]`, and the EXE
    side's 1.6-2.0 ms is the constant cost 0754 named (the copy, the publication, the tail; frame-cost-exe-side.md 6.2).
- **The first ~80 s after a Huge load are slower**: the server's idle slice bakes the map (render.log `idle` 5.4-5.8 ms a
  pass, 14:17:39-14:19:00 in job `140959-c398`); product 59.5 fps in the `early` window against 66.8 at rest later (stock
  72.6 / 78.7: stock also settles). A player who measures right after loading sees the worse number.
- **Low settings** (0860's set, Huge): stock gains 1.2 ms (12.70 -> 11.53 ms at rest), the product 0.6 ms (14.97 ->
  14.33): the ratio moves 1.18 -> 1.24 (one launch per arm: an indication). The server reads FOWLevel, the overlay level
  and the shadow quality through its taps but not TerrainDetailLevel, TerrainTessLevel, TerrainWaterQuality or
  TextureQuality `[C: grep of server/src and shell/composite for the keys; 0860 section 4 for TerrainDetailLevel]`, so
  the EXE's savings at Low are only partly the server's.

### 5.2 The hand-over's CPU sync fallback, forced (`ring_sync=cpu`) `[L]`

Job `20261128-153928-2df5` (2026-11-28 15:39-15:53, Huge T350 base, uncapped, early 30 s + settle 90 s, order sp):
the installed `shell_composite.ini` given `ring_sync=cpu` after the install (its installed bytes kept and put back by
SHA-256 before the removal: `ini_back_equal` true), render.log "ring sink: generation 1: 4 slots 1530x835 sync cpu
(fence handle 0x0 in pid 0)". Stock in the same job 72.9 fps at rest, 73.6 panning; the product with CPU sync 55.7 /
53.8 (early 46.5), against 66.8 / 64.6 (early 59.5) for the shipped fence sync in job `20261128-144616-6451` (the same
case, another launch): **the CPU fallback costs about 3 ms a frame on this laptop** (ratio to stock 1.31-1.37 against
1.18-1.22), the server's CPU waiting for its own GPU once a pass. Not 4x by itself on this machine `[L]`; on a card where
the server's GPU work per frame is longer, the cost grows with it `[I]`. A player's render.log names the sync of every
generation (section 9).

### 5.3 The workstation at 1440p, all High: account A's impl-0686m (not measured by this ticket)

By the MC's split (MC-B #20851, #20891) the workstation case was run by impl-0686m (epic 0686 phase 2, arm A) and its
numbers are used here as posted, desk 0136 entry **#21013** (2026-11-28 16:1x; write-up
[frame-rate-1440p-vsync.md](frame-rate-1440p-vsync.md), on main since 9499f1aef (16:18); the epic's case list and its
ranking are [frame-rate-phase2.md](frame-rate-phase2.md), which names the same never-measured factors: VSync on a visible
window, an AMD GPU, network multiplayer, beta 5's binaries):
RTX 4080, c5h-55-c, 0.1b5 installer-laid, client 2554 x 1411 hidden, every option High, AA off, uncapped, grade B (n =
2-3 per arm, 15:10-16:07):
- Large T200 (21 majors) at rest: stock 131.2 [+-10.3] against beta 5 110.6 [+-3.6] fps (+1.41 ms a frame, ratio 1.19);
  drags 155.0 against 109.1 (-45.9 [-58.0, -33.8], ratio 1.42);
- Huge T350 at rest: the product not slower (120.2 against 141.8, one launch overlapped); drags 168.9 against 147.3;
- beta 5's frame at rest on Large: head 1.53, E 4.98, wait 1.95, tail 0.56 = 9.04 ms; S 6.81 ms; 85 % of presents wait;
  server busy 7.61 ms a frame, units 2.90 ms; `ring_sync=fence` in every launch; 63-69 EXE->DLL crossings a frame at rest;
- oldpc at 60 Hz: VSync on 60.00 / 60.00 fps (no multi-refresh quantization); VSync off 184.7 against 165.0; a forced
  `ring_sync=cpu` adds 2.8 ms of hand-over a frame (the laptop's 5.2: about 3 ms).

So on all three NVIDIA machines the Large T200 at rest loses 16-26 % and panning up to 30 %, with the wait for the
server's frame as the largest part, and nothing close to the reported 4.2x.

## 6. Two vendor-dependent paths the NVIDIA machines cannot show

### 6.1 The composite reads mapped dynamic buffers back every present; the read rate depends on the GPU's driver `[L: bench; C: unit_filter.cpp]`

`perf/evidence/0867/mapread0867.cpp` (0715's `mapread` run on every hardware adapter, with WRITE_DISCARD and
WRITE_NO_OVERWRITE maps; x86, VS 2022, `build_mapread0867.cmd`), laptop job `20261128-143554-97d1`, 2026-11-28
14:46:01-14:46:08 EST, 200 rounds, median (`perf/evidence/0867/mapread-laptop-2026-11-28.txt`; not a quiet job, a
bandwidth figure):

| Read out of the pointer `Map` returns (MB/s) | Intel HD Graphics 630 (integrated, 128 MB dedicated) | NVIDIA Quadro P3000 (discrete) |
|---|---|---|
| heap -> heap 256 KB (control) | 32,363 | (same machine) |
| constant buffer 64 KB, discard | 46,812 | 28,494 |
| vertex buffer 256 KB, discard / no_overwrite | **29,454 / 29,454** | **358 / 370** |
| vertex buffer 4 MB, discard / no_overwrite | 11,661 / 11,987 | 356 / 361 |

- The integrated GPU hands out cached system memory for dynamic vertex buffers; the NVIDIA driver hands out
  uncached memory (write-combined), 80x slower to read (0715 measured 118-249 MB/s on the RTX 4080 and 501 MB/s on the
  RTX 2080, `research/05-graphics-composition/frame-cost-exe-side.md` 1.6).
- What the composite reads `[C: shell/composite/unit_filter.cpp, the 0719 block comment]`: since 0719 a WRITE_DISCARD map
  of a buffer the copy wants is staged in ordinary memory, but "every other Map (WRITE_NO_OVERWRITE, WRITE, the read
  maps, constant buffers, a full table) is the direct path as before: the EXE writes the driver's memory itself", and the
  tail of unwritten pages is read from the driver's memory (0758: streaming loads). Live on the laptop that costs
  `copy_ms` 0.15-0.18 ms per present on Tiny and 0.35-0.52 ms on Huge (section 5), with `map_direct` about 45,000 maps a
  second on Huge `[L]`.
- **No AMD discrete GPU was measured**: the project has none (workstation RTX 4080, oldpc RTX 2080, laptop Quadro
  P3000). Every report with hardware so far names an AMD GPU (RX 9070 XT, the 5x report; RX 6800 / 6800 XT, 0860's and
  upstream 13695's reporter; the Ryzen 8840HS's Radeon 780M named in the ticket). If an AMD driver hands out dynamic
  vertex buffers in device memory behind the PCIe BAR (Smart Access Memory / resizable BAR), CPU reads of it run at a few
  to a few tens of MB/s `[I: general PCIe behaviour, not measured here]`, and the same 100-250 KB a present would cost
  several to tens of ms on the EXE's render thread: enough for a 4x drop with the GPU mostly idle. Unverified; the
  reporter's `shell_composite.log` (`modelfilter 1s:` `copy_ms`, `tail_kb`, `published`) settles it (section 9).

### 6.2 The hand-over falls back to CPU sync when the shared fence cannot be made or opened `[C: shell/frame/ring_sink.cpp, ring_source.cpp]`

The server's ring sink signals a shared `ID3D11Fence` after each frame and the composite queues a GPU-side `Wait` on it
(`ring_sync=fence`, the shipped value; laptop: "ring sink: generation 1: 4 slots 1530x835 sync fence"). When the fence
cannot be created (`CreateFence(SHARED)/CreateSharedHandle failed`), duplicated into the EXE ("fence handle not
duplicated into pid ...: CPU sync for this generation") or opened by the EXE's device ("ring source: fence ... not
opened (...): CPU sync requested"), the generation runs `VPSYNC_CPU`: the server ends each frame with a query and spins
on `GetData` until its GPU has finished (`ring_sink.cpp` end(), bounded 2 s). That serialises the server's CPU and GPU
once a frame. Whether an AMD driver takes this path is not known; its cost on NVIDIA is measured in 5.2.

## 7. Multiplayer: not measured

The 5x report is a multiplayer game. No case here is multiplayer: the test machines have no LAN pair of instances set
up, and every save is single-player. What a network game adds per frame in the EXE and through the proxy (the net
message pump, the DLL calls it makes) was not read or timed `[open]`. Proposed as its own ticket (section 8, P4).

## 8. Ranked causes and proposed tickets (for the MC to file under epic 0686 at p9; none filed here)

Ranked by what could make 4-5x, then by measured share. Shares are of the product's extra frame time on the laptop
(section 5.1), one launch per arm (grade B at best, PERFORMANCE.md 2.6), unless marked.

| # | Cause | Measured share / evidence | Proposed ticket |
|---|---|---|---|
| 1 | **A vendor-dependent path the NVIDIA machines cannot show**: the composite's per-present read of driver-mapped dynamic buffers (6.1) or the hand-over's CPU sync fallback (6.2), on the AMD GPUs every report names | not measured on AMD (no machine); on NVIDIA the copy is 0.15-0.73 ms a present (11-16 % of the gap); the read-back rate differs 80x between two vendors on one laptop `[L]`; CPU sync cost: 5.2 | **P1 (p9) "The AMD arm"**: one AMD discrete GPU's numbers: (a) read a reporter's `vp64helper report` with `an0867.py --report` (sync mode, `copy_ms`, wait, server busy); (b) `mapread0867.exe` on an AMD card (a volunteer or a machine the owner provides; shipping a test binary to a player needs the owner's word); (c) if a machine comes, this ticket's job on it. Acceptance: the AMD frame's split with the cause named |
| 2 | **The wait for the server's picture grows with the units on screen** (S > E): the units stage is the server's largest stage on the 21-civ Large T200 | Large T200: 2.57 ms of 4.59 at rest (56 %), 3.02 of 5.14 panning (59 %), units 3.42-3.91 ms a pass; Huge T350: 0.62 of 2.27 (27 %) | **P2 (p9) "Units stage cost per visible unit"**: the units stage's time against units drawn (render.log `units 1s:` `drawn`, `job_ms`, `join_wait_ms`) on the Large T200 and a units-dense multiplayer-sized view; the begin's worker slowdown (pan-coherence.md 5.16.3 (b)) and record-ahead's reach (0753) on this case; target S <= E there |
| 3 | **The EXE's own side costs 1.6-2.0 ms more than stock's whole frame** | 43 % (Large) to 72 % (Huge) of the gap; the copy is 0.5-0.7 ms of it | already open as route (b) of the frame-gap note (`architect-2026-11-25-frame-gap-route.md` 6.3, 0757/0758): no new ticket; the copy row merges into P3 |
| 4 | **The copy reads the driver's memory for every non-DISCARD map and the tail** (6.1) | 0.15-0.73 ms on NVIDIA; vendor-dependent, possibly tens of ms on AMD `[I]` | **P3 (p9) "No CPU read of driver memory in the composite's copy"**: stage WRITE_NO_OVERWRITE and WRITE maps of the buffers the copy wants as 0719 stages DISCARD maps (or take the bytes from a CPU-side source), so no byte the copy reads comes from the driver's pointer; acceptance: `tail_kb` and direct reads 0, `copy_ms` down, rule A and the 0719 verify mode clean |
| 5 | **Multiplayer's per-frame work** | not measured (7) | **P4 (p9, MC-B #20816) "A multiplayer frame-rate case"**: two Goldberg instances in a LAN game on one machine (or two test machines), stock against beta 5, the same view; the proxy's calls a frame (`vpproxy-calls.tsv`) in single player against multiplayer |
| 6 | **The post-load bakes** (the server's idle slice, ~80 s after a Huge load) | product 59.5 fps early against 66.8 at rest (Huge, +1.9 ms a frame for ~80 s) | **P5 (p8) "Idle bakes inside the frame budget"**: bound the idle slice so a bake pass never makes S > E, or say in the release notes that the first minute after a load is slower; acceptance: the early window within 0.5 ms of rest |
| 7 | **Low settings help stock more than the product** | Huge: stock -1.2 ms, product -0.6 ms at the 0860 set (one launch per arm) | none now: fold into P2's series (a `low` arm) |
| - | VSync quantization | refuted on NVIDIA at 60 Hz (5.1) | none |
| - | A cross-adapter hand-over on hybrid laptops | refuted (3: the server follows the composite's adapter) | none |

## 9. What a reporter should send

1. **The machine**: CPU, GPU model and driver version, RAM, Windows version, desktop or laptop; for AMD cards whether
   Smart Access Memory / Resizable BAR is on.
2. **The display**: resolution, windowed or full screen, the monitor's refresh rate, VSync on or off; the whole
   `Documents\My Games\Sid Meier's Civilization 5\GraphicsSettingsDX11.ini`.
3. **The game**: map size, turn, number of civilizations, single player or multiplayer (how many humans), and the view
   (zoomed in or out, the strategic view).
4. **The numbers**: the frame rate with the patch and with stock (the 32-bit game) at the same view, and what measured
   it (the overlay's name).
5. **The logs, from a slow session** (play a minute in the slow view, then quit to the desktop from there, without
   loading anything else first):
   - with 0.1b5h1 or later: `vp64helper report` (ticket 0861; `research/06-tooling-and-workflows/diagnostic-report.md`)
     and the zip it writes under `VP64\reports\`. It keeps the first 64 KB and the last 192 KB of a large log, so the
     last 25-30 s of the session must be the slow part `[L: the Large T200 product run wrote 6.0 KB a second to
     shell_composite.log and 8.1 KB a second to render.log, so 192 KB hold about 32 s and 24 s]`;
   - with 0.1b5: `Logs\shell_composite.log` and the newest folder `Logs\VP64\run\<yyyymmdd-hhmmss>-<pid>-<n>\` (its
     `render.log` and `server.log`), all under `Documents\My Games\Sid Meier's Civilization 5\`.
6. **What we read in them** (`python -I -X utf8 perf/evidence/0867/an0867.py --report <folder>`): the frame
   (`stats` `ft_mean`), the wait for the server's picture (`lockstep 1s:`), the EXE's own side, the server's busy time per
   pass and its top stages (`pass 1s:`), the composite's read-back (`modelfilter 1s:` `copy_ms`, `tail_kb`), the
   hand-over's sync (render.log `ring sink: generation N: ... sync fence|cpu`; a `fence ... not opened` or
   `CreateFence(SHARED)` line means the CPU fallback of 6.2), the adapter each side used (render.log `using adapter`,
   a `device re-created on its adapter` line) and the video memory (`vidmem 10s:`).

## 10. Not verified

- **No AMD GPU and no multiplayer game were measured**; causes 1 and 5 of section 8 are hypotheses from the code and
  from the reports' hardware. The PCIe read rate quoted in 6.1 is general knowledge, not a measurement.
- **Statistics**: one launch per arm per case on the laptop except Huge T350 base uncapped after the bakes (two pairs:
  paired product - stock +2.57 ms at rest, 95 % [-1.30, +6.44]; +2.72 ms panning [+1.21, +4.23]) and Large T200 base
  (two pairs: +4.37 ms at rest [+1.52, +7.21], +5.18 panning [+4.64, +5.72]). Grade B at best (PERFORMANCE.md 2.6): no case has the six interleaved runs per arm a grade A needs;
  the ratios are indications, the "never 2x" result is far outside their spread. Every laptop proof: `alone=True
  undisturbed=False` (Defender, MemCompression, 0.17-0.22 foreign cores).
- **The order within a job is fixed** (the arm order alternates between jobs, `sp` / `ps`, never within one); the
  first set's 15 s settle measured into the Huge bakes and is kept apart (`-s15` rows).
- **The laptop runs EXE build 4390913** (its Steam EXE), the players and the workstation 26577625.
- **The laptop's back buffer is 1530 x 835**; no laptop row is at 1080p or 1440p (3).
- **The `low` set's effect** rests on one launch per arm.
- **The pan** is posted left-button drags (9-10 a window); that the camera moved the same in both arms was not checked
  frame by frame (no camera sampler on the laptop), only that the drags were posted.
- The composite's `stats` `comp_mean` includes the lockstep wait (it tracks `wait_ms`), so it is not a separate stage
  `[I]`; it is in `summary.json` but not used.

## 11. Commands (for the runbook; the runbook itself is not in this ticket's touches)

```
# one laptop pair: stock, then beta 5 laid by its installer, the same copy, save and settings (a quiet headed job)
CASES="<SAVE>:<base|low>:<sp|ps>[:csv|:KEY=VALUE]" OUT=F:/c5-64bit-work/<t>/laptop [VSYNC=on|off] [RES=1920x1080] \
  [JOBARGS="--early-s 30 --settle 90"] [INSTALLER=<.exe>] bash perf/evidence/0867/series0867.sh
# the table (fps, Welch and paired differences, the product's split from its shipped logs)
python -I -X utf8 perf/evidence/0867/an0867.py <fetch root> [<fetch root> ...] --json OUT.json --tsv OUT.tsv
# a player's diagnostic report (vp64helper report) or any folder with shell_composite.log and render.log
python -I -X utf8 perf/evidence/0867/an0867.py --report <folder>
# the read-back rate of mapped dynamic buffers on every adapter of a machine (x86, VS 2022)
perf\evidence\0867\build_mapread0867.cmd      # -> C:\c5-64bit-work\0867\mapread\mapread0867.exe
mapread0867.exe 200                           # on a test host: tb.py submit --headed --file <exe>=mr/mapread0867.exe -- "%TESTBED_BIN%\mr\mapread0867.exe" 200
# the workstation driver (written, not run: MC-B gave the window to impl-0686m)
INST=<c5h-55-x> [ROOT=F:/c5-instances] bash perf/evidence/0867/ws0867.sh claim|begin|run|series|finish
```
Times `[L]`: a Tiny pair about 9 min, a Huge or Large pair with the 30 s early window and 90 s settle 14-15 min (two
loads of 2-4 min, the installer's install 8-25 s and removal, the windows); the bench 7 s.

