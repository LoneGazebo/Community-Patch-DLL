# Frame rate at 1440p, every option High, VSync on and off: stock against beta 5 (epic 0686 phase 2, measurement m1440)

Written 2026-11-28 14:07-16:11 EST by impl-0686m (lead-0686, account A, branch `task-0686-m1440`). Status: done;
method written before the runs (14:07), results after them. Confidence marks: `[C]` read in code or a
file, `[L]` measured live, `[I]` inferred.

## 1. Why

A beta 5 player reported 33 fps with the patch against 140 fps on stock in the same view, mid-game in a multiplayer
game: AMD RX 9070 XT, Ryzen 5 5800X3D, 2560 x 1440 windowed, every video option High, AA off, VSync ON; the GPU at 18 %
(stock 31 %) and the CPU at 30 % (stock 49 %) (docs/briefs/epic-0686-frame-rate.md). Phase 1 measured beta 4 on the
workstation's RTX 4080 at 2554 x 1411, hidden, vsync OFF, on the huge T350 save: 115 fps against stock's 170, a
constant +3 ms a frame (research/05-graphics-composition/pan-coherence.md 5.19). Two conditions of the report had never
been measured:

1. VSync ON with exact lockstep. A hidden workstation window does not bind `WaitForVSync`, so every workstation run so far
   ran unsynchronised in effect.
2. Every quality option at High (checked here: the workstation instances' `GraphicsSettingsDX11.ini` already holds the
   High values, section 2.1, so phase 1's runs were at High too `[C]` for c5h-new-a's file; c5h-new-b not re-read).

Account B's ticket 0867 covers the laptop and the workstation at 1080p on default/low settings; it is not repeated here.

## 2. Settings

### 2.1 "High" in the game's own options menu `[C]`

`Assets/UI/Options/OptionsMenu.lua` of the install (read only, c5h-new-a's copy, 2026-11-28) writes these keys through
`OptionsManager.Set*_Cached(level)`; the pull-down's top entry ("High") is the level below:

| menu | ini key (`[GraphicsDetailSettings]` / `[LeaderheadSettings]`) | High |
|---|---|---|
| Leader quality | LeaderQuality | 3 |
| Overlay detail | OverlayLevel | 2 |
| Shadow quality | ShadowLevel | 3 |
| Fog of war | FOWLevel | 3 |
| Terrain detail | TerrainDetailLevel | 3 |
| Terrain tessellation | TerrainTessLevel | 2 |
| Terrain shadows | TerrainShadowQuality | 3 |
| Water quality | TerrainWaterQuality | 2 |
| Texture quality | TextureQuality | 1 |
| Anti-aliasing off | `[UserSettings]` MSAASamples | 1 |
| VSync | `[UserSettings]` WaitForVSync | 0 / 1 per arm |

The check boxes (HD strategic view, fade shadows, GPU texture decode, minimise grey tiles) are left as each instance has
them and recorded per run.

### 2.2 Builds

- **Beta 5 (0.1b5)**, the build players have (0.1b5h1 had not shipped at 14:00 on 2026-11-28; docs/MC-STATE.md: its take
  0853 is running on account B): installer `%USERPROFILE%/Desktop/c5-64bit-patch-deliverables/0.1b5/VP64-Patch-0.1b5-for-VP5.5.exe`,
  SHA-256 `c49187eedf73ebf768ddf5a75ad2f321cdf0fb6ec1d596b0a26cfae2a8e3055c` (checked 2026-11-28). Its payload `std`:
  server.exe `5bda9674...`, x64 DLL `8ffaa9d1...`, proxy `14a7ed93...`, composite `a0435a2e...`, shipped
  `shell_composite.ini` `b089cff3...`, purity.tsv `fe969acd...` (`C:/c5-64bit-work/0686/m1440/ship-b5/SHA256.txt`,
  made by `perf/evidence/0686/m1440/mkship_m1440.sh`, which checks the proxy and composite against
  `build-record.json`). Release option set i3: `[Renderer]` ServerRenderer, ServerUnits, ServerCities, ServerLandmarks,
  ServerFarmFields, ServerCombat = 1, ServerArc, ServerPath = 0; `[Performance]` AiDrainUnordered 1, AiSkipVisualDrain 1,
  AiUpdateTickMs 0, GameEventsOneCrossing 0, HiddenEmbarks 1.
- The shipped composite ini: `lockstep=1 lockstep_mode=exact lockstep_bound_us=8000 handover=ring ring_slots=4
  ring_sync=fence pacing=1 trace_frames=2` `[C]`.
- Stock: each instance's own VP 5.5 32-bit DLL (named per run).

## 3. Arm B: oldpc, visible window, VSync on against off

### 3.1 Method `[C]` (the scripts)

The quiet testbed `oldpc` (i7-6700K 4C/8T, 16 GB, RTX 2080; tools/testbed/hosts/oldpc.json), its VP 5.5 copy `tb1-55`
(the machine's own Steam EXE), the save `VP55-HUGE_0350-B` (huge, turn 350, player 0 Egypt, 22 majors; quiet-testbed.md
34). One quiet headed testbed job per launch, each submitted after the one before ended:

```
SHIP=C:/c5-64bit-work/0686/m1440/ship-b5 bash perf/evidence/0686/m1440/mkship_m1440.sh
SHIP=C:/c5-64bit-work/0686/m1440/ship-b5 OUT=C:/c5-64bit-work/0686/m1440/oldpc \
  ARMS="S1 S0 P1 P0 P0 P1 S0 S1 S1 S0 P1 P0 C1" bash perf/evidence/0686/m1440/series_m1440.sh
```

The job is `perf/evidence/0686/m1440/job_m1440.py`: `shell/evidence/0754/job0754.py` (itself
`perf/evidence/5043/job5043.py`) with three changes:
1. after the prep's backup, the section 2.1 keys and `WaitForVSync = M1440_VSYNC` written into the copy's
   `GraphicsSettingsDX11.ini` (it is in `backup.standard_files`: restored by SHA-256 with the rest; the before values
   and both hashes go to `out/m1440.json`), job5043's `LoggingEnabled = 0` kept;
2. product arms: beta 5's binaries laid by `product_path.prep` (D28 layout, `pack=0`) plus the pack's `purity.tsv`
   beside the x64 DLL and the SHIPPED `shell_composite.ini` (job5043's ship_extras), `lockstep_csv=1` and
   `lockstep_probe=1` (job0754), the TEST ONLY `render_pass_long_ms=8` through `vpproxy.ini server_cfg_extra` (unset
   before the restore); arm C also `ring_sync=cpu`;
3. the display mode (EnumDisplaySettingsW: size and refresh rate) recorded at the start.

Arms: S = stock, P = the product with no input (job5043's `idle`), C = the product with `ring_sync=cpu`; the digit is
`WaitForVSync`. Order ABBA x 3: S1 S0 P1 P0 | P0 P1 S0 S1 | S1 S0 P1 P0, then C1 if time allows. Each job: launch
`--timing` (no harness frame cap), the load's camera, 20 s settle, the human seat checked, 10 s still, then a 60 s window
at rest with job5043's Lua frame hook (`Events.LocalMachineAppUpdate`, `os.clock()` 1 ms bins: every EXE frame), the
in-game exit, restore by SHA-256, `provision.py verify`.

Not the installer's layout: the payload's binaries are laid by product_path with `pack=0` and the purity list, as every
earlier testbed product arm (0753, 0754, 0810); the D33 `config.ini` comes from product_path, the composite ini and
option set are the release's. `[I]` the frame path is the same; not verified against an installer-laid copy on oldpc.

What it reads per arm: presents a second (the EXE's frames in the window; in the product each present is one exact
lockstep frame), new world pictures a second (lockstep CSV rows with a fresh server frame), the frame interval
histogram against whole refresh intervals of the panel, head / E / wait / tail (`shell/evidence/0715/split0715.py`), S
by stage (`server/evidence/0689/split0689.py`, the `handover` stage), the Present call's own time from the probe CSV
(the previous Present's return `tPrevRet` against this frame's present stamp), and the composite's `ring_sync=`,
`ring_fence_waits`, `ring_claim_retries`.

Hypothesis under test: with VSync on, the serial chain of an exact-lockstep frame (head + S + the ring hand-over + tail)
does not fit one refresh interval and rounds up to 2-4 intervals, or the EXE's own vsync path waits on the GPU.

### 3.2 Results `[L]` (2026-11-28 14:19-15:38 EST, oldpc)

The machine and the run: panel 1920 x 1080 at **60 Hz** (EnumDisplaySettingsW in the job), the copy's window 1920 x 1080
(client 1914 x 1051; oldpc's screen cannot hold 2560 x 1440), HAGS `HwSchMode` **absent** (read in the job, read only;
the workstation's is absent too, lead-0686 14:13), Python 3.8.5. The copy `tb1-55`'s `GraphicsSettingsDX11.ini` already
had every High value and `WaitForVSync = 1` (`17a0f7fc...`); the job changed only `WaitForVSync` in the off arms. Stock =
the copy's -ia DLL `63e997c1...` (Release-5.5 + the Lua channel). 13 quiet headed jobs, ABBA, every one `done` rc 0 and
restored by hash (`restored_equal_before`), the testbed's quiet proof `alone=True`, `undisturbed=False` with
foreign_cores 0.11-0.16 (the logged-on session). Jobs: `C:/c5-64bit-work/0686/m1440/oldpc/jobs.txt` (S1 b611, S0 03e6,
P1 4f10, P0 cc52, P0 2375, P1 d192, S0 d69d, S1 ad0b, S1 d541, S0 eaa3, P1 5c7a, P0 2b62, C1 5af2; ids
`20261128-HHMMSS-xxxx`). The table: `perf/evidence/0686/m1440/oldpc-an.txt` (`an_m1440.py`). The first five jobs of
14:06-14:17 (`failed-mods/`) never reached a game (the job5043 `a.mods` trap, runbook 4.34) and were restored clean.

The 60 s window at rest on the huge T350 save, launch means with t 95 % intervals (n = 3 per arm; C n = 1):

| arm | fps | frame ms | at 1 refresh (16.7 ms) | new world pictures/s | head | E | wait | tail | S | Present call |
|---|---|---|---|---|---|---|---|---|---|---|
| stock, vsync on | 60.00 [+-0.00] | 16.67 | 99 % | (60) | - | - | - | - | - | - |
| beta 5, vsync on | 60.00 [+-0.00] | 16.67 | 98 % | 60.00 | 12.10 | 4.15 | 0.11 | 0.30 | 4.03 | 11.48 [+-0.11] |
| beta 5, vsync on, `ring_sync=cpu` | 60.00 | 16.67 | 97 % | 60.00 | 9.53 | 4.20 | 2.63 | 0.29 | 6.80 | 8.91 |
| stock, vsync off | 184.71 [+-0.72] | 5.41 | - | (185) | - | - | - | - | - | - |
| beta 5, vsync off | 164.98 [+-4.68] | 6.06 [+-0.17] | - | 164.98 | 1.13 | 4.16 | 0.45 | 0.31 | 4.52 | 0.50 [+-0.01] |

Differences (Welch 95 %): vsync on, beta 5 - stock **0.00 [+-0.00] fps**; vsync off, beta 5 - stock **-19.7 [+-4.7] fps**
(-10.7 %, +0.65 ms a frame). The frame interval histograms (the Lua hook's 1 ms bins): with vsync on 97-99 % of every
arm's frames lie within 1.5 ms of one refresh period, none near two or more.

**VSync does not quantize the product's frame at 60 Hz** `[L]`. Under exact lockstep the product's serial chain after
the Present returns is E + wait + tail = 4.6 ms (plus about 0.6 ms of the head outside Present), well inside one 16.7 ms
refresh; the vsync wait sits inside the EXE's Present call (11.5 ms of the 16.7), exactly as stock's. Every frame is a
new world picture (60 new pictures a second, kind `exact`). The server's pass per drawn frame at rest is 4.9-5.2 ms busy
(`draw` 1.4, `models` 0.55, `predraw` 0.5-0.7, `terrain` 0.5, `handover` 0.21-0.23, `slot` 0).

**The CPU fallback (`ring_sync=cpu`, arm C)** `[L]`, n = 1: `ring_sync=2` (`VPSYNC_CPU`), `ring_fence_waits=0`; the
server's `handover` stage grows from 0.23 to 3.03 ms per drawn frame (its own GPU time now waited on the CPU), S from 4.03
to 6.80 ms and the lockstep wait from 0.11 to 2.63 ms (98 % of frames waited); at 60 Hz it still fits one refresh. With
vsync off it would add about 2.8 ms to every product frame `[I]` (not run).

**EXE->DLL calls at rest** (the proxy's counter snapshots over the 60 s window, job5043's `idle-end` block) `[L]`: 58.1
[+-0.5] calls cross to the server per frame with vsync off (165 fps: about 9,600 a second) and 120.4 [+-2.0] with vsync
on (60 fps: about 7,200 a second); 569-575 more per frame are answered locally from the purity list. So part of the
crossing traffic is per second rather than per frame `[I]`. This is the single-player baseline (the huge save, 22
majors, at rest) for the multiplayer question.

## 4. Arm A: the workstation, hidden, 1440p, every option High

### 4.1 Method `[C]` (the scripts)

Grade: INDICATION (COMMON 23). The workstation was busy with hotfix 0.1b5h1's take (0853, account B) and other
games; MC-B granted the launches (desk 0686 #20833, 2026-11-28 14:10) without a quiet window; each launch records
`quietlock.py check` beside it (`<W>/<label>/quietlock-check.txt`).

- Machine: the workstation, RTX 4080; its panel reads 2560 x 1440 at **165 Hz** (EnumDisplaySettingsW, 2026-11-28
  14:0x `[L]`). The game window is hidden (cloaked), so `WaitForVSync` does not bind there (the reason arm B exists);
  the ini is set to `WaitForVSync = 0` as in phase 1.
- Instance: `c5h-55-c` (mods55, EXE 26577625, on C:), claimed by impl-0686m 14:11-19:11. Its 32-bit DLL at rest is the
  Release-5.5 -ia DLL `63e997c1...` (the release plus the Lua channel); the stock arms run on it. The product arms put the
  player's release DLL `fd2fc01f...` (`C:/c5-64bit-work/keep/vp-release/vp-Release-5.5/user/MODS/(1) Community Patch/`)
  in first, because the installer accepts only a release DLL, then run the 0.1b5 installer (runbook 3.4), and after the
  launch remove it and put the -ia DLL back. So the product arms are the installer-laid layout with `pack=1` and the
  player's options as shipped.
- Product test keys, both put back by SHA-256 before each removal: `lockstep_csv=1` in the installed
  `shell_composite.ini`, and the TEST ONLY `render_pass_long_ms=8` through `vpproxy.ini server_cfg_extra`.
- Graphics: the instance's `GraphicsSettingsDX11.ini` (SHA-256 `f1d9cf01...` before) already held every section 2.1
  High value and `MSAASamples = 1`, `WindowResX/Y = 2560 x 1440`, `FullScreen = 0`; the only change is `WaitForVSync`
  1 -> 0 (`46e1a374...` during the series). `UserSettings.ini` is backed up by SHA-256 as well (MC-B's condition).
- Saves, copies under their own names: `M1440-VP55-HUGE_0350-B` (huge, turn 350, `87fbdfec...`, from
  `F:/c5-64bit-work/0771/saves/`) and `M1440-VP55-LARGE-T200` (Large Communitu_79a, 21 majors, Medieval, turn 200,
  `699e9bde...`, the kit's `HI-KIT-MEDIEVAL-LARGE-55-T200`). There is no Standard mid-game VP 5.5 save on the workstation
  (the only Standard one, `MPK55-STD-T0019`, is turn 19 and in the modpack form); the Large T200 save stands in for a
  multiplayer-sized mid-game map.
- Beta 4: there is no VP 5.5 layout of beta 4 (beta 4 was built for VP 5.4.8, `C:/c5-64bit-work/cand6`), so arm A is
  stock against beta 5 only; phase 1 (pan-coherence.md 5.19) is the beta 4 number on 5.4.8.
- Per launch: `frontend.py prepare --mods cp,vp,eui --load <save>`, `cli.py launch --timing` (hidden, uncapped), in game,
  dismiss, AI autoplay off, then `rest_m1440.py`: job5043's Lua frame hook (`Events.LocalMachineAppUpdate`, `os.clock()`,
  1 ms bins, the same chunk in both arms), 20 s settle, a 60 s window at rest whose QPC bounds go to `marks.tsv` as a
  `hold` row; then `server/evidence/0748/ws0748.py --drags 6 --step-ms 5 --quick on` (0748's drags from rest with the
  camera sampler; its set-up Lua looks at the capital first), the safe stop, the logs moved out of `Logs`.
- Order (12 launches, alternating so each pair of neighbours is one stock and one product):
  S:H P:H P:L S:L P:H S:H S:L P:L S:H P:H P:L S:L (S stock, P beta 5; H huge, L Large).

```
export ROOT=$(cygpath -m "$USERPROFILE")/c5-instances INST=c5h-55-c
bash perf/evidence/0686/m1440/ws_m1440.sh claim
bash perf/evidence/0686/m1440/ws_m1440.sh begin
bash perf/evidence/0686/m1440/ws_m1440.sh series            # W=C:/c5-64bit-work/0686/m1440/ws; W/DEADLINE, W/STOP
bash perf/evidence/0686/m1440/ws_m1440.sh finish
```

### 4.2 Results `[L]` (2026-11-28 14:12-16:07 EST, c5h-55-c)

Three tiers, kept apart (`an_ws_m1440.py` prints each; `perf/evidence/0686/m1440/ws/ws-an.txt`):
- **indication**, launches 1-7 (14:12-14:52), no hold, the machine busy with 0853's take and impl-0865b's suites;
- **held-overlapped**, 101-103 (14:53-15:10), quiet-lock holds taken `--overlap` while impl-0865b's suites still ran
  (each hold recorded DISTURBED);
- **window**, 104-106, 201-206, 211-212 (15:10-16:07), the MC's window (#20891) after impl-0865b's suites ended (15:05,
  desk 0136), each launch under its own hold (`--overlap` kept as a guard, no other owner's heavy job registered); the
  release summaries: total CPU mean 23-37 %, max 39-66 %, the busy processes our own game, its server and short
  `tb.py` / analysis runs (`perf/evidence/0686/m1440/ws/holds.txt`; PL201's hold had one of my own analysis runs, 34 %
  of one CPU for 2.5 min). Grade: one machine, 2-3 launches per arm, not PERFORMANCE.md's six: B.

Every product launch: the installer's layout (`pack ... ok: release Release-5.5, 32-bit DLL fd2fc01f ... purity
fe969acd`), `ring_sync=fence`, `sync fence` in the server's ring sink, the removal's tree diff identical outside the run
outputs every time.

**At rest, 60 s window (the Lua frame hook), window tier, launch means with t 95 %:**

| save | stock fps | beta 5 fps | beta 5 - stock (Welch 95 %) | stock frame ms | beta 5 frame ms |
|---|---|---|---|---|---|
| Large T200 (21 majors, Medieval) | 131.2 [+-10.3] (n=3) | 110.6 [+-3.6] (n=3) | **-20.6 [+-10.9] fps**, +1.41 [+-0.67] ms | 7.63 | 9.04 |
| huge T350 (22 majors) | 120.2 [+-4.7] (n=3) | 145.4 [+-98.5] (n=2) | +25.2 [+-99.5] fps; with PH103 (overlapped) n=3: 141.8 [+-24.9], +21.5 [+-25.4] | 8.32 | 6.90 |

The beta 5 launches on the huge save were 137.7, 153.2 (window) and 134.4 fps (overlapped); stock 118.2, 120.6, 122.0.
**On the huge save at rest the product is not slower than stock here**: stock's own EXE frame at rest is 8.3 ms
there, the product's 6.5-7.4 ms.

The product's frame at rest, window tier (lockstep CSV over the window; S = the server's publish -> ready):

| save | head | E | wait | tail | interval | S | waited | server busy per drawn frame | top stage |
|---|---|---|---|---|---|---|---|---|---|
| Large T200 | 1.53 | 4.98 | 1.95 | 0.56 | 9.04 | 6.81 | 85 % | 7.61 ms | `units` 2.90 ms, `models` 0.87 |
| huge T350 | 1.25 | 4.06 | 1.18 | 0.39 | 6.90 | 5.04 | 79 % | 5.89 ms | `draw` 1.56, `models` 0.56, `predraw` 0.54 |

`pass long:` lines (>= 8 ms) at rest: Large `top=units` (379-963 per launch); huge mostly `top=idle` (the tile source's
idle slice, 119-260 per launch), some `top=slot` (20-314). `slot` per drawn frame 0-0.38 ms.

**While dragging** (0748's drags, the camera sampler; per drag after the first, held tiers; stock = EXE frames with a
new camera, product = the composite's presents of the server's picture; `drags-H.txt`, `drags-L.txt`):

| save | window | stock fps | beta 5 fps | beta 5 - stock [95 %] (mdd) |
|---|---|---|---|---|
| huge | W1 0-250 ms | 180.0 (n=15) | 150.8 (n=15) | -29.2 [-44.7, -13.7] (21.8) |
| huge | W3 500-1000 ms | 168.9 (n=13) | 147.3 (n=12) | -21.6 [-30.0, -13.2] (11.9) |
| Large | W1 | 158.8 (n=20) | 112.6 (n=20) | -46.2 [-57.5, -35.0] (15.9) |
| Large | W3 | 155.0 (n=20) | 109.1 (n=20) | -45.9 [-58.0, -33.8] (17.1) |

These are drags, not launches: the intervals treat drags as independent (an0748.py's method), so they are narrower than
launch-level ones. Stock's EXE frame rate rises while dragging (huge: 120 at rest by the hook, 169-180 dragging by the
camera sampler) `[L]`; why stock's at-rest frame is slower than its dragging frame is not established `[I]`: a
different meter (the hook counts every EXE update, the sampler only frames with a new camera, which cannot exceed the
first) cannot make the moving number higher, so the EXE itself does less per frame while the camera moves (likely its
own at-rest work, e.g. hover or animation updates, not verified).

**EXE->DLL calls at rest** (the proxy's snapshots over the 60 s window) `[L]`: Large 69.1 [+-1.5] crossing per frame
(about 7,600 a second at 110 fps), 571 answered locally; huge 62.9-63.9 crossing (about 9,100 a second), 575 local. While
dragging: not counted (the snapshot was taken only around the rest window).

**Indication tier** (busy machine, n = 1-2, wide intervals): huge stock 74.0 / 97.0 fps against beta 5 111.5 / 120.2;
Large stock 124.8 / 108.5 against beta 5 96.3. SH1's 74 fps ran beside 0853's take and impl-0865b's suites: a load
effect, as the lead suspected (the clean stock launches read 118-122).

## 5. Reading

**Nothing measured here comes near the report's 4.2x (33 against 140 fps, about 30 ms a frame)** `[L]` for NVIDIA:
- VSync at 60 Hz quantizes nothing: both arms sit at one refresh (60.0 fps), the product's chain after Present is 4.6 ms
  (section 3.2);
- every option High is what phase 1 already ran (the instances' ini held the High values);
- at 2554 x 1411 hidden on the RTX 4080 the product is -15.7 % on the Large T200 map at rest (110.6 against 131.2 fps,
  +1.41 ms a frame) and about -29 % while dragging there (109-113 against 155-159), and not slower at rest on the huge
  map (141.8 against 120.2); on oldpc's RTX 2080 at 1080p uncapped -10.7 % at rest on the huge map.

Where the product's frame goes, by measured share (window tier and oldpc):
1. **The server's pass on the critical branch: the `units` stage on a unit-dense map** `[L]`. Large T200 at rest: S 6.81
   ms against the EXE's E 4.98 ms, so 85 % of presents wait, 1.95 ms a frame (22 % of the 9.04-ms interval); the
   server's busy 7.61 ms per drawn frame of which `units` 2.90 ms (38 %), `models` 0.87. On the huge save (fewer units in
   view) `units` is 0.23 ms and the wait 1.18 ms.
2. **The EXE side of the product frame** `[L]`: head + E + tail = 7.07 ms on Large (1.53 + 4.98 + 0.56), against stock's
   whole 7.63-ms frame; head and tail (the composite's Present-hook taps and its take/draw, 2.1 ms) are the patch's
   own share, E is the EXE's work with the systems the patch leaves on.
3. **The CPU fallback of the hand-over, if a driver takes it** `[L]` on NVIDIA by forcing it: the server's `handover`
   stage 0.23 -> 3.03 ms per frame, S +2.8 ms, the lockstep wait 0.11 -> 2.63 ms (oldpc, vsync on, n = 1). Whether AMD
   takes it is NOT verified (section 5.1 names the log lines that would show it).

What would make 30 ms a frame is not among these `[I]`: a 2.8-ms fallback plus a 2-ms wait does not reach it at 1440p on
a 9070 XT-class GPU. The open candidates, none measured here:
- the multiplayer path (the report's game was multiplayer; the crossings at rest are 58-121 per frame, about 7,000-9,600
  a second, in single player);
- AMD's driver behaviour in the shared-fence or keyed hand-over (the player's `render.log` `ring sink:` lines and the
  composite's `ring_sync=` would show the mode);
- a high-refresh panel with vsync on: at 144-165 Hz an 8-9 ms chain would round to two periods (72-82 fps), not 33,
  if presents wait per vblank `[I]`; the player's refresh rate is unknown, and no high-refresh visible window was
  available (the workstation's 165 Hz panel cannot be used: no visible game window there).

### 5.1 The hand-over's sync mode and why it could fall back `[C]` (code read 2026-11-28)

Every product launch of this study ran with the shared fence: the composite's config line `ring_sync=fence`, the server's
`ring sink: generation N: 4 slots 2554x1411 sync fence (fence handle ... in pid ...)`, the composite's stats counter
`ring_sync=1` (`VPSYNC_FENCE`, `shell/common/vp_frame.h`), `ring_fence_waits` equal to `ring_exact` and
`ring_claim_retries=0` `[L]`. So the CPU fallback never appeared on NVIDIA (RTX 4080 and RTX 2080).

Where the fallback is chosen (`shell/frame/ring_sink.cpp`):
- `open`: the fence needs `ID3D11Device5` and `ID3D11DeviceContext4` on the server's device and a successful
  `CreateFence(0, D3D11_FENCE_FLAG_SHARED)` + `CreateSharedHandle`; otherwise the log line `ring sink: shared fence
  unavailable: CPU sync only` or `ring sink: no ID3D11Device5/ID3D11DeviceContext4: CPU sync only`;
- `regenerate` (each ring generation): a fresh shared fence (`newFence`), then `DuplicateHandle` of it into the EXE's
  process; a failure logs `ring sink: fence handle not duplicated into pid ...: CPU sync for this generation`;
- the composite asks for the mode by its ini (`ring_sync=fence|cpu`, `shell/composite/shell_composite.cpp` config);
  a typo logs `CONFIG ERROR ring_sync=... - fence used`.
In CPU mode (`VPSYNC_CPU`) the server ends each frame with an event query and spins on `GetData` (YieldProcessor, then
SwitchToThread after 64 spins) until its own GPU has finished, before it publishes READY: the server's GPU time joins
the serial chain of every exact-lockstep frame (stage `handover` in `pass 1s:`). Whether an AMD driver takes this path
(a shared D3D11 fence across a 64-bit and a 32-bit process) is NOT verified: no AMD machine is available; the player's
`render.log` would say it in the `ring sink:` lines. Arm C (oldpc, `ring_sync=cpu`, vsync on) measures what the
fallback costs on NVIDIA.

### 5.2 The `slot` stage `[C]` + `[L]`

`server/src/render/srv_render_host.cpp` `DrawFrame` (ticket 0688's stage marks) counts as `slot` the claim of a ring
slot (`sink->begin`): when every slot but the latest is still held by the composite's GPU (`RingSink::freeSlots`:
`slotInUse > slotReleased`), the server spins (`YieldProcessor`) until a slot frees or the camera's deadline passes. On
the workstation's huge save at rest most `pass long:` lines (>= 8 ms, the test-only `render_pass_long_ms=8`) had
`top=slot` in some launches (PH2: 314 of 431 at rest), but `slot` averaged 0.38 ms per drawn frame there and 0 in most
others: an occasional stall, not the steady cost. On the Large T200 save the long passes are `top=units` (PL3: 963 at
rest), the units' frame stage of phase 1 (pan-coherence.md 5.19).
