# Record ahead on the laptop: step 1 alone against steps 1+2 (ticket 0810)

Written 2026-11-27 by impl-0810 (account B, branch `task-0810-record-ahead-laptop`). The design and the first series of
record ahead (ticket 0753, J3) are in [pan-coherence.md](pan-coherence.md) 5.20; this file is the follow-up the MC asked
for at 0753's acceptance (MC #17055): does step 1 alone (the draw stage's end recorded, `render_test_record_ahead_end_only=1`)
keep most of the gain at less cost than steps 1+2 (the terrain, the middle and the end lists) on the laptop's Quadro P3000,
and which form ships. *(A cross-reference from pan-coherence.md 5.20.8 is added after 0749 merges; that file is 0749's
until then.)*

## 1. Result

[L: 21 quiet laptop jobs, 2026-11-27 01:51-04:07 EST, one build; I: the attribution where marked]

- **Steps 1+2 (F) give the shortest frame where the frame is longest**: in the wide hold (zoomed out, 291 terrain tiles,
  775 fog planes) ready - publish p50 falls 1.73 ms [1.32, 2.14] against inline and 0.68 ms [0.40, 0.96] more than step 1
  alone; p90 falls 3.87 ms against inline and 1.26 ms [0.71, 1.80] more than step 1 alone. Grade A (PERFORMANCE.md: 7
  interleaved runs an arm, 6 for F here; the smallest detectable F-E difference 0.39 ms in busy).
- **In the city view and the drags, step 1 alone (E) is ahead by its point estimate, not separated from F**: city p50 E
  8.46, F 8.99, F-E +0.53 [-0.22, +1.29]; drags p50 E 18.01, F 18.97, F-E +0.96 [-0.07, +1.98]. Against inline, E gains in
  both (city -0.97 [-1.89, -0.05], drags -1.89 [-2.89, -0.89]); F's gains there include 0 (city -0.43 [-1.09, +0.22],
  drags -0.93 [-2.23, +0.37]).
- **The frame's wait**: the units' join wait inline 6.71 / 2.73 / 4.08 ms (wide / city / drags) falls to 2.40 / 0.38 / 1.48
  with the end list alone and to 0.40 / 0.004 / 0.35 with all three lists.
- **No failure**: in the 14 recorded runs 0 finish_failed, 0 dropped, 0 mispredicted (F: 1 no_prediction each, the first
  frame).

**Recommendation: ship steps 1+2, the current default** (`render_record_ahead` absent = auto = all three lists when the
frame-jobs pool has workers and the driver reports command lists, pan-coherence.md 5.20.2 A4). No code change. Reasons: it
is the only form that removes the join wait in every window; its gain over step 1 alone is significant exactly in the
heaviest frames (the wide hold, p50 and p90), which are the frames a player notices; its deficit to step 1 alone in the
lighter windows is not significant at this series' size; and on the RTX 4080 workstation, where recording costs x1.18 the
inline calls instead of x1.5-1.6 (pan-coherence.md 5.20.8), the extra lists cost less still [I: E was not run on the
workstation]. The TEST key `render_test_record_ahead_end_only` stays a TEST key. A form that picks per frame (section 5)
could take the better of the two in every window.

## 2. Method

- **Build** (one build for all arms): `server/build_server.py --src C:/c5-64bit-work/keep/pins-5.5/src-x64-a2627c8ac --deps
  C:/c5-64bit-work/keep/pins-5.5/deps-x64-release --config release --no-proxy`, main 0f0212ee2 (0753 merged), server.exe
  `f93bd509...`, x64 DLL `2019c9d3...` (VP 5.5 pins), the proxy `8b24ec2d...` and composite `2acd20c1...` from 0749's ship
  (shell/ and proxy/ unchanged between 0749's base and main), purity list `de0c99ae...` (`proxy/tools/derive_purity.py`;
  `purity: loaded` in all 21 jobs). Hashes: `server/evidence/0810/acceptance_0810.txt`.
- **Machine and game**: the laptop (i7-7700HQ 4 C / 8 T, Quadro P3000; quiet-testbed.md), instance tb1-55 (VP 5.5),
  save VP55-HUGE_0350-B, frame cap 30, `render_pass_long_ms=8`.
- **Drive**: 0753's (`server/evidence/0753/job0753.py` = `capture_job.py --arm product --cases drag,wide`): the four
  drags, the wide hold (60 s at -30 wheel ticks), the city view after the zoom back. Windows and per-window numbers as
  0753's `series0753.py` (ready - publish from the composite's lockstep CSV, busy, the `units 1s` job and join wait,
  `record ahead 1s`).
- **Arms** (the TEST server.cfg lines only): I `render_record_ahead=0`; E `render_record_ahead=1` +
  `render_test_record_ahead_end_only=1`; F `render_record_ahead=1`. Order: three ABCCBA blocks with the first arm rotated
  (I E F F E I | E F I I F E | F I E E I F) and one extra triple E I F (run because of the scene check below): every
  triple holds each arm once, so every difference is taken inside a triple (7 triples). Runner
  `server/evidence/0810/lap0810.sh`: one headed quiet job at a time (runbook 4.15's trap), a DEADLINE file that stops
  submits before the laptop's hand-over time.
- **Quiet**: every job alone=True; undisturbed=False in all 21 (foreign cores 0.15-0.25 against the 0.1 limit: Defender,
  audiodg, svchost; the same in every arm, as in 0753's series). All 21 rc 0, restore by SHA-256 and provision-verify rc 0.
- **Scene check**: one F job (n=4, `20261127-021054-ea43`) zoomed out less in the wide hold (120 terrain tiles and 255
  fog planes against 291 and 775; its city view and drags were the series' scene; busy 15.0 ms against about 22): its wide
  window is left out by `series0810.py` (tiles more than 10 % off the median). The drive's wheel zoom does not always
  reach the same extent [L, 1 in 21].
- **Reader**: `python -I -X utf8 server/evidence/0810/series0810.py F:/c5-64bit-work/0810/lap` (new; imports
  series0713/series0753/stages0753); output `server/evidence/0810/series_laptop_20261127.txt` (per job, per arm, the
  triple differences with 95 % t intervals, the spread and the smallest detectable difference).

## 3. The numbers

Means per arm (ms; per drawn frame for the stages), triple differences [95 %]:

| window | metric | I | E | F | E - I | F - I | F - E |
|---|---|---|---|---|---|---|---|
| wide | ready - publish p50 | 20.15 | 18.98 | 18.36 | -1.17 [-1.73, -0.61] | **-1.73** [-2.14, -1.32] | **-0.68** [-0.96, -0.40] |
| wide | ready - publish p90 | 33.77 | 30.94 | 29.73 | -2.83 [-3.65, -2.00] | -3.87 [-4.83, -2.92] | -1.26 [-1.80, -0.71] |
| wide | busy | 24.44 | 23.08 | 22.22 | -1.35 [-1.90, -0.81] | -2.15 [-2.67, -1.63] | -0.87 [-1.16, -0.58] |
| wide | units join wait | 6.71 | 2.40 | 0.40 | -4.31 | -6.27 | -2.00 |
| wide | units job_ms | 8.29 | 9.83 | 9.95 | +1.53 [1.29, 1.77] | +1.69 [1.40, 1.98] | +0.11 [-0.15, 0.37] |
| city | ready - publish p50 | 9.42 | 8.46 | 8.99 | -0.97 [-1.89, -0.05] | -0.43 [-1.09, +0.22] | +0.53 [-0.22, +1.29] |
| city | busy | 11.43 | 10.87 | 11.41 | -0.56 [-1.62, +0.51] | -0.02 [-0.75, +0.71] | +0.54 [-0.47, +1.55] |
| city | units join wait | 2.73 | 0.38 | 0.004 | -2.35 | -2.73 | -0.38 |
| city | units job_ms | 4.22 | 4.67 | 4.99 | +0.45 [0.28, 0.62] | +0.77 [0.49, 1.04] | +0.32 [-0.03, 0.67] |
| drags | ready - publish p50 | 19.90 | 18.01 | 18.97 | -1.89 [-2.89, -0.89] | -0.93 [-2.23, +0.37] | +0.96 [-0.07, +1.98] |
| drags | busy | 24.71 | 22.48 | 23.16 | -2.23 [-2.92, -1.55] | -1.55 [-2.94, -0.16] | +0.68 [-0.47, +1.83] |
| drags | units join wait | 4.08 | 1.48 | 0.35 | -2.60 | -3.73 | -1.13 |
| drags | units job_ms | 7.66 | 7.67 | 8.66 | +0.01 [-0.71, 0.74] | +1.00 [0.16, 1.83] | +0.98 [0.29, 1.68] |

fps: the holds at the cap in every arm (30.2-30.5); drags 21.8-22.1, no arm separated.

**The per-list cost** (each list's stages wherever its calls ran: recorded + executed in a recorded arm, the inline calls
in arm I; terrain list = the `terrain` stage, middle list = `draw_mid` + `forest`, end list = `draw_end`; ms per drawn
frame):

| window | list | I (inline) | E | F | recorded / inline |
|---|---|---|---|---|---|
| wide | terrain | 0.90 | 1.00 (inline) | 1.57 | x1.74 |
| wide | middle | 0.75 | 0.79 (inline) | 1.12 | x1.49 |
| wide | end | 3.69 | 5.79 | 5.60 | x1.57 (E) / x1.52 (F) |
| wide | of the end: the particles' frame() | 1.71 | 2.63 | 2.46 | |
| city | terrain / middle / end | 0.60 / 0.52 / 2.00 | 0.78 / 0.54 / 3.00 | 1.30 / 0.80 / 2.78 | x2.2 / x1.5 / x1.4-1.5 |
| drags | terrain / middle / end | 0.96 / 1.02 / 2.34 | 1.06 / 1.01 / 3.33 | 1.72 / 1.28 / 3.08 | x1.8 / x1.3 / x1.3-1.4 |

`record_ms` (every list of a draw, at the record point): E 5.75 / 2.96 / 3.26 ms, F 8.36 / 4.90 / 6.13 (wide / city /
drags); the executes 0.03-0.06 (E) and 0.12-0.23 ms (F). The handover stage is +0.12-0.21 ms in both recorded arms.

## 4. Why the numbers moved

[L: the stage numbers above; C: the code named; I: the attribution]

- **The frame's gain is the join wait removed, minus what the recording costs more than the inline calls, minus the
  units' job running longer beside it.** Wide hold, F against I: units stage -6.01 ms, the three lists +2.96, handover
  +0.12, the stages nobody records (prepare +0.29, models +0.27, predraw +0.13, water +0.07) +0.76: -2.17 against -2.15
  measured busy. E against I: units -4.29, the end list +2.10, handover +0.12, the same stages +0.58 (prepare +0.34,
  models +0.11, predraw +0.09, water +0.05): -1.49 against -1.35. (The wide hold's `prepare` stage, 6.5-6.8 ms a drawn
  frame, is the drain and the tap polls before the camera, pan-coherence.md 5.17; not record ahead's.)
- **The units' job runs longer while the render thread works beside it instead of waiting** (wide +1.5-1.7 ms, 18-20 %;
  city +0.45-0.77; drags +1.0 with F), and even the stages nobody records grow by 0.05-0.34 ms. In arm I the render thread
  sleeps in the join; recorded ahead it records on its core at the same time as the job's worker, the particle step's two
  threads and the EXE: on the 4-core / 8-thread i7-7700HQ the clock falls from about 3.58 GHz (2 busy threads) to 3.2-3.4
  GHz (8) (quiet-testbed.md, laptop CPU row) and hyper-threads share cores [I: no clock trace was taken]. The workstation
  (32 threads) showed no such job slow-down (pan-coherence.md 5.20.8).
- **The end list is the dearest list on the laptop** (+2.1 ms in the wide hold, +1.0 in the city view and drags), not the
  terrain (+0.67-0.76). Part of it is the particles: `ParticleRenderer::frame` first joins the step in flight, then emits,
  draws and launches the next step (`render/src/fow/particles.cpp` 985-1071) [C]; recorded ahead, the step runs while the
  units' job and the recording run instead of in the pass's idle tail, and the join waits longer: the particles' frame()
  rises 1.71 -> 2.63 ms (E) and 2.46 (F) in the wide hold (5,800 sprites a frame), +0.06 in the city view (few sprites)
  [L the numbers, I the cause]. The rest (+1.2 ms wide, +0.9 city) is the cloud planes' and the path's calls on the
  deferred context [I].
- **So step 2 pays only where the wait left after step 1 is longer than step 2's own cost.** After step 1 alone the wide
  hold still waits 2.40 ms; step 2's lists cost +0.56 (terrain) + 0.33 (middle) ms more than inline and the end
  0.2 ms less (its particles' join waits less), so F is ahead by 0.87 ms busy. In the city view the wait left is 0.38 ms and
  step 2 adds +0.56 ms of list cost and +0.32 of job: F is behind by +0.54 (not significant). In the drags 1.48 ms are left
  and step 2 adds +0.68 of lists and +0.98 of job: F is behind by +0.68 (not significant).

## 5. What would take the better of both (not built)

[I] Two follow-ups, neither needed for the default:
- **Step 2 per frame**: record the terrain and middle lists only when the last frames' join wait with the end list alone
  would exceed step 2's extra cost (on this laptop about 1 ms: the wide hold yes, the city view no). The counters exist
  (`units 1s` join wait, `record ahead 1s`).
- **The particles at their place**: record the cloud planes and the path ahead but join and draw the particle step at the
  end's old place, so the step keeps the pass's idle tail; up to about 0.9 ms in the wide hold on this laptop. The order of
  the end's draws (planes, particles, path) would change: it needs rule A and the particles' order rule
  (fog-of-war.md 10.1) first.

## 6. Acceptance item (4): the owed runs, not run tonight

Both need machines or files that were not available before the laptop's 05:30 hand-over (dispatcher-B #18483, relaying
MC-B #18482). Neither bears on the record-ahead decision.

- **0748's workstation series on the merged head: PENDING.** No quiet workstation window tonight (beta 5's hold 06:00-13:00).
  `server/evidence/0748/ws0748.sh` was written for beta 4's 5.4.8 layout; on main (VP 5.5) it needs [I: not tried]: a
  mods55 instance (`c5h-55-c`, as 0808's runbook 4.28 uses), the save `VP55-HUGE_0350-B` instead of the hard-coded
  `SRC_SAVE=C5H-VP8P-HUGE_0350` (a one-line change to make it an env setting), `B=` a `server/build_server.py` output of
  main WITH the proxy (runbook 1.2 without `--no-proxy`: `<out>/proxy/bin` holds the proxy and `vp64helper.exe`, which
  `lay.py prep` lays), `COMP=` the shell build's `shell_composite.dll` and `CI=` its `shell_composite.ini`, and
  `PUR=` this series' purity list (`de0c99ae...`, bound to the pins-5.5 x64 DLL `2019c9d3...`). Then `claim`, `begin`,
  `series` (3 launches an arm), `finish` as runbook 4.15 says, inside a granted quiet window.
- **5043's laptop idle window: NOT RUN.** `perf/evidence/5043/job5043.py` needs a human-seat save (TS0438-H-T300, Huge
  Continental Drift, turn 300, player 0 human) and runs on tb1 (5.4.8). On the merged head it needs a VP 5.5 human-seat
  save of that kind on the laptop (none is known there) and `series5043.sh`'s LAYOUT/SHELLB/PACK pointed at a 5.5 layout
  on tb1-55. No save was built (dispatcher-B #18483).

Stop point: none. The series finished at 04:07; the laptop was released at 04:1x, before 05:30.

## 7. Not verified

- The CPU clock while recording (the contention explanation in section 4 is inferred, not traced).
- Step 1 alone on the workstation (only steps 1+2 against inline were measured there, pan-coherence.md 5.20.8).
- The uncapped laptop (the holds here sit at the 30 fps cap: the gain shows as ready - publish and busy, not fps).
- Why one wide-hold zoom-out stopped at 120 tiles (the drive's wheel ticks or the camera's limit); 1 of 21.
