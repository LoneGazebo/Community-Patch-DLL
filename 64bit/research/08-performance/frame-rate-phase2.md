# Frame rate phase 2: the 4-5x reports against what phase 1 measured (epic 0686, D303, D305)

Written 2026-11-28 from 14:00 EST by lead-0686 (account A, branch `lead-0686-phase2`). Marks: `[C]` read in the code at
main `aa80c4e72` by me, `[L]` measured live (by whom is named), `[I]` inferred. This file holds the lead's case list and,
as they land, the ranked causes with measured shares. The measurements themselves are in
[frame-rate-1440p-vsync.md](frame-rate-1440p-vsync.md) (this epic's measurement; it is added when that branch merges)
and `frame-rate-triage.md` (ticket 0867, account B).

## 1. The report and what phase 1 had already measured

- **The first report** (beta 5 player, forwarded by the owner 2026-11-28): AMD Radeon RX 9070 XT, Ryzen 5 5800X3D, 32 GB;
  a multiplayer game mid-game; 2560 x 1440 windowed; every video option High, AA off, VSync on. The in-game overlay: the
  patch at 33 FPS (GPU 18 %, CPU 30 %), stock 32-bit at 140 FPS (GPU 31 %, CPU 49 %), the same view. As GPU time per
  frame `[I: overlay share x frame time]`: the patch 0.18 x 30.3 ms = about 5.5 ms, stock 0.31 x 7.1 ms = about 2.2 ms.
  So the patch's frame is about 25 ms of waiting, not drawing.
- **Phase 1 on the workstation** (RTX 4080, 2554 x 1411 back buffer, the same pixel count as the report): beta 4, exact
  lockstep, vsync OFF, hidden instance, huge T350 save: product 115 fps against stock 170, a constant +3.06 ms per frame
  (`[L]` ticket 0748, [pan-coherence.md](../05-graphics-composition/pan-coherence.md) 5.19). On the laptop at rest
  +5.5 ms (`[L]` 5043). Those are 1.3-1.5x, not 4x.
- **Never measured before 2026-11-28** (so none of phase 1's numbers rules them out):
  1. **VSync ON with exact lockstep (D242) on a visible window.** Every workstation timing ran hidden, where
     `WaitForVSync = 1` does not bind (`[L]` [fog-of-war.md](../05-graphics-composition/fog-of-war.md) 12.6: 160-280 fps
     with vsync set), or with `WaitForVSync = 0` (0748, 0754). The laptop's runs with vsync were capped at 30 fps, and
     stock's own frame there is over 16.7 ms, so both arms sat at the 30-fps cadence and could not differ
     (pan-coherence.md 5.18 Result 1). The owner's own session logs of 2026-11-22 (165 Hz with vsync, about 165
     presents a second, pan-coherence.md 6.1) predate exact lockstep (0691, D242), so they were not waiting for each picture.
  2. ~~Every video quality option at High~~ (corrected 2026-11-28 14:1x: impl-0686m found that the workstation
     instances' `GraphicsSettingsDX11.ini` already hold the options menu's High values, so phase 1's workstation series,
     0748's among them, ran at High `[L, read of the instances' ini; the values in frame-rate-1440p-vsync.md]`; all-High
     alone is not the new factor. The workstation's panel is 2560 x 1440 at 165 Hz.)
  3. **An AMD GPU.** Every machine of the project is NVIDIA (RTX 4080, RTX 2080, Quadro P3000 with Intel HD 630;
     [first-beta-known-issues-and-gaps.md](../06-tooling-and-workflows/first-beta-known-issues-and-gaps.md) C9). Every
     frame-rate or picture report so far that names a GPU names an AMD one (this report; 0858/0860's RX 6800 (XT); fork
     #12's Ryzen 8840HS graphics).
  4. **Network multiplayer.** The harness refuses the multiplayer menu (internet and LAN start network sessions;
     [idea-0400-hot-seat-hi.md](../06-tooling-and-workflows/idea-0400-hot-seat-hi.md) 3.1).
  5. **Beta 5's binaries** in a frame-rate series (phase 1 ran beta 4's cand6).

## 2. How a picture crosses between the processes in the product `[C]`

Corrects my first plan note to the MC (2026-11-28 13:5x, which named the keyed mutex): the keyed-mutex hand-over
(`srv_v3_sink.cpp`, `handover=v3`) is not the product path. Since 0490 the composite's default is `handover=ring`
(`shell_composite.cpp` config, `HO_RING`) with `ring_sync=fence` (`VPSYNC_FENCE`, `shell/common/vp_frame.h`):

- **Fence mode.** The server draws into a ring slot, signals a shared `ID3D11Fence` (`CreateFence(0,
  D3D11_FENCE_FLAG_SHARED)`), flushes and publishes READY at submit (`shell/frame/ring_sink.cpp`). The composite queues
  `ID3D11DeviceContext4::Wait` on that fence in the EXE's own context (`shell/frame/ring_source.cpp`). No CPU waits on a
  GPU. The cross-process GPU wait is resolved by the OS's GPU scheduler (a monitored fence); how long that takes on AMD
  drivers, and with hardware-accelerated GPU scheduling on or off, has not been measured `[I]`.
- **CPU fallback** (`VPSYNC_CPU`): the server publishes READY only after an event query says its GPU finished the frame
  (`ring_sink.cpp`, a `GetData` spin with `SwitchToThread`). Then the server's whole GPU time of the frame is in the
  lockstep chain on the CPU. It is chosen silently by any one of the following (each writes ONE log line, nothing
  reaches the player):
  - the EXE's context has no `ID3D11DeviceContext4` (`ring_source.cpp writeRequest`: `!m_ctx4`);
  - `CreateFence(SHARED)` or `CreateSharedHandle` fails in the server ("ring sink: shared fence unavailable: CPU sync
    only", "CreateFence(SHARED)/CreateSharedHandle failed");
  - the fence handle is not duplicated into the EXE ("fence handle not duplicated into pid ...");
  - `OpenSharedFence` fails in the EXE ("ring source: fence 0x.. for pid .. not opened (..): CPU sync requested").
  The composite's stats line reports the mode in force (`ring_sync=`, `ring_fence_waits=`).
- The lockstep wait itself is on the CPU in both modes: the insertion waits until the server's newest READY frame id
  reaches its own frame (`LkBoundedWait`, no bound under `lockstep_mode=exact`).

## 3. The case list, before measurement (2026-11-28 14:00) `[I]`

Ranked by how well each fits "GPU mostly idle, 4x slower, high-end machine":

| # | Candidate | Why it fits | How it is tested |
|---|---|---|---|
| 1 | VSync on with the serial lockstep frame (head + max(E, S) + tail, M1): each frame rounds up to whole refresh intervals; also whether the EXE's vsync path waits on the GPU | a 9-14 ms chain = 2-3 refreshes, more with a slower S; GPU idle; never measured (1.1) | arm B of frame-rate-1440p-vsync.md: oldpc's visible window, VSync on/off, stock/beta 5 |
| 2 | The cross-process sync on AMD: the fence wait's latency in the OS scheduler, or a silent CPU fallback (section 2) | every GPU-named report is AMD; no AMD machine here | only the reporter's logs: `ring_sync=`, `ring_fence_waits=`, `pacing 1s`, render.log `pass 1s` (asked by the MC through the owner, 2026-11-28 14:0x) |
| 3 | The server's S at every option High and a mid-game multiplayer map (shadows, water reflection, overlay, fog; the `units` stage with many units) | S adds 1:1 to the frame under lockstep | arm A: workstation, hidden, 2554 x 1411, all High, S by stage |
| 4 | Multiplayer per-frame work (EXE -> DLL calls crossing to the server each frame; net state) | the report is multiplayer | not testable through the harness today; a LAN pair of Goldberg instances would be its own ticket |
| 5 | A beta 4 -> beta 5 regression | beta 5 was never in a frame-rate series | no VP 5.5 layout of beta 4 exists (beta 4 was VP 5.4.8): arm A compares beta 5 with stock only, and with 0748's beta 4 numbers across sets (an indication) |

Candidate 3's "every option High" part is weaker since the correction in 1.1 item 2; its mid-game density part stays.

## 4. Ranked causes with measured shares

### 4.1 After this epic's measurement m1440 (2026-11-28 16:1x; 0867 not yet landed)

Source: [frame-rate-1440p-vsync.md](frame-rate-1440p-vsync.md) (impl-0686m; oldpc 13 quiet headed jobs, ABBA; the
workstation in the MC's quiet window 15:10-16:07, grade B, n = 2-3 per arm). All on NVIDIA, beta 5 (0.1b5), VP 5.5.

**What is ruled out on NVIDIA** `[L]`:
- **VSync quantization (candidate 1) at 60 Hz.** oldpc, 1920 x 1080 at 60 Hz, huge T350 at rest: stock and beta 5 both at
  60.00 fps with vsync on. 97-99 % of beta 5's frames are one refresh. The vsync wait sits inside the EXE's Present
  (11.5 ms), and the lockstep wait is 0.11 ms. The chain after Present (E + wait + tail, about 4.6 ms) fits in one
  refresh. At 144/165 Hz it was not measured (no visible high-refresh window allowed on the workstation). By arithmetic
  `[I]`, the measured 7-9 ms chain would take 2 refreshes (72-82 fps), not the report's 33.
- **Every option High (candidate 3, the settings part).** The workstation's instances were already at High in phase 1
  (1.1 item 2).
- **A silent CPU fallback on NVIDIA.** Every product arm ran `ring_sync=fence` with `ring_claim_retries=0`.

**What the patch costs on NVIDIA at the reporter's resolution and settings** `[L]`: 10-30 %, not 4x.

| case | stock fps | beta 5 fps | difference |
|---|---|---|---|
| oldpc huge at rest, vsync off | 184.7 | 165.0 | -19.7 [±4.7] (-10.7 %) |
| workstation Large T200 at rest | 131.2 | 110.6 | -20.6 [±10.9] fps, +1.41 ms a frame |
| workstation Large, dragging | 155.0 | 109.1 | -45.9 [-58.0, -33.8] (-30 %) |
| workstation huge, dragging | 168.9 | 147.3 | -21.6 [-30.0, -13.2] |
| workstation huge at rest | 120.2 | 141.8 | beta 5 not slower (one overlapped launch) |

**Ranked causes with measured shares (NVIDIA; these explain the 10-30 % gap, not the 4x)** `[L]`:

1. **The server's pass on the critical branch** (exact lockstep, D242). On Large T200 at rest S is 6.81 ms against E
   4.98. The frames wait 1.95 ms of the 9.04 ms interval (22 %), and 85 % of presents wait. The largest server
   stage is `units`: 2.90 ms of the 7.61 ms busy time (38 %). This is the Architect's J3 route (record ahead)
   and design 2 (architect-2026-11-25-frame-gap-route.md 5).
2. **The EXE side of the product frame.** head + E + tail is 7.07 ms on Large against stock's whole frame of 7.63 ms.
   The patch's own head and tail (the Present-hook taps, the insertion's take and draw) are 2.1 ms of it. This is the
   frame-gap route's M2/design 6 list.
3. **The CPU fallback, when a driver takes it** (forced on NVIDIA, `ring_sync=cpu`): the `handover` stage goes
   0.23 -> 3.03 ms a frame, S rises by 2.8 ms, and the lockstep wait goes 0.11 -> 2.63 ms. It is silent to the player
   (section 2). It does not reach 30 ms on NVIDIA either.

**What stays open for the 4x** `[I]`: the reporters' 30-ms frames with the GPU idle need about 20 ms of waiting that
none of the NVIDIA arms shows. The remaining candidates are AMD's handling of the cross-process fence wait
(candidate 2) and multiplayer per-frame work (candidate 4). In single player, 58-69 EXE->DLL calls a frame cross to the
server at rest (about 7,000-9,600 a second, by the proxy's own snapshots), and 569-575 more are answered locally;
multiplayer's count is unknown. Both are decided by the reporters' diagnostic reports: fork issue #13 attached a
0.1b5h1 report (the MC asks the owner before it is downloaded), and 0869 adds the HAGS state from 0.1b5h2.
(Superseded 2026-11-28 16:3x by 4.2: the report names neither; the cause is the model capture's copy at Unmap.)

### 4.2 The first AMD log: fork issue #13's diagnostic report (read 2026-11-28 16:3x by lead-0686) `[L: the player's logs; I: marked]`

**The report.**
- Made by `vp64helper report` (0861) on the player's own machine. The owner said yes to downloading it (D308).
- It was read as data only. Nothing from it is committed, and no player path is written here.
- The machine: Windows build 26300; AMD Radeon RX 9070 XT, driver 32.0.31044.16; 2560 x 1440 at **170 Hz**; 16 logical
  processors; 32 GB.
- The game: `WaitForVSync = 1`, windowed, back buffer 2554 x 1405, `MSAASamples = 1`. Quality levels (from the ini): overlay 2, shadow 3,
  reflection 1, texture 1, fog 3, terrain detail 3, terrain shadow 3, water 2.
- The builds: proxy build `repo 7ddf644d0` (0.1b5h1), `ServerRenderer = 1`.
- The player's issue reports 30-50 fps with the patch against 140-170 on stock, at the same options.
- The map: the EXE's decal area is 79 x 57 tiles. Whether the game was multiplayer is not in the logs.

**What the logs say.** The composite's run is 17,396 presents; the in-game seconds are 20:58:51-20:59:16 of the log.

1. **The frame is about 20 ms, and VSync is not the limit.** In game `ft_p50` is 19.9 ms and `ft_mean` 19.0, with
   50-51 presents a second.
   - In the front end the same process presented 165-170 a second at 5.9 ms: the 170 Hz vsync cadence, with the same
     hooks installed.
2. **The frame does not wait for the server.**
   - `lockstep 1s` shows `mode=exact` with 0-1 waits a second of 40-58 us.
   - `ring_sync=1` (the fence) in every line: `ring_fence_waits` equals `ring_exact`, `ring_claim_retries=0`, and no
     fallback line anywhere. **No CPU fallback.**
   - The server's `pass 1s` in game: busy mean 2.24-2.26 ms, max 4.1-4.9 ms, with the rest of every pass in `wait`.
     Its largest stages are `prepare` 0.53, `draw` 0.45, `units` 0.36 and `models` 0.31 ms.
   - So the AMD GPU draws the server's picture quickly, and the fence wait is not the cost.
3. **The frame is the EXE's main thread, and most of it is the patch's model capture.** These are the `modelfilter 1s` lines
   (per second, about 50 presents):

   | counter | per second | per present |
   |---|---|---|
   | `copy_ms` (the hook's work at Unmap: forward, copy, tail) | 729-741 ms | **14.3-14.5 ms** |
   | `copy_kb` | 75,364-76,871 KB | about 1,500 KB |
   | `draw_ms` | 66-69 ms | 1.3 ms |
   | `publish_ms` | 25-26 ms | 0.5 ms |
   | `map_direct` / `map_cached` | 202,800-206,856 / 200-204 | about 4,050 / 4 |
   | `tail_kb` | 1,918-1,957 KB | 38 KB |

   - Over the whole run (`modelfilter totals`): copy_ms 200,950 over 16,446 published frames is **12.2 ms a present**.
     copy_kb 20.8 GB is 1,267 KB a present, read at **104 MB/s**. draw 1.12 and publish 0.44 ms a present.
   - The patch's model work is about 16 of the 20 ms frame. Stock's whole frame on this machine is 5.9-7.1 ms (140-170
     fps). The sum fits the report's 4x.
4. **Why it is slow on AMD** `[I: rate match; which buffer kinds were not logged]`.
   - 104 MB/s is the rate of an uncached (write-combined) read. On NVIDIA the uncached tail read measured 129-170 MB/s
     ([frame-cost-exe-side.md](../05-graphics-composition/frame-cost-exe-side.md) 7.1, 1.6).
   - Almost every map here is a **direct map** (about 4,050 a present against 4 cached). A direct map's bytes are copied
     with plain `memcpy` from the driver's pointer (`unit_filter.cpp` `OnUnmap`, 7.1 step 2).
   - The direct path is taken by constant buffers (by design), `WRITE_NO_OVERWRITE` and `WRITE` maps, and a full
     open-map table. Constant buffers were left out of 0719's cached map because "the driver gives them cached memory",
     which was measured on NVIDIA only (1.6: about 881 direct maps a present, cached, 0.22 us each).
   - Reading: the AMD driver hands out write-combined memory for the buffers the copy reads directly, constant buffers
     included most likely. So every direct map's copy is an uncached read: about 3.5 us a map here, against 0.22 on
     NVIDIA.
   - 0758's streaming-load read (`tail_read.h` `TailRead`, 142 MB/s -> 2.3 GB/s on uncached memory, laptop grade A) is
     applied only to the cached maps' tail, not to the direct maps' copy.
   - The player's scene also taps more than ours: `tapped` about 975 draws a present, against 267-343 in 0754's
     workstation views. So there is more to copy.
5. **Another Present hooker is installed** `[L: bytes; I: which program]`.
   - The composite's hook lines show the original first bytes of `IDXGISwapChain::Present`, `Present1`, `ResizeBuffers`
     and both `CreateSwapChain` entry points as `E9 ...`: an inline jump that was already there before our hooks.
   - On a clean system (our c5h-55-c, 2026-11-28 16:28) the same entry points start `8B FF 55 8B EC`.
   - The installer of those jumps is not named in the logs. It could be RTSS/Afterburner (the overlay in the first report
     showed FPS, GPU % and CPU %), the Steam overlay or AMD's own overlay.
   - It does not explain this report's 4x. Our own `copy_ms` (14.3 ms a present, timed inside our Unmap hook) is work
     the frame does whatever hooks Present. The same process presented at 170 fps in the front end with the hooker in
     place.

**Ranked causes, revised** (this replaces 4.1's open question for the AMD reports):

| # | cause | measured share (fork #13, AMD) | status |
|---|---|---|---|
| 1 | The model capture's direct-map copy at Unmap reads write-combined memory on AMD (plain memcpy) | **12.2-14.5 ms of a 19-20 ms frame (65-73 %)** | NEW; fix draft F0 |
| 2 | The model capture's draw and publish on the main thread | 1.3 + 0.5 = 1.8 ms (9 %) | F3 covers the publication |
| 3 | The server's pass and the lockstep wait | 0 here (the server waits 7.9 of each 10 ms pass: busy 2.24 ms); 1.95 ms of 9.04 on NVIDIA Large (4.1) | F2 |
| 4 | The ring's CPU fallback | 0 here (fence in use) | F1 still worth its LOUD line; lower priority |
| 5 | Another Present hooker (RTSS or similar) | not the cost here; a fact for 0877's detection | 0877 |
| 6 | Multiplayer per-frame work | not readable from the logs | F4 waits for a multiplayer report with the same counters |

### 4.3 The ranked list with 0867's triage folded in (2026-11-28 16:4x, lead-0686)

0867 (account B, [frame-rate-triage.md](frame-rate-triage.md)) measured the laptop (Quadro P3000, 1530 x 835) and the
reporter's case list. Its results agree with 4.1 and 4.2:
- **On NVIDIA** `[L]`: the ratio stock / beta 5 is 1.00-1.39 over Tiny, Large T200 (21 civs) and Huge T350, at High and
  0860's Low set, at rest and panning, VSync off and on. The worst case is the many-civ Large map: +4.37 ms a frame at
  rest, +5.18 ms panning.
- **VSync**: 0867 also found no quantization at 60 Hz.
- **The read of mapped dynamic buffers depends on the driver** `[L, mapread bench, 0867 6.1]`. On the laptop, its NVIDIA
  dynamic vertex buffers read at 356-370 MB/s (write-combined) and its constant buffers at 28,494 MB/s (cached). Its
  Intel GPU's buffers read at 11,661-46,812 MB/s.
- 0867 6.1 predicted that an AMD driver's memory could make the copy cost tens of ms (`[I]` there). Fork #13's log
  (4.2) measured it: 12-14 ms a present at 104 MB/s.

**One list** (shares: AMD from fork #13; NVIDIA from m1440 and 0867):

| # | cause | AMD (fork #13) | NVIDIA | ticket |
|---|---|---|---|---|
| 1 | The composite's copy at Unmap reads driver memory on the direct path (constant buffers, `WRITE_NO_OVERWRITE` and `WRITE` maps) and the tail | **12.2-14.5 ms of a 19-20 ms frame** | 0.15-0.73 ms (0867), 0.69-1.04 (0754) | **0878** (F0, p10, hotfix 2). 0867's P3, "no CPU read of driver memory", is F0 step 2 |
| 2 | The wait for the server's picture, growing with the units on screen (`units` stage) | 0 (the frame does not wait) | Large: 56-59 % of the gap on the laptop (units 3.4-3.9 ms a pass); 1.95 of 9.04 ms on the workstation | F2 (0867's P2); design 2 needs the Architect |
| 3 | The EXE side's own work (publication, draw, tail, taps) | 1.8 ms (draw + publish) | 1.6-2.1 ms | F3 (route b) |
| 4 | The ring's CPU fallback | not taken | 2.8-3 ms when forced | 0875 (F1), after 0878 |
| 5 | The post-load idle bakes (about 80 s after a Huge load) | not seen in the log's window | +1.9 ms a frame for about 80 s (laptop) | 0867's P5 (p8): a draft for the MC, not filed by me |
| 6 | Multiplayer per-frame work | not readable | not measured | F4 = 0867's P4, parked until a multiplayer report with the counters |
| 7 | Another Present hooker (RTSS or similar) | present (E9 bytes), not the cost | - | 0877 (detection) |
| - | VSync quantization; the cross-adapter hand-over on hybrid laptops | refuted | refuted at 60 Hz | none |

**Acceptance for the AMD case** (0878): the fork #13 reporter's diagnostic report on the hotfix build, with
`modelfilter` `copy_ms` per present under 1.5 ms and the frame rate near stock's.

**After 0878 (reviewed GOOD by lead-0686, 2026-11-28 18:54):**
- What changed: a direct map on memory that `VirtualQuery` flags `PAGE_WRITECOMBINE` or `PAGE_NOCACHE` is read with
  streaming loads; cached memory keeps memcpy.
- Proven: the same bytes, and NVIDIA is not worse (frame-cost-exe-side.md 9).
- Not measured: the AMD gain. The estimate is 14 -> 2-4 ms a present `[I]`.
- How to read fork #13's next report (`modelfilter` counters and the once-only `direct maps: the first ...` lines):

| report shows | reading | next |
|---|---|---|
| `map_direct_wc` close to `map_direct`, `copy_ms` at most 1.5 ms a present | the fix works on AMD | close the AMD case |
| `map_direct_wc` close to `map_direct`, `copy_ms` above 1.5 ms | flagged and streamed, but the per-map fence and line reads still cost | 0878's step 2: a cached staging for write-combined constant-buffer maps, forwarded whole; it changes the bytes the GPU reads in a map's unwritten part, so it needs the MC's word |
| `map_direct_wc` 0, `copy_ms` still about 12-14 ms | AMD's mapping is write-combined but not flagged | a small follow-up: choose streaming loads by the measured rate (`direct_ms` per `direct_kb` below about 1 GB/s), or `model_direct_stream=all` for that driver |
