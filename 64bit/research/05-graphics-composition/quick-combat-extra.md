# Quicker Combat Animations: a brief fight as an Extra (ticket 0785, design)

The owner, 2026-11-25 22:1x (Extras idea 2, beta 6) [reworded for privacy]: a "Quicker Combat Animations" option, like Civilization VI's quick
combat, that still shows an animation but a very brief one: drop the opening line-up of the fight, play the
start into one attack, then the end of the animation sped up 2-3x; options to be shown as MP4 videos first.

This file is the design: what a fight consists of today (stock and route S), what each variant cuts or speeds up, how
the EXE keeps getting every event it waits for, what it costs, the `[Extras]` key and the implementation tickets. The
videos are described in section 8 (they are in the owner's deliverables folder, never in git, COMMON 27).

Written 2026-11-25 from 22:20 EST by impl-0785 (account B), branch `impl-0785-quick-combat` from main c597bc653.
Marks: `[C]` read in this repository's code by this ticket (file named), `[C 0042]` / `[L 0042]` a fact as epic 0042's
research gives it (not re-checked here; the section is cited), `[L]` seen in this ticket's own live run (section 8),
`[I]` inferred. No EXE address, no build-26577625 data (D202), nothing from the EXE or the game's files (D83).

## 0. In short

- **Route S makes this cheap.** Since D210 the server owns each fight's clock and choreography (the EXE's Combat and
  Projectile systems are off under `[Renderer] ServerCombat = 1`, the shipped default `[C: proxy/src/proxy_route_s.h]`).
  The EXE waits for one thing per fight: the proxy's hold on the fight's `RunCombatSim` record, dropped at the server's
  `OwnerEnd` for that fight (`unit-combat-server.md` 4, 6; `proxy/src/proxy_combat_hold.h`). Everything the player sees
  from the EXE (the unit flags back, the damage number, the death, the advance, the next fight of the same unit, the
  rest of an AI turn) follows that drop in the EXE's own order. A shorter server fight therefore moves all of those
  earlier together and keeps their order: nothing in the EXE has to change and no EXE byte is written (D228 not needed).
- **What a fight is made of** (stock, measured live by 0042's W52 on 174 fights, `unit-combat-server.md` 18.15.1
  `[L 0042]`): a reforming melee attack (Great War Infantry class) is reform 0.72 s + turn 0.41 s + strikes 3.32 s +
  the walk home 1.13 s = 5.58 s; a ranged attack 4.1-4.5 s, of which the line-up (reform + turn) is 0.5-0.7 s and the
  walk home 1.0-1.1 s; a melee on a city 3.50 s; a cavalry charge kill 6.98 s. An ancient Tiny volley or melee is 4.0-4.9
  s (`unit-combat-server.md` 0, P4). Route S reproduces these phases with its own knobs (`reform_first`,
  `reform_ends_at_arrival`, `attack_from_stance`, `turn_first`, `walk_home`, all on by default since 2026-11-22).
- **The variants** (section 3): V1 skip the line-up, play the first strike at 1x, the rest at 2x; V2 the same at 3x;
  V3 skip the line-up, play the first strike, then end the fight through its normal end (the deaths and the survivors'
  return applied in a short blend); V4 (for comparison) the whole fight at 2x. The line-up skip is route S's existing
  knobs switched off for that fight; the speed-up is one new number, a per-fight playback rate applied to the fight's
  clock and to its figures' clip clocks together; V3 is one new early end through the core's normal end test (lead-0042
  #16107: never the limit's forced end).
- **Projected lengths** (section 3.3, from the stock phase means; the videos measure them on stock footage): V1
  shortens a 5.6 s reforming melee to about 2.7 s, V2 to about 2.2 s, V3 to about 1.4 s; an ancient melee of about
  4.6 s to about 2.6 / 2.1 / 1.4 s `[I]`.
- **The videos** (section 8, `[L]` stock footage, retimed): stock's own fights on the laptop, every displayed frame,
  then V1-V4 made from that footage. Panel lengths from the order: melee 4.40 s stock -> V1 2.46 / V2 2.07 / V3 1.66;
  ranged 5.00 -> 2.05 / 1.82 / 1.70; mounted charge 6.50 -> 3.60 / 2.90 / 1.85; city attack 3.25 -> 2.35 / 2.08 / 1.88;
  reforming gun melee 6.30 -> 2.87 / 2.24 / 1.32.
- **The prototype** (section 9, offline, 120 runs PASS): the rate after the first landing keeps clips, choreography and
  the trigger stream together (route S's fights 0.58-0.85x of their length at 2x / 3x, no fight at the limit). It also
  showed that **route S's line-up knobs are not where its time before the first hit goes**: switching off the reform,
  the turn and the phase-2 stance saved 0-0.2 s, and made ranged and city attacks slower; route S's run-up is mostly
  the approach and the combat-ready entry. So the shipped form should speed the run-up too (a pre-strike rate), not
  switch stock-parity knobs off.
- **The key** (section 6): `[Extras] QuickCombatAnimations`, values `0` off (the default, D255), `1` = V1, `2` = V2,
  `3` = V3 (final values after the owner's pick from the videos); offered on the installer's options page; in effect
  only with `ServerCombat = 1` and the game's Quick Combat off (with Quick Combat on there is no fight to shorten).
- **Live** (section 14, ticket 0799, 2026-11-27, laptop VP 5.5): with `QuickCombatAnimations = 1` on the product path
  the eight live cases take 0.41-0.62 of stock's time (the city attack 0.91), the AI turn watched 8.0 s against 13.9 s;
  every hold dropped by the server's OwnerEnd, EndCombatSim and the damage after it, no fight at the limit, flags back,
  the turn ends; the owner's MP4 in the deliverables folder.
- **Cost** (section 7): four implementation tickets, about 17-24 h in all; the core change is small, most of the cost
  is the sound behaviour under a faster clock and the live acceptance.

## 1. Scope and premises

- Display only. The DLL resolves the fight before anything is drawn (`combat-choreography.md` 1 item 1 `[C 0042]`): the
  damage, the deaths, the capture and the advance are decided at the order. A shorter picture changes no game result,
  no save and nothing sent to other players. So the Extra belongs in `[Extras]`, not in a gameplay category.
- Only fights the server plays: route S, `ServerCombat = 1`. With `ServerCombat = 0` the EXE plays its own
  simulation (D147) and the Extra does nothing (one log line), because a change there would need EXE code writes.
- Only visualised fights. With the game's Quick Combat on the DLL makes no combat call at all (`combat-choreography.md`
  7 `[C 0042]`): there is no fight to shorten; a fight the player does not see is not visualised either.

## 2. The phases of a fight, stock and route S

### 2.1 Stock, by phase (`unit-combat-server.md` 18.15, 18.15.1 `[C 0042]`, `[L 0042]`)

The EXE's simulation runs a fight by fight type and phase: phase 1 the reform (a side whose `ReformBeforeCombat` names
it re-lays its formation in place, turned to the opponent, and every figure runs to its new slot), phase 2 the turn
(ships turn broadside, land figures wait in 0xF), then the strikes (types 1 and 4: both sides strike from where they
stand; type 2: the attacker charges and the defender waits for the first landing; type 0: a city target), then the end:
every finished figure that is away from its home slot runs back, so `EndCombatSim` comes after the walk home.

Live means of W52's run (Huge turn 350-359, stock EXE build 4390913, no patch, 2026-11-22), seconds:

| Class (n) | reform | turn | strikes | end (walk home) | whole |
|---|---|---|---|---|---|
| melee, type 1, reforming attacker (23) | 0.722 | 0.406 | 3.322 | 1.126 | 5.576 |
| melee on a city, type 0 (10) | 0.317 | 0.182 | 2.234 | 0.767 | 3.499 |
| cavalry charge kill, type 2 (1) | 0.014 | 0.598 | 2.928 + 3.444 | 0.812 | 6.984 |
| ranged, type 1, reforming attacker (32) | 0.254 | 0.468 | 2.688 | 1.119 | 4.530 |
| ranged, type 1, no reform (35) | 0.033 | 0.477 | 2.633 | 0.971 | 4.114 |
| ranged on a city, type 0 (34) | 0.030 | 0.194 | 1.608 | 1.110 | 2.942 |

Ancient units on Tiny (`unit-combat-server.md` 0, P4 `[L 0042]`): an archer's volley on a warrior 4.03-4.87 s, a
warrior's melee on a warrior 4.53-4.77 s, Run to End. The opening line-up the owner names [reworded for privacy] is phases 1 and 2 plus,
for a gun unit or an archer, the combat-ready stance (1600) before the first strike.

### 2.2 Route S (as on main 2026-11-25)

The server's fight clock (`server/src/units/srv_units_fights.{h,cpp}`, `FightClock`) starts each fight at the DLL's
combat record, steps it once per server frame by the frame's `dt`, waits per unit and as a barrier like the EXE's queue,
and ends it at the choreography's own end or the 12 s / 20 s limit; it then sends the fight's `OwnerEnd` (the trigger
stream, then the proxy) `[C: srv_units_fights.h]`. The choreography is the 4775 core (`render/src/unitanim/combat.cpp`,
`CombatRun`), stepped live against the animation controller (`ControllerFightPlayer` in `srv_units_anim.cpp`): a strike's
clock starts when the figure's attack clip plays, hits land at the clip's Action trigger, deaths follow the damage percent
`[C]`. Stock's phases are built in as `CombatParams` knobs, on by default: `reform_first` (phase 1, 18.17),
`reform_ends_at_arrival` and `attack_from_stance` (phases 1 + 2 as stock ends them, 18.23), `turn_first` (the turn
before a standing fight, 10.11), `ready_after_move` (10.12), `walk_home` (the survivors' walk inside the fight, 18.18),
`charge_any` (10.10 / 18.28) `[C: srv_render_host.cpp's render_test_units_* keys]`.

So every phase the variants touch already has a name and a switch in the core; the clock is in one place.

## 3. The variants

### 3.1 What each one does, in route S's terms

| Variant | Line-up (reform, turn, combat-ready entry) | First strike | Rest of the fight (other strikes, deaths, victory poses, walk home) |
|---|---|---|---|
| V1 | skipped: `reform_first`, `turn_first`, the combat-ready wait off for this fight; the attackers strike from their own slots (a charge still runs to contact) | 1x | 2x |
| V2 | as V1 | 1x | 3x |
| V3 | as V1 | 1x | not played: the fight ends after the first strike's hit through the core's normal end (deaths applied, survivors refaced in their slots) with a 0.3-0.4 s blend of the figures to their end poses |
| V4 (comparison) | played | 2x | 2x |

"First strike" is the first landing of the fight (the first `CombatHit` whose landing time has passed, in the core's
result) plus the target's reaction clip, so the player sees one full blow land. A ranged volley's first landing is the
first arrow or shell arriving, so the volley is seen in full flight once.

### 3.2 How the rate works

One number per fight, `rate` (1 until the first landing, then 2 or 3), applied in three places at once, so that the
figures' clips, the choreography and the motions stay on one clock:
1. **The fight clock**: `FightClock::frame` adds `dt x rate` to the fight's elapsed time (its limit and its motions
   read that time), and passes `dt x rate` to `FightPlayer::advance` (so `CombatRun` and `FightMotion` see the fight's
   own time).
2. **The figures' clips**: the controller advances each unit's clock by the frame's `dt` (`Controller::apply`,
   `u.clock.take(frame.dt, ...)` `[C: render/src/unitanim/controller.cpp]`); a per-unit rate (a map from unit key to
   rate, set each frame for the units of a playing fight and cleared at the fight's end) makes it `dt x rate` for those
   units only. Every other unit on the map keeps 1x.
3. **The walk home and the motion after the end**: `AnimRunner`'s motions step `m.t += f.dt` `[C: srv_units_anim.cpp]`;
   for a fight's units they step by `dt x rate` until the motion ends.

The trigger stream (`srv_trigger_tap`, `srv_trigger_emitter`) and the per-clip `ClipEnded` owner ends read the
controller's clip instances and crossed triggers, so they follow the scaled clip clock by construction; this is the
first thing the prototype's offline test checks (lead-0042 #16107 point 2) `[I]`.

### 3.3 Projected lengths (from 2.1's means, before any measurement)

With L the line-up (reform + turn, plus the combat-ready entry where stock has one), F the time from the end of the
line-up to the first landing plus its reaction, R the rest: V1 = F + R / 2, V2 = F + R / 3, V3 = F + 0.35, V4 =
(L + F + R) / 2. F is not in W52's table; one attack clip and its hit reaction is about 0.8-1.2 s `[I: the warrior's
1100 Action trigger at 0.49 s (combat-choreography.md 6), plus the hit reaction]`; with F = 1.0 s:

| Fight (stock whole) | L | F | R | V1 | V2 | V3 | V4 |
|---|---|---|---|---|---|---|---|
| reforming melee, type 1 (5.58 s) | 1.13 | 1.0 | 3.45 | 2.7 | 2.2 | 1.4 | 2.8 |
| melee on a city (3.50 s) | 0.50 | 1.0 | 2.00 | 2.0 | 1.7 | 1.4 | 1.8 |
| ranged, reforming (4.53 s) | 0.72 | 1.0 | 2.81 | 2.4 | 1.9 | 1.4 | 2.3 |
| ancient melee, Tiny (about 4.6 s) | 0.4 | 1.0 | 3.2 | 2.6 | 2.1 | 1.4 | 2.3 |

The measured cut points of the recorded stock fights and the lengths each video panel shows are in section 8.

## 4. What the EXE waits for, and why each stays correct

| What the player or the EXE needs | Where it comes from under route S | Under a variant |
|---|---|---|
| the fight's end in the EXE: `EndCombatSim` reaches Lua, the flags show again (UnitFlagManager hides on Run, shows on End) | the proxy's hold on the `RunCombatSim` record is dropped at the first EXE frame after the server's `OwnerEnd` for that fight; `EndCombatSim` waits behind it in the EXE's queue (`combat-choreography.md` 3.5 `[C 0042]`, `proxy_combat_hold.h`) | the `OwnerEnd` comes earlier; the order Run -> End -> damage stays the EXE's own. V3 must reach the end through the core's normal end test so the end step, the reface and the hand-over run as in a normal fight (lead-0042 #16107 point 3) |
| the damage number, the death, the removal, the advance, the capture | the DLL's `SetDamage`, `DestroyedInCombat`, `Destroyed` and `Moved` records name the units, so the EXE's queue holds them behind the held record (`combat-choreography.md` 3.2, 8 items 1-2 `[C 0042]`) | the same records, released earlier, in the same order |
| the next fight of the same unit, and every later record in an AI turn the human watches (the barrier) | the per-unit wait and the barrier in `FightClock` (fights start one frame after the one they wait for) and the EXE's own queue behind the hold | unchanged rules; each fight is shorter, so an AI turn with many fights the human sees ends sooner. This is the player-visible gain besides the shorter fight |
| the 12 s / 20 s limit | `FightClock`, in fight time | in fight time (the scaled clock): a fight at 3x reaches the limit after 4 s of wall time at the most; the limit stays the fault path and is counted |
| the proxy's watchdog (the limit + 2 s, wall time) | `proxy_combat_hold.h` `kLimitMs` + `kGraceMs` | a faster fight only moves the `OwnerEnd` earlier; the watchdog is unchanged and is never the way a fight ends |
| the per-clip owner ends (`ClipEnded`) and the trigger stream's frame records | the controller's clip instances | follow the scaled clip clock (3.2); checked offline in the prototype |
| the combat sounds (strike, impact, death, battle beds) | the trigger stream's Sound triggers, played by the shell's sound executor through the EXE's audio (`unit-combat-server.md` 10) at the clip's trigger times | sent `rate` times as often; each sound plays at its own length, so at 3x they overlap or are cut short. Ticket T3 (section 7) decides the rule: keep every first-strike sound, thin repeated strike and impact sounds of one unit to one per original interval, end the battle bed with the fight |
| the camera's move to the target | the DLL's `lookAt` at the order (`unit-combat-server.md` 0, S1 `[L 0042]`) | unchanged (the camera is not part of the fight) |
| the attacker's mission timer | the DLL: `GetPostCombatDelay()` 1 with Quick Combat off (`combat-choreography.md` 7 `[C 0042]`); the DLL does not wait for the picture | unchanged |
| unit positions for the EUI flags | the server's fight motion (epic 0042) | follow the scaled motion |

Nothing in this table needs an EXE byte, a new EXE call or a DLL change. The only shared parts the variants touch
are in the server and the render library (section 5).

## 5. What it costs in code

| Part | Files | What changes | Size `[I]` |
|---|---|---|---|
| rate in the fight clock | `server/src/units/srv_units_fights.{h,cpp}` | `Fight::rate` (default 1); `frame()` steps `elapsed += dt x rate` and calls `advance(dt x rate)`; a `FightPlayer::rateFor(fight)` query | 20-40 lines |
| per-unit clip rate | `render/include/c5r/unitanim/controller.h`, `render/src/unitanim/controller.cpp` | `setRate(UnitKey, double)` / `clearRates()`; `apply` takes `dt x rate` for a unit with a rate | 15-25 lines |
| first landing and the early end | `render/include/c5r/unitanim/combat.h`, `render/src/unitanim/combat.cpp` | one query `CombatRun::firstLandingDone()`; for V3 one `CombatParams` field that makes the normal end test in `Sim::tick` true after the first landing's reaction (built on 5072's version of that test) | 30-60 lines |
| the wiring | `server/src/units/srv_units_anim.cpp` (`ControllerFightPlayer`, the motions), `srv_units_scene.cpp`, `server/src/render/srv_render_host.cpp` | the fight's rate from the variant and the run's first landing; the line-up knobs off per fight; the rates to the controller each frame; one host key | 60-100 lines |
| the option | `proxy/src/proxy_options*`, `docs/OPTIONS.md`, the installer's page, `server.cfg` line | `[Extras] QuickCombatAnimations` read, logged, written to `server.cfg` for the server; refused values named | as the other extras |
| sounds under the rate | `server/src/effects/srv_trigger_emitter.*` (or the shell's executor) | the thinning rule of section 4 | 40-80 lines |

Every builder of a changed shared file links in the merge check (the runbook's builders table, MC merge rule); the
scene library holds no fight, so the offline library replays are not expected to change, and a `render_config` key
answers rule A as 4737, 4735 and 4745 did (`offline-scene-harness.md` 35-37).

## 6. The `[Extras]` key, and the game's Quick Combat

- **Name and values.** `[Extras] QuickCombatAnimations`: `0` off (default, D255: the game's fights as stock plays
  them), `1` V1 (line-up skipped, rest at 2x), `2` V2 (rest at 3x), `3` V3 (first strike, then the result). The values
  are final only after the owner's choice from the videos; a value the owner does not want is not offered.
- **Category.** It changes base graphics (the picture of a fight) and nothing else, so it is a visual addition and
  needs `EnableVisualAdditions = 1` like the others (`docs/OPTIONS.md`, "Extras"). Open for the MC: the installer may
  offer it on its own line, since a player who wants brief fights may not want the other additions.
- **Needs** `ServerCombat = 1` (route S); with `0` the line does nothing and the logs say so in one line
  (as built by 0797, 2026-11-27, section 12: `render host: quick combat off: QuickCombatAnimations: off: ServerCombat = 0
  (from the file): the game times the fights` in server.log; this file said `options: extras: QuickCombatAnimations:
  off: ServerCombat = 0` before: the start log's extras line names only the extra's own state).
- **The game's Quick Combat** (the game option `GAMEOPTION_QUICK_COMBAT`, set per game in the setup screen and in the
  in-game options; the EXE's user options `SinglePlayerQuickCombatEnabled` / `MultiplayerQuickCombatEnabled`) stays
  as it is: on = no fight at all (the DLL makes no combat call); off = the fight, shortened by this Extra when it is on.
  The two do not interact: with Quick Combat on the Extra has nothing to act on. Civilization VI's "quick combat" is
  between the two, which is what this Extra adds.
- **Possible later value** `[I]`: shorten only the fights of other players' turns (the AI turns the human watches),
  where the barrier makes each fight a wait; keep the human's own attacks at full length.
- **Multiplayer.** Display only, read per machine: two players may use different values without any effect on the
  game (the DLL's results do not depend on the picture).

- **The owner's choice (D270, 2026-11-26 00:2x)**, after the videos [reworded for privacy]: V2 was chosen, to be offered as the one .ini option for now, in the extras.
  So the key is one on/off line: `[Extras] QuickCombatAnimations` = `0` off (the default), `1` = V2 (line-up skipped, the first strike
  at 1x, the rest at 3x). V1, V3 and V4 are not offered. Tickets: 0796 T1, 0797 T2, 0798 T3, 0799 T4 (beta 6).

## 7. Implementation tickets (proposed; ids from the MC)

| Ticket | What | Depends on | Size |
|---|---|---|---|
| T1 core | the rate in `FightClock`, the per-unit clip rate in the controller (both prototyped on `impl-0785-quick-combat`, section 9), a pre-strike rate for the run-up (section 9 item 3: not the line-up knobs), V3's early end through the normal end test; TEST keys default 0; offline: trigger_scene / combat_scene lengths per variant and kind, the trigger stream and `ClipEnded` on the scaled clock, no fight at the limit, ASan | 0042's open combat branches merged (5061, 5072, 5074, lead-0042 #16107) | 6-8 h |
| T2 option | `[Extras] QuickCombatAnimations` in the proxy's options, the server.cfg line, the logs, `docs/OPTIONS.md`, the installer's options page, D118 refusal text for bad values; the rule A answer (render_config key) | T1 | 3-4 h |
| T3 sounds | the sound rule under a rate above 1 (section 4): which sounds keep, thinning, the battle bed's end; live listening pairs against stock | T1 | 3-5 h |
| T4 acceptance | live pairs on the product path (laptop or a workstation instance): each value against stock for melee, ranged, city, charge, a kill, two fights in a row on one unit and an AI turn with fights the human sees; checks: `EndCombatSim` and the damage events after the server's end, no hold to the watchdog, no fight at the limit, flags back, the turn ends; the pictures and an MP4 for the owner | T1-T3 | 4-6 h |

About 16-23 h in all. A prototype of T1's first half (the rate, measured offline) is on this ticket's branch (section 9).

## 8. The videos (the owner's MP4s)

**Where** (never in git, COMMON 27): the owner's deliverables folder, `Desktop/c5-64bit-patch-deliverables/quick-combat-0785/`:
`0785-melee.mp4`, `0785-ranged.mp4`, `0785-mounted.mp4`, `0785-city.mp4`, `0785-gunmelee.mp4` (each 2 x 2 panels:
STOCK, V1, V2, V3; 1280 x 934, H.264, 30 fps, 160-258 frames, 21-36 MB) and `V4-whole-fight-2x/` (the same five, STOCK
beside V4); `videos_0785.json` in each folder (sizes, frames, panel lengths). SHA-256 of the main five: city 1ad47ab5...,
gunmelee 3c20e4cb..., melee cf4b5100..., mounted db97b371..., ranged a3895195... Every panel is captioned
"DIAGNOSTIC MOCK-UP: stock footage retimed (laptop, stock EXE, no Vibrant Textures); not the patch's rendering" (D112,
D94: the laptop's Steam install has no Vibrant Textures). No sound.

**How** `[L]`: laptop tb1 (the machine's own Steam EXE, stock: no proxy, no server, the instance's 32-bit VP DLL; mods cp,
vp, eui), headed testbed job `20261125-235903-1300` (2026-11-25 23:59-00:06 EST) of
`server/evidence/0785/fight_capture_job.py`: a copy of `TB-TINY_0008` (sha256 b2ceb663..., Tiny, turn 8), Quick
Combat sent off and read back false, Quick Movement off, the minor civs met in memory (no greeting popup), the popups
closed before each fight (none were open), the pointer moved off the fight; per fight two units spawned by Lua, the
camera on the pair (one-argument LookAt, 3 wheel ticks in, the plot's pixel checked on the EXE's camera), the order by
the selection net message, DXGI desktop duplication of every displayed frame (30 fps: the laptop's frame cap; 241-331
frames per fight, interval p50 33.3 ms), colour JPEG at 1/1.6. A Lua listener stamped the events; the restore by
SHA-256 and `provision.py verify` passed (exit 0). The variants are made by `make_videos_0785.py` from that footage with
the cut points of `server/evidence/0785/cuts_0785.json` (chosen by eye on contact sheets; section 3.1's rules: line-up
cut with a 0.15 s blend, first strike at 1x, the rest at 2x / 3x with the frames an output frame spans averaged, or a
0.35 s blend to the end frame). So V1-V3 show the stock picture retimed: what a faster fight clock does to the figures
(their clips and motions scale together), with two differences from a real implementation: the line-up cut is a blend
where the real thing would not lay the figures out at all, and anything off the fight (water, other units) is sped up
too in the mock-up.

**Stock's fights as recorded** `[L, Lua clock of the job; RunCombatSim -> EndCombatSim]` and the panel lengths (order
to the end frame, s):

| Fight | Run -> End | cuts: line-up end / first strike shown / end | STOCK | V1 | V2 | V3 | V4 |
|---|---|---|---|---|---|---|---|
| melee: Swordsman on a barbarian Swordsman | 4.10 | 1.0 / 2.1 / 4.4 | 4.40 | 2.46 | 2.07 | 1.66 | 2.23 |
| ranged: Archer on a barbarian Warrior (two plots) | 4.70 | 2.4 / 3.6 / 5.0 | 5.00 | 2.05 | 1.82 | 1.70 | 2.50 |
| mounted: Horseman on a barbarian Spearman | 6.13 | 1.0 / 2.3 / 6.5 | 6.50 | 3.60 | 2.90 | 1.85 | 3.28 |
| city: Swordsman on M'banza-Kongo (city state) | 2.97 | 0.25 / 1.6 / 3.25 | 3.25 | 2.35 | 2.08 | 1.88 | 1.64 |
| reforming melee: Great War Infantry on a Machine Gun | 5.96 | 1.75 / 2.5 / 6.3 | 6.30 | 2.87 | 2.24 | 1.32 | 3.19 |

What the sheets show `[L, by eye]`: the melee line-up is about 0.75 s (both sides take their stance before the charge),
the GWI's reform about 1.5 s (figures re-laid in place, then aiming), the ranged attack about 1.9 s from the order to
the volley's launch (the camera's move to the target, the archers' stance), the city attack almost none (the
swordsmen run at once); the walk home 0.5-1.0 s in every kind; the damage numbers appear about 0.2 s after
`EndCombatSim`. An earlier job (`20261125-232503-28d3`) is not used: a city state's greeting popup covered four of its
five fights (the reason for the meet-and-close steps); its Run -> End times were 3.96 / 4.65 / 5.49 / 3.00 / 5.77 s
(melee, ranged, mounted, city, reforming melee), within 0.2 s of these except the mounted fight (0.64 s shorter).

Incident on the way (`[L]`, resolved): job `20261125-233832-21f8` met every player in memory, the major civs too; their
first-contact leader screens silenced the Lua channel and the harness stop refused (exit 6, game left running). MC-B's
(A) (#16318): job `20261125-235559-854c` pressed Escape three times (the channel answered), the harness stop passed, the
job's backup was restored by hash and `provision.py verify` passed. Rule for later fight drivers: meet minor civs only.

## 9. The prototype on this branch (TEST ONLY, never merged by 0785)

Branch `impl-0785-quick-combat` (lead-0042's yes #16107: TEST keys default off, measured offline, the combat core
untouched). What is built `[C: the code]`:
- `FightPlayer::rate(const Fight&)` (default 1) and `Fight::rate`; `FightClock::frame` steps a started fight by
  `dt x rate` (its elapsed time, its limit and the player's `advance`); `FightClock::unitRate(owner, unit)` gives the
  rate of the unit's started fight (`server/src/units/srv_units_fights.{h,cpp}`).
- `Controller::setRate(UnitKey, rate)` / `clearRates()`; `apply` takes `dt x rate` for such a unit
  (`render/include/c5r/unitanim/controller.h`, `render/src/unitanim/controller.cpp`).
- `AnimRunner::setQuick(rate, skipLineup)` (off: 0); `ControllerFightPlayer::rate`: 1 until a hit of the run's result
  has landed 0.35 s ago in fight time, then the quick rate; with `skipLineup` the fight's `reform_first`, `turn_first`
  and `attack_from_stance` are off; every frame the fighters' controller rates come from `FightClock::unitRate`; a
  residual walk after the end steps at the quick rate (`server/src/units/srv_units_anim.{h,cpp}`). No host key yet
  (the live wiring is T1's), so the server as built on this branch behaves as main.
- `trigger_scene.exe` (`server/tests/effects/trigger_scene.cpp`): `--quick-rate R` (1 < R <= 8) and
  `--quick-skip-lineup`, the same rule in its own player and the same controller rates, and a `quick:` line
  (`firstLanding`, `rateFrom`, `fightEnd` in fight time, `wallEnd` in wall time from the fight's start to its OwnerEnd,
  `atLimit`).
- Driver `server/evidence/0785/quick_scenes_0785.py`: five kinds x two cases x four arms (off; V1 = rate 2 + skip;
  V2 = rate 3 + skip; R2 = rate 2, line-up kept) x seeds 1-3, every run through trigger_scene's own checks of the
  trigger stream (R1-R8 of `unit-combat-server.md` 7.4 on the scaled clock).

**Offline result** `[C: run 2026-11-25 23:00-23:14 EST, workstation (loaded: an indication of lengths in fight
frames, not a timing claim), trigger_scene from this branch @ 2026-11-25 22:49 tree, the pure_vp install copy, 0327's
database copy; F:/c5-64bit-work/0785/qs.csv, qs.log]`: **RESULT PASS, 120 runs, 0 not OK, 0 at the limit**. Means
over cases and seeds, wall seconds from the fight's start to its OwnerEnd (first landing in brackets):

| Kind (cases) | off | V1 (2x after the first landing, line-up off) | V2 (3x, line-up off) | R2 (2x, line-up kept) |
|---|---|---|---|---|
| ancient melee (Swordsman, Warrior pairs) | 3.27 (0.80) | 2.25 (0.80), 0.69x | 1.92, 0.59x | 2.25, 0.69x |
| reforming melee, type 1 (GWI / Infantry on MG, turned away) | 4.57 (2.30) | 3.37 (2.10), 0.74x | 3.07, 0.67x | 3.63, 0.79x |
| mounted (Horseman on Spearman, Knight on Pikeman) | 4.19 (1.09) | 2.84, 0.68x | 2.42, 0.58x | 2.84, 0.68x |
| ranged (Archer on Warrior, Cannon on Musketman) | 3.22 (1.92) | 2.70 (1.97), 0.84x | 2.58, 0.80x | 2.75, 0.85x |
| melee on a city (Swordsman, GWI) | 2.56 (1.56) | 2.58 (1.92), 1.01x | 2.49, 0.97x | 2.25, 0.88x |

**What this says** `[C for the numbers, I for the reading]`:
1. The rate after the first landing works on every kind, with the trigger stream's checks passing and no fight at the
   limit: the clock, the clips and the triggers stay together (lead-0042's point 2 of #16107, offline).
2. **Route S's line-up knobs are not where the time before the first hit goes.** Switching off `reform_first`,
   `turn_first` and `attack_from_stance` saved 0.2 s of the reforming melee's 2.3 s to its first landing, nothing in
   the ancient and mounted cases, and made the ranged and city cases' first landing 0.05-0.36 s *later* (without the
   phase-2 stance the attacker plays its whole combat-ready entry before the strike `[I: 18.23's attack_hold rule]`).
   Under route S most of the time before the first hit is the approach (melee figures run to contact: route S's type 1
   approach is 1.0-1.7 s, `unit-combat-server.md` 18.15, where stock strikes from its slots), the combat-ready entry and
   a projectile's flight.
3. So in the shipped choreography the owner's wish [reworded for privacy] to skip the line-up is best done as **the run-up at a higher rate too**
   (for example 1.5x until the first strike's clip starts, then 1x through the first landing, then 2x or 3x), not by
   switching the phase knobs off; the knobs stay as they are (they are stock parity, D66). This is T1's first
   measurement to make (a pre-strike rate, the same `rate()` hook); the videos (section 8) show the stock picture with
   its line-up cut, which is what a faster run-up approaches.
4. Ranged and city fights gain least (0.80-1.0x) because most of their length is before the first landing; V3 (cut
   after the first landing) or a faster run-up is what shortens them.

Not built: V3's early end (T1, through 5072's end test in `Sim::tick`, lead-0042 #16107 point 3); the pre-strike rate;
the host key and the live path; `server.exe` was not linked. The changed server sources were compiled and tested by
`build_units_tests.py` (clang-cl /W3 /WX, every `server/src/units/*.cpp` with this branch's render library):
`test_scene_units: 107 of 107 cases passed` (2026-11-25 23:2x EST, the pure_vp install, 0327's database) `[C]`; no
ASan run and no rule A run (the library holds no fight, `offline-scene-harness.md` 35).

## 10. Not verified, open

- Every projected length in 3.3 (`[I]`); section 8 measures the stock cut points on footage (by eye, one fight each).
- No live route S fight was played faster: the prototype has no host key; the EXE side (hold, `EndCombatSim`, flags,
  damage numbers) under a faster server fight is reasoned (section 4), not seen. T4's live pairs are the check.
  *(Answered 2026-11-27 by 0799, section 14: seen live at V2, every check of section 4 held.)*
- The mock-ups retime stock's picture; route S's own picture of the same fights was not recorded for this ticket.
- The sound behaviour at 2x and 3x (T3); the videos carry no sound.
- Whether the trigger stream and `ClipEnded` follow the scaled clock exactly (T1's offline check). Answered
  2026-11-26 by 0796 (section 11.4: R1-R8 pass on the scaled clock in 120 runs; the hit effects needed a per-hit
  mapping to real time, 11.2).
- The owner's choice of values and of the category (section 6).

## 11. T1 as built (ticket 0796, D270 V2)

Written 2026-11-26 from 13:10 EST by W178 (account B, under epic 0042's claim), branch `w178-0796` from main 4a36d087a.
The prototype of section 9 ported by hand onto main's code (after 5061, 5072, 5074; never merged from
`impl-0785-quick-combat`). Marks as in the head of this file.

### 11.1 The rule, in one place `[C]`

`render/include/c5r/unitanim/quick_combat.h` (header only): `QuickCombat {rate, pre_rate, react}` and
`QuickCombatRate(result, elapsed, q, ranged, released)`, asked by the fight clock before every step of a started fight:

- off (`rate <= 1`): 1, always (the rule before 0796; every `dt x 1` below is `dt` exactly, so main's arms are unchanged);
- `pre_rate` until the **first strike starts**: the first hit the core holds (hits enter the result at their landing),
  a city's first shot at its launch, and before both: in a melee fight a figure's first `Strike` step, in a ranged fight
  (the record's `kCombatRanged`) the release of its first projectile (a `Transfer` trigger of the attacker's figures in
  the controller's last apply);
- 1 from there until the first landing plus `react` (0.35 s, the target's reaction);
- `rate` after it.

`QuickCombatV2()` is the product's V2: rate 3, react 0.35, pre_rate as chosen in 11.4.

Two findings that shaped the rule `[C: trigger_scene --dump-core steps.csv, 2026-11-26]`: (1) route S's melee approach is a
run charge: the attacker's figures enter `Charge` (1120) at t 0, so a `Charge` step is run-up, not the strike (with
`Charge` counted the run-up rate never applied to a melee); (2) an archer's `Strike` step starts 1.63 s before its arrow
lands (Archer on Warrior, two plots: strike 0.633, first landing 2.266): the draw and aim are inside the strike state, so
with the strike state at 1x a ranged fight kept 2.0 s at 1x and could not shorten towards its panel; the release is
where stock's video shows "the volley in full flight once" (3.1), so a ranged fight's 1x part starts there.

### 11.2 Where the rate acts `[C]`

| Part | File, function | What changes (off: nothing) |
|---|---|---|
| the fight clock | `srv_units_fights.{h,cpp}`, `FightClock::frame` step (2) | `FightPlayer::rate(f)` (new virtual, default 1); `f.rate`; `f.wall += dt`; `f.elapsed += dt x rate`; `advance(f, dt x rate)`; the limit in fight time; `unitRate(owner, unit)` = the rate of the fights stepped in the last frame (their end frame too) |
| the clip clocks | `controller.{h,cpp}`, `Controller::setRate` / `clearRates`, `apply` | a unit with a rate takes `dt x rate`, its per-frame cap (`max_steps`, `max_dt`) scaled the same, so a hitch drops the same real time as at 1x |
| the server's player | `srv_units_anim.{h,cpp}`: `ControllerFightPlayer::rate`, `AnimRunner::apply`, `setQuickCombat` | the rule on the run's result; each frame the fighters' controller rates from `unitRate` right before `m_ctl.apply` (the clock's frame runs earlier in the same server frame, in `AnimFeed`) |
| hit effects and city shots | `srv_trigger_tap.{h,cpp}` `AnimTriggerTap::fightClock` | the routes time a hit as fight start + hit time; with a rate each new hit's (and city shot's) time T goes to the routes as `wall - (elapsed - T) / rate` of the step it was taken in, so a hit taken in its landing frame is neither scheduled late nor dropped as late (a first version shifted the start by `wall - elapsed`: lateness then counted in fight seconds, and at 3x a hit could pass the routes' 0.1 s late drop) |
| unit projectiles | none (`srv_effect_routes` unchanged) | a unit projectile's flight keeps its planned real-time path. A projectile released in the phase at 3x would land later than its core hit by up to 2/3 of its flight, or be force-ended at the fight's owner end; measured 0 such releases in every case (11.4), so no change in T1 (lead-0042 #17723: an `addFlight` hunk scaling the path by the rate was written, then taken out as untested); a follow-up for 0798/0799 |
| the switch | `srv_units_scene.{h,cpp}` `UnitsOptions::quickCombat` (0 off, 1 V2) | the runner's `setQuickCombat(QuickCombatV2())` and one log line |

What follows by construction: `ClipEnded` (the clock compares clip instances, which end sooner on the scaled clip
clock), the trigger stream's frame records (the crossed triggers of the scaled clips, one record set per real frame), the
fight motion (`FightMotion` at `f.elapsed`), the geometry hooks (`onFightRun` at fight time), the fight's `OwnerEnd`
earlier. A walk after the fight's end (residual, `m.t += f.dt`) stays at 1x with its clips at 1x (the prototype stepped
the motion at the rate with the clip at 1x); with `walk_home` on (the default) the walk home is inside the fight. The
line-up knobs and every 50xx parity knob stay as they are (ON in every arm).

The test key (added after main's merge with 0753, lead-0042 #17632, #17810): `render_test_units_quick_combat` (TEST
ONLY, 0 default | 1 V2) in `srv_render_host.cpp` (`g_unitsQuickCombat`, `UnitsOptions::quickCombat`, written to
`render_config` as "0" by default, parsed 0 or 1, anything else refused), read by `sceneshot.cpp` (absent = 0; said only
when 1), with refusal rows in `test_render_host.py` and the default in `test_recorder_host.py`. Rule A: with the key 0
nothing the server draws changes; the scene library holds no fight. Not in T1: the player key `[Extras]
QuickCombatAnimations` (T2, 0797).

### 11.3 Offline tools `[C]`

`trigger_scene` (`server/tests/effects/trigger_scene.cpp`): `--quick-v2`, `--quick-rate R`, `--quick-pre-rate P`,
`--quick-react S`, `--quick-report`; a line `quick: rate= pre= react= firstStrike= firstLanding= rateFrom= fightEnd=
wallEnd= atLimit= endReason= transfersAtRate=` (fight time but wallEnd, the real seconds from the fight's start frame to
its OwnerEnd; transfersAtRate: projectiles released in the phase at the rate). The driver
`server/evidence/0796/w178/quick_scenes_0796.py` (five kinds x two cases, case 0 the video's pair; arms off, V2, V2p1,
V2p15, V2p3 (V2 with the run-up at 1 / 1.5 / 3); `--effects --geometry`; every run through
trigger_scene's own checks R1-R8 of `unit-combat-server.md` 7.4) and the build and run script
`server/evidence/0796/w178/allb178.sh`. `test_units_fights.cpp` `testPlaybackRate`: the clock at 3x (own time, the
player's steps, the end, the limit at 12 s fight time = 4 s real, `unitRate` in the end frame) and bad rates as 1.

### 11.4 Offline results `[C]`

Run 2026-11-26 14:31-14:37 EST (final; the P choice from the run of 14:09-14:22 with the same lengths), workstation
(loaded: fight lengths in frames of 1/30 s, not a timing claim), trigger_scene of `w178-0796` at 194515aa2 plus the
working tree of 14:28 (the per-hit mapping), the pure_vp install copy, 0327's database copy, `--effects --geometry`,
seeds 1-3; `F:/c5-64bit-work/0042/w178/allb/q-p3.csv`, `logs/quick_p3.log`. **RESULT PASS: 120 runs, every run
trigger_scene OK (R1-R8 on the scaled clock), 0 at the limit, every V2 run shorter than its off run, the rate after the
first landing in every V2 run; 0 hit effects late, 0 flights forced at the owner end, 0 projectiles released in the
phase at 3x.** Means over seeds, real seconds from the fight's start frame to its OwnerEnd:

| Kind, case 0 = the video's pair (case 1) | off | V2 (P 2) | V2, P 1.5 | V2, P 3 | panel V2 (stock) | V2 / panel | V2/off vs panel V2/stock |
|---|---|---|---|---|---|---|---|
| melee: Swordsman on Swordsman (Warrior on Warrior) | 3.27 (3.83) | 1.60 (2.03) | 1.67 | 1.53 | 2.07 (4.40) | 0.77 (0.98) | 0.49 vs 0.47 |
| ranged: Archer on Warrior, two plots (Cannon on Musketman) | 3.30 (3.13) | 2.30 (1.57) | 2.47 | 2.07 | 1.82 (5.00) | 1.26 (0.86) | 0.70 vs 0.36 |
| mounted: Horseman on Spearman (Knight on Pikeman) | 4.92 (5.74) | 2.08 (2.37) | 2.27 | 1.84 | 2.90 (6.50) | 0.72 (0.82) | 0.42 vs 0.45 |
| city: Swordsman on a city (GWI on a city) | 2.42 (2.70) | 1.97 (1.69) | 2.13 | 1.97 | 2.08 (3.25) | 0.95 (0.81) | 0.81 vs 0.64 |
| reforming melee: GWI on MG, turned (Infantry on MG) | 4.57 (4.57) | 2.53 (2.53) | 2.80 | 3.07 | 2.24 (6.30) | 1.13 (1.13) | 0.55 vs 0.36 |

The run-up rate: P 2 is `QuickCombatV2()`'s (lead-0042 #17723). Sum of the five case-0 misses against the panels: P 1.5
104 %, **P 2 95 %**, P 3 119 %; P 1 (the run-up at 1x, run of 14:09) is longer in every kind (melee 1.80, ranged 2.87,
mounted 2.60, city 2.27, reforming 3.30).

**The ticket's 10 % to the panels is met for city (-5 %) only** (and for the second melee and ranged pairs: -2 %, -14 %).
Why the others miss `[C for the numbers, I for the reading]`:
- melee and mounted are short because route S's own fights are: off, route S plays the video's pairs in 3.27 and
  4.92 s where stock took 4.10 and 6.13 s (Run -> End, section 8); the speed-up itself matches the video (V2/off 0.49
  and 0.42 against the panels' V2/stock 0.47 and 0.45). The gap is a parity matter of the off fights (5068's charge of
  all 12 riders may lengthen mounted), not of the rate.
- ranged and reforming melee are long because stock's video cut a long line-up that route S does not have in that
  form: stock's archer stands 2.4 s from the order before its volley (the camera, the stance), the GWI 1.75 s; route
  S's archer releases at about 1.2 s of fight time `[I: from the V2 and off lengths]` and its arrow lands at 2.3 s, the GWI's first strike starts at 1.53
  s. The 1x part (the release and the flight, or the swing) is longer under route S than the video's 1.2 s / 0.75 s.
- So a rule that also matched the ranged and reforming panels would need a shorter 1x part (for example the first
  strike from its landing minus a fixed span), which D270's "the first strike at 1x" does not give; not tuned per kind
  (lead-0042 #17632).

Knob-off identity `[C]`: `run_charge_scenes` 51/51 and `run_trigger_scenes` 19/19 (`--effects --geometry`), main's
trigger_scene (4a36d087a) against this branch's, every output file byte-equal (75 + 19), 2026-11-26 14:37-14:45.
Rule A `[C]` (MC-B's go #17897): `run_all.py --only offline-equals-live`, the C: library copy (17 bundles, matching the
master), asset root mods548-vt, branch at bae56f8d4 (main 6d5baae43 with 0753 merged, the test key in): **PASS 18
passed, 0 failed** (797 s), 2026-11-26 16:23-16:51.

Builders and suites at bae56f8d4 / c745d2ca6 (after main 6d5baae43's merge) `[C]`, 2026-11-26 16:02-18:37: server release
on pins-5.5 PASS; units fights, `test_scene_units` 108/108, unit extras 14/14, unitfeed 24 passed, effect routes, trigger
emitter, queue test, extras test PASS; render ctest PASS (0 skipped); every c5render consumer of `compiled_by.py`'s list
links (farm, unit shadow, forest, fow, overlay scene, scene shadow, ice, water, derived, scene bundle, sceneshot
`--smoke`, models, cut tap, decal, exe field, pages, live terrain, render tests); identity again against a main reference
rebuilt from 6d5baae43 in a detached worktree: 51/51 + 19/19, 75 + 19 files byte-equal. ASan (MSVC): `test_scene_units`
108/108, `run_units_fights_test --asan` OK. `test_render_host.py` on the loaded workstation (18:05-18:35, two other teams'
builds): 9 of 147 failed, all timing or throughput (a tap load not seen in time, draws 46 of 75, pacing ratios); rerun
alone (18:55-19:10): this branch 2 failed (`test_feed_drained_every_iteration`, `test_second_server_on_one_section_refused`),
main 6d5baae43's own build 2 failed (`test_recording_draws_with_the_flag_unless_told[0-0]`, `[1-8]`), each of the 9
passing in at least one of the two runs: load flakes, not 0796's (0796 adds one parsed key). The new refusal rows
(`render_test_units_quick_combat` "2", "on") pass. `test_recorder_host.py`: 19/20 in the loaded run
(`test_bundle_from_the_host`: the recording did not finish, "render thread did not stop within 5 s", before the new
assert), 1/1 alone. `trigger_scene --asan` does not compile on main (MSVC C4456 at main's `for(const FigureStep& s ...)`
loops under /WX, known since 5052): built with `CL=-wd4456` in its out folder's `vcvars-env.json` (the builder runs cl
in that cached environment; a `/wd4456` value is turned into a path by MSYS), no source change. Under ASan then
(19:08-19:11): the five video pairs off and V2 (`quick_scenes_0796.py --arms off,V2 --seeds 1 --cases 0`) 10 runs PASS,
0 ASan reports; the unitanim controller and combat tests through `render/build.py --asan --test` 0 ASan reports.

Seen on the way `[C]`: with P 3 the reforming melee's first `Strike` step comes at 0.367 s instead of 1.533 s and the
fight is longer (3.07 s): at a rate r the core takes r steps of 1/30 s per frame on one frame's controller feedback, so
a high run-up rate changes the choreography's waits `[I]`; at P 2 and in the 3x phase every case kept its checks.

### 11.5 What T2-T4 need from T1

- **T2 (0797, the option; as built: section 12, no server.cfg line, the server reads the options file):** `UnitsOptions::quickCombat = 1` from `[Extras] QuickCombatAnimations = 1` (server.cfg);
  `QuickCombatV2()` holds the values; the test key `render_test_units_quick_combat` is T1's (11.2), so T2 maps the
  player key onto `UnitsOptions::quickCombat` (or onto that key) and rule A keeps answering through it.
- **T3 (0798, sounds):** the trigger stream sends every Sound trigger the scaled clips cross (one record set per real
  frame); a clip at 3x crosses its triggers three times as often. Unit projectiles: a projectile released in the 3x phase
  keeps its real-time flight (lands late by up to 2/3 of its flight or is cut at the owner end); measured 0 such
  releases in the ten cases (single volleys only: the archers' and the city's one volley, the cannon's one shot); a
  fight with a second volley after the first landing would show it (the removed `addFlight` hunk: path duration / the
  fight's rate at launch).
- **T4 (0799, live):** nothing in T1 was seen live. The EXE side (the hold, `EndCombatSim`, the damage numbers, the
  barrier) is reasoned in section 4; the clip cap per frame (`max_dt`) is scaled with the rate, so a 3x fight at
  below 15 fps keeps its clips with its clock.

### 11.6 Not verified (T1)

- No live run (T4). No server.exe fight at a rate (the test key exists, but no game was run with it; the server's path
  is the same rule as trigger_scene's player, built and tested by the units builders). *(Answered 2026-11-27 by 0799,
  section 14: server.exe fights at V2 live, through the player's key.)*
- Fights with several volleys, air fights, nukes, ship fights at a rate: not among the ten cases.
- The sound at 3x (T3).

Sources: `unit-combat-server.md` (0, 3, 4, 6, 10, 18.15-18.23), `combat-choreography.md` (1, 3, 4, 5, 7, 8),
`offline-scene-harness.md` 35-37, `tools/capture/README.md`, the code files named.

## 12. T2 as built (ticket 0797, D270)

Written 2026-11-27 from 06:55 EST by impl-0797 (account B), branch `task-0797-quick-combat-option` from main 61481e4ad.
`[C]` read or written in this repository's code by this ticket, `[T]` its unit tests. No live run (T4, 0799).

### 12.1 The key `[C]`

- `[Extras] QuickCombatAnimations`, option id **42** (MC-B #18619; id **41** is a reserved empty row for ticket 0787's
  `DeferAIDiplomacy`, filed with the same "next free id after 39/40"; 0787 fills it). A visual addition (`kCatVisual`,
  governed by `EnableVisualAdditions`), range 0-1, default 0 (D169, D255), title "Quick combat animations", no `needsKey`,
  not a test value. `options/include/vp64_options.h`, `options/src/vp64_options.cpp`.
- **Why no `needsKey`:** it works under three options that are no extras (`ServerRenderer`, `ServerUnits`, `ServerCombat`,
  all `kCatNone`). `needsKey` may name only an `[Extras]` bugfix or visual row: `Extra()` gives a non-extra
  `kExtraNotAnExtra` (so the extra would always be off), the table test refuses it (`ExtrasRuleViolations`) and the
  installer's schema refuses it (`options_schema.py`: "the extra X needs Y, which is not an extra"). So the check is one
  function in the options module, `Vp64Opt::QuickCombatAnimationsState(o, buf, cap)`: `Extra()` first (the switch, then
  the own line), then `ServerRenderer`, `ServerUnits`, `ServerCombat`, each `0` giving value 0 and its own line; returns
  the value in force (0 off, 1 V2) and writes the one line.
- **The game's Quick Combat** is no option of this file (the game setup's `GAMEOPTION_QUICK_COMBAT`, the user options):
  with it on the DLL makes no combat call and the server has no fight to shorten, so the key needs no check of it; the
  help text and `docs/OPTIONS.md` say so. No per-fight log line (the units files are epic 0042's).
- **Help text** (written into new options files, read by the installer): "Needs ServerUnits = 1 and ServerCombat = 1"
  names no switch and no `[Extras]` checkbox, so the installer's page puts the box under `EnableVisualAdditions`, among
  the visual additions after `PerimeterGarrisons` and before the road options (`DefaultFileText`'s order) `[T]`.

### 12.2 Where it reaches the server `[C]`

- **No server.cfg line.** The proxy writes `options_file=<path>` into server.cfg (one-off 9042); the server loads the
  same file with the same code at start (`server/src/srv_options.cpp`, `SrvOptions()`). The proxy needs no change: its
  start log's extras loop (`proxy/src/proxy_options.cpp`) and the server's (`srv_options.cpp` `LogExtras`) list every
  `[Extras]` row by themselves (`options: extras: QuickCombatAnimations: ...`, the extra's own state only).
- **The consumer:** `server/src/render/srv_render_host.cpp` `ParseHostConfig`: `g_unitsQuickCombat` starts from
  `QuickCombatAnimationsState(SrvOptions(), ...)`; the 0796 test key `render_test_units_quick_combat` (0 | 1), when
  server.cfg names it, wins (bad values refused as before: the server does not start, D125's route). `HostStart` writes
  one line into render.log and server.log: `render host: quick combat V2: QuickCombatAnimations: in effect
  (QuickCombatAnimations = 1 from the file; EnableVisualAdditions = 1 from the file)` or `render host: quick combat off:
  <reason>` (the switch, the own line, `ServerRenderer = 0`, `ServerUnits = 0`, `ServerCombat = 0`, or the test key).
  `g_unitsQuickCombat` goes to `UnitsOptions::quickCombat` (0796: `AnimRunner::setQuickCombat(QuickCombatV2())` and its
  log line `units: quick combat (0796): V2`).
- **Rule A:** the recorder's render_config already carries `render_test_units_quick_combat` from `g_unitsQuickCombat`
  (0796), now the value in force from the player's key; sceneshot reads it (absent = 0). With the key at its default 0
  nothing the server draws changes (the value is 0 as before 0797).
- **Bad values** (`2`, `-1`, `yes`, `on`, `1x`, empty, `1.0`, overflow): one warning line each in vpproxy.log and
  server.log (`line N: QuickCombatAnimations = 2: not a whole number from 0 to 1; the default 0 is used`), the default
  0 `[T]`. A value outside its section is honoured with a warning, as every key.

### 12.3 Tests `[T]`

`options/tests/test_options.cpp` `TestQuickCombatAnimations` (the row, the key's spellings, ten state cases with their
lines, a short buffer, bad values, the default file's place and round trip), the pins of `kCount` (43) and of id 41's
reserved row; `TestDocs`'s buffer raised from 64 KB to 128 KB (`docs/OPTIONS.md` passed 62 KB with this entry).
`tools/installer/tests/test_options_schema.py` `test_quick_combat_animations_row` (the checkbox under the visual
switch, its place, the schema row, the Pascal line, the release's option set inside 0-1 only). Results: section 12.4.

### 12.4 Results `[C]`

2026-11-27 06:30-09:20 EST, workstation (loaded by other teams' builds; times are not timing claims), the builders of the two
shared sources (`tools/exebuild/compiled_by.py`) through `server/evidence/0797/allb0797.sh`; log of steps
`server/evidence/0797/results.txt`. Sources as on branch at ab76df0bf (main 7608a977e merged).

- `test_options` x86 and x64: 1220 passed, 0 failed each (1170 on main before; +50: `TestQuickCombatAnimations`, the pins);
  options ASan (`options/test_asan.py`): OK.
- installer `test_options_schema.py`: 28 passed (`test_quick_combat_animations_row` new); harness `test_installer.py`: 61
  passed; `test_safety_static.py`: 55 passed; the queue tests (`tools/queue/tests`, through the lock): 123 OK.
- server release build on the VP 5.5 pins (runbook 1.2, with the proxy; no LTO link): OK (141 s on C:).
- srv_render_host.cpp's builders: units tests 108/108, unit extras 14/14, unitfeed, farm fields, forest, fow, overlay scene,
  scene shadow, scene bundle tests, sceneshot `--smoke`, render tests: every one links (and its tests pass where run);
  `test_render_host.py` 149 passed (the 0796 key's refusal rows and the render_config default unchanged);
  `test_recorder_host.py` 21 passed.
- vp64_options.cpp's other builders: `test_options_boot.py` 13/13, `test_proxy_rt.py` 240/240 (against the server build
  above), `run_extras_test.py` OK, `run_hidden_embark_test.py` PASS, `shell/build.cmd` BUILD OK (it needs
  `C5_SHELL_BUILD`, an output folder of the checkout's own; refused without it).
- Rule A: no offline-equals-live run (MC-B #18663: with the default 0 nothing drawn changes; the 0808 ruling).

### 12.5 Not verified (T2)

- No live run: the line in a real server.log, the fights at V2 on the product path (T4, 0799). *(Answered 2026-11-27 by
  0799, 14.3: both lines in a real server.log, V2 and off.)*
- A run where the proxy refuses route S at start for another reason (ServerCombat = 1 but a part cannot work: the game
  plays every fight itself and the patch shows one error report): the server's `g_unitsQuickCombat` follows the
  options file, not the proxy's answer; whether the server's figures then play a fight the EXE times at V2 is T4's to see
  `[I]`.

## 13. T3 as built (ticket 0798, D270): the sounds at the quick rate

Written 2026-11-27 from 18:05 EST by impl-0798 (account B), branch `task-0798-quick-combat-sounds` from main 0e4c59496.
`[C]` read or written in this repository's code by this ticket, `[T]` its unit tests, `[O]` its offline runs
(trigger_scene, the trigger stream as the server writes it, no game). No live run (13.6).

### 13.1 What went wrong at 3x before 0798 `[C]`

The trigger stream sends every Sound trigger the fighters' clips cross (section 11.5). At a rate r the controller steps a
fighting unit `dt x r` per frame (0796), so:
- **Lateness and order in clip seconds.** The controller stamps each crossed trigger with `offset`, the seconds into
  that frame's steps (`render/src/unitanim/controller.cpp`, the trigger walk: `k * h + into`), and at a rate those are
  the unit's clip seconds (0 .. `dt x r`). The emitter took `late = dt - offset` (clamped at 0): at 3x two thirds of a
  frame's crossings counted 0 late, and the frame's records were ordered by clip seconds against other units' real ones.
- **A loop outlived its clip.** A Sound trigger of a looping script keeps its loop alive over its `duration`
  (`srv_trigger_emitter.cpp`: age = late - duration, then the 0.1 s combat heartbeat in real seconds). The duration is
  clip seconds: at 3x the clip leaves the interval in a third of the real time, but the loop was kept the whole duration
  in real seconds, up to 2/3 of it too long. (It still ended at the fight's OwnerEnd, R7.)
- **One-shots three times as dense.** Every one-shot the clips cross is sent: a figure's impacts, its run vox, a
  volley's fire sounds came r times as often in real time; each plays at its own length in the EXE, so they pile up
  (the "machine gun"). Loops do not: a renewal of a live loop starts nothing (exe-audio.md 4.2), so a bed at 3x is
  renewed more often and is still one sound.

### 13.2 The rule `[C]`

`server/src/effects/srv_trigger_emitter.{h,cpp}`, `EmitterParams::quickSounds` (default on), acting only on a Sound
trigger whose unit's clip clock ran faster than real time in that frame (`TriggerIn::rate > 1`; the rate is
`Controller::rateOf` of the controller's last apply, filled by `srv_trigger_controller.h`'s `triggersOf(controller, ...)`,
which `srv_trigger_tap.cpp` and `trigger_scene` call):
1. **Real seconds.** The trigger's place in the frame is `offset / rate`, its lateness `dt - offset / rate`, a loop's
   keep-alive `duration / rate`. So the late drop (1.5 item 1, 0.1 s), the order of the frame's records and the
   heartbeat are real time, as at 1x.
2. **Thinning of one-shots per unit and script.** Key (player, unit, script name after `$(...)`; the unit's figures
   together): each one-shot trigger adds `1 / rate` to the key's credit (a new key starts at 1, the credit is capped at
   1); it is sent only when the credit reaches 1, which it then spends. So per unit and script: the first is always sent,
   then one in r (at 3x frames 1, 4, 7 of a trigger every frame; figures 0, 3, 6, 9 of twelve crossing it in one frame),
   and the real-time density is the one at 1x. A sound at rate 1 is always sent (and spends the credit as the rule at 1x
   does), so **the first strike, played at 1x (0796), keeps every sound**. The run-up at 2x keeps one in two of its run
   vox and foot one-shots; the 3x part one in three of its impacts, cries and falls. **A figure's turn:** when the credit
   would send a one-shot from a figure that sent the same script less than `quickFigureGap` (0.1 s real) before, that
   figure passes its turn and the credit stays at 1 for the next figure's crossing (a figure's two footfalls of one
   combat-ready clip, 0.29 clip s apart, are 0.1 s apart at 3x; a run-charge clip restarting). Credits and turns are
   dropped at the unit's fight start and end. *(First built per (unit, figure, script), 18:08: that kept every figure's first cry, so twelve
   figures' run vox, compressed 2x in the run-up, still came in a burst above 1x's (13.4: melee burst 10.7 / 11.3 against
   off's 8.0 / 8.3); replaced 18:14 by the per-unit key, which is the design's "of one unit" (section 4). The per-unit
   key alone let one figure's two crossings both be sent when other figures' crossings filled the credit between them
   (melee case 1, the defending warriors' `FOOT_ALWAYS_DIRT` in 1600, two frames apart: doubled 1.33 against off's 0);
   the figure's turn was added 18:25.)*
3. **Loops are not thinned.** A loop (the weapon-against-weapon beds `BAT_AMB_*`, the vox beds `BATTLE_AMB_VOX_*`, the
   runs) is started once and renewed (unchanged); with 1. its heartbeat follows the clip in real time; it is owned by
   the fight (`loopsByFight`) and the shell stops it at the fight's OwnerEnd (R7). **The battle bed ends with the fight**
   by the rules before 0798; 0798 only keeps a bed from outliving its clip inside the fight.
4. **What is not thinned or changed:** the figure-less sounds of the effect routes (a city's strike sound through
   `startSound`: one per hit, the core's hits; route S plays none for a city's own shot, `unit-combat-server.md` 18.37);
   Effect triggers (their lateness and durations stay in clip seconds at a rate: effects are not this ticket's; a
   follow-up named in 13.6); the tier gate (4737) runs first, unchanged.

At rate 1 nothing in 13.2 acts (the expressions are those before 0798): the key off, the fights at 1x and every unit
not in a quick fight are byte-equal to main (13.4). `--quick-sounds-off` in trigger_scene turns the rule off for a V2 run
(V2raw: the emitter before 0798 under the rate).

**Why one-shots are never cut.** The shell lets a one-shot ring out at its owner's end (`unit-combat-server.md` 10.2:
no stop is sent for a one-shot; the 30 s guard only for a looping script sent as a one-shot), so a shorter fight cuts no
cry mid-word; what could cut one is a SoundStop naming a one-shot's handle, which the emitter never writes (13.4 counts
them). Thinning drops a whole sound, never part of one.

### 13.3 Unit tests `[T]`

`server/tests/effects/test_trigger_emitter.cpp` `testQuickSounds0798`: a trigger every frame at 3x sent at frames 1, 4,
7 of 9 (rated 9, thinned 6); twelve figures' death impacts in one 3x frame: figures 0, 3, 6, 9 sent, the same a frame
later (8 of 24, thinned 16), another script its own credit, the other unit its own; a figure's turn (its own crossings
0.01-0.04 s after its sent one thinned with the credit held, the next figure's sent); rates 1, 0.5, 0, -2 and NaN and
`quickSounds = false` thin nothing; a sound at
1x between rated ones spends the credit (3x sent, thinned, 1x sent, 3x thinned, thinned, sent); credits fresh in the
unit's next fight; lateness in real seconds (0.06 clip s into a 3x frame = 0.02 real s; the late drop at 0.1 real s);
a loop's 0.45 clip-s duration at 3x ends it at frame 8 (frame 17 read in clip seconds), loops never thinned; a rated bed
renewed every frame is one start, ended by the fight's OwnerEnd with no SoundStop. Run 2026-11-27 18:25-18:31 (the final
rule, d051f21ff's sources): `run_trigger_emitter_test.py --asan` (`server/evidence/0798/allb0798.sh t`): 4721 passed, 0 failed, the injected
failure caught; under MSVC ASan the canary caught and the tests exit 0 (0 reports); `run_units_fights_test.py` OK.

### 13.4 Offline results `[O]`

**The sound pairs** (`server/evidence/0798/sounds_0798.py` through `allb0798.sh q`, in `chain0798.sh 589d501e08e8 m2`;
trigger_scene of this branch after main 589d501e0's merge (with 5069's walk home to the nearest places), the pure_vp
install copy, 0327's database copy, `--effects --geometry`, seeds 1-3, the ten pairs of 0796's driver (case 0 the
video's pair), arms off (route S at 1x), V2 (with 0798's rule) and V2raw (V2 with `--quick-sounds-off`: the emitter
before 0798 under the rate); run 2026-11-27 19:23-19:27 (workstation loaded by other teams' builds: lengths in frames of
1/30 s, no timing claim); log `F:/c5-64bit-work/0798/m2/allb-q/logs/sounds.log`: **sounds_0798: 90 runs, PASS**).
One-shots in the fight, their density, the burst (the most one-shots of one unit and script in 0.30 s), doubled (one
figure's same one-shot again within 0.10 s), means over seeds:

| Kind, case | real length off / V2 | one-shots off / V2 / V2raw | per s off / V2 / V2raw | burst off / V2 / V2raw | doubled off / V2 / V2raw |
|---|---|---|---|---|---|
| melee c0 (Swordsman on Swordsman) | 3.27 / 1.60 | 66.3 / 38.7 / 67.7 | 20.3 / 24.2 / 42.3 | 8.0 / 8.0 / 13.33 | 0 / 0 / 2.0 |
| melee c1 (Warrior on Warrior) | 3.83 / 2.03 | 94.7 / 58.0 / 96.7 | 24.7 / 28.5 / 47.5 | 8.33 / 8.67 / 12.0 | 0 / 0 / 4.0 |
| mounted c0 (Horseman on Spearman, a charge) | 4.80 / 2.03 | 147.7 / 82.0 / 148.7 | 30.8 / 40.3 / 73.1 | 7.0 / 6.67 / 10.0 | 1.33 / 0.67 / 2.67 |
| mounted c1 (Knight on Pikeman, a charge) | 5.50 / 2.29 | 136.7 / 72.7 / 135.3 | 24.9 / 31.8 / 59.2 | 7.67 / 6.67 / 10.0 | 2.0 / 1.0 / 3.0 |
| ranged c0 (Archer on Warrior) | 3.30 / 2.30 | 12.7 / 9.0 / 13.0 | 3.8 / 3.9 / 5.7 | 4.0 / 3.0 / 4.0 | 0 / 0 / 0 |
| ranged c1 (Cannon on Musketman) | 3.13 / 1.57 | 38.3 / 24.3 / 38.0 | 12.2 / 15.5 / 24.3 | 6.0 / 3.0 / 6.0 | 0 / 0 / 0 |
| city c0 (Swordsman on a city) | 2.42 / 1.97 | 6.0 / 5.3 / 5.3 | 2.5 / 2.7 / 2.7 | 2 / 2 / 2 | 0 / 0 / 0 |
| city c1 (GWI on a city) | 2.70 / 1.69 | 11.0 / 9.0 / 11.0 | 4.1 / 5.3 / 6.5 | 3 / 3 / 3 | 0 / 0 / 0 |
| reforming melee c0 (GWI on MG) | 4.43 / 2.51 | 56.3 / 34.3 / 56.7 | 12.7 / 13.7 / 22.6 | 8.0 / 3.67 / 9.67 | 0 / 0 / 0.67 |
| reforming melee c1 (Infantry on MG) | 4.43 / 2.49 | 56.0 / 33.3 / 55.3 | 12.6 / 13.4 / 22.2 | 7.0 / 4.0 / 9.0 | 0 / 0 / 0.33 |

*(The same run on main 0e4c59496's code before 5069, 18:31-18:42, `F:/c5-64bit-work/0798/allbq3` and `allbq4`, gave the
same picture with lengths 0-0.25 s longer in melee c0, mounted and reforming; replaced here by the run on the merged main.)*

In every one of the 90 runs: trigger_scene OK (R1-R8), **cut 0** (no SoundStop names a one-shot), **afterEnd 0** (no
record of a fight after its OwnerEnd), every loop owned by its fight (loopsUnowned 0), **no bed past the OwnerEnd**.
Reading `[O for the numbers, I for the reading]`:
- **V2raw is the machine gun:** the one-shots of the whole fight sent in half its length or less (melee 42-48 per second
  against 20-25 at 1x, mounted 59-73 against 25-31), bursts of 9-13 of one unit's run vox in 0.3 s against 7-8, and a
  figure's same sound twice within 0.1 s 2-4 times a fight.
- **V2 holds the 1x density where the fight is at 3x or 2x:** bursts at or below off's in nine of ten cases; melee c1
  8.67 against 8.33 is one run-charge cry in one seed's window (seeds 9 / 9 / 8 against 8 / 8 / 9: the worst seed is
  equal), doubled at or below off's in all ten. The per-second density stays above 1x's by 5-30 %: the first strike's
  sounds are kept at 1x (D270) in a fight that is half as long, and the city and ranged fights are mostly their 1x part.
- **The battle bed:** at 1x route S's beds end 0.4-2.4 s before the OwnerEnd (the clip that renews them ends, then the
  heartbeat); at V2 0.0-0.77 s before it; V2raw kept them to the OwnerEnd in every melee run (bedLast 0.0: the clip-second
  keep-alive, 13.1). In no arm does a bed pass the OwnerEnd, where the shell stops it (R7).
- The city cases change least (c0: V2 = V2raw): most of their sounds fall in the 1x part (11.1: the run-up's end to the
  first landing plus 0.35 s), and a city target has no figures to sound back.

**Key-off identity** (`allb0798.sh m`, 2026-11-27 19:22-19:34, after 5069 landed, lead-0042 #19758): a fresh reference
of main 589d501e0 (its server and test sources, archived as the runbook says, over this branch's render library, whose
only change is `controller.h`'s unused inline getter) against this branch merged with that main, each runner's every
output file compared byte for byte: `run_charge_scenes` 51/51 both, 75 files 0 differ; `run_walk_home_scenes` 5/5, 10
files 0 differ; `run_type2_scenes` 8/8, 16 files 0 differ; `run_phase_scenes` 4/4, 4 files 0 differ;
`run_trigger_scenes --effects --geometry` 19/19, 19 files 0 differ. So with no rate (the key off, and every fight at
1x) the trigger stream is main's. (The same five against main 0e4c59496, 18:48-19:06, before 5069: the same counts, 0
differ.)

**The rule off under the rate** (`server/evidence/0798/v2raw_vs_main.sh`, in the chain 19:27-19:28; before 5069 the same,
19:05-19:08): main's trigger_scene at `--quick-v2` (0796) on the ten pairs x three seeds against this branch's V2raw
(`--quick-v2 --quick-sounds-off`): 30 triggers.log compared, 0 differ. So V2raw is exactly the stream main writes at V2, and every difference between V2 and V2raw in the
table above is 0798's rule.

**Builders** (`tools/exebuild/compiled_by.py` for the changed files; `allb0798.sh 2 / x / s` in the chain, 19:28-20:04, on
the merged main, every step rc 0): units tests 108/108, unit extras 14/14, unitfeed 24 passed, effect routes, walk
effects, extras, render ctest 110/110 (0 skipped); links of farm fields, unit shadow, forest, fow, overlay scene, scene
shadow, ice, water, derived, scene bundle tests, sceneshot `--smoke`, render tests; the server release build on the VP
5.5 pins (runbook 1.2, no LTO link) OK in 146 s. The emitter tests under MSVC ASan: 0 reports (13.3). trigger_scene
itself was not built under ASan (runbook TRAP: C4456 on main needs `CL=-wd4456`); its emitter code is the unit test's.

### 13.5 Live pairs against stock

Not run for 0798 (MC-B #19790, 2026-11-27 18:1x: beta 5's re-take held the workstation's game places; folded into 0799,
T4, which plays the same fights live). What 0799 should measure for the sounds: per fight, route S at V2 against stock
(and against route S off) on an instance with the effects slider raised (`unit-combat-server.md` 10.7-10.8: the test
instances' slider 0 refuses every one-shot), the Miles import-slot log (`../02-exe-internals/exe-audio.md` 5) and the
sound executor's counters (`proxy_sound_exec`: played, refused, droppedStale, the one-shots' natural ends after the fight's
OwnerEnd); checks: no one-shot stopped by the executor before its natural end, the bed loops stopped at the OwnerEnd,
the one-shots per second of one unit and script at V2 not above route S off, no stale drops at 3x. Kinds: melee, ranged,
a city, a charge (the ticket's four).

### 13.6 Not verified (T3)

- **No live run** (13.5): the EXE's audio was not heard or logged at V2; the shell's executor was not run on a rated
  stream (its rules read records, not rates, so nothing in it changes `[I]`). *(2026-11-27, 0799, 14.3: the executor ran
  on a live rated stream: stale 0, after end 0, watchdog 0, starts 394 against 652 at 1x; still not heard: the test
  instance's slider 0 refused the one-shots.)*
- No server.exe fight at V2 with the rule: the server's path (`AnimTriggerTap::frame` -> `triggersOf(controller, ...)`)
  is the same code trigger_scene runs; the server build links (13.4).
- Effect triggers keep clip seconds at a rate (their lateness is understated and a lasting effect's duration lasts its
  clip-second length in real time, up to 3x too long against its clip): not sounds, not changed here; a follow-up for
  epic 0042 / 0799 to see live (a lasting Effect trigger in a 3x phase; none counted offline, `startedLate` and
  `effectsEnded` are not split by rate).
- Unit projectiles released in the 3x phase (11.5): still none measured; their sounds are hit sounds of the core, not
  clip triggers.
- Several volleys, air fights, ship fights at V2: not among the ten pairs.
- The burst measure (one unit and script in 0.30 s) is a proxy for "machine-gunned" by ear; the EXE's own play rules
  (`../02-exe-internals/exe-audio.md` 12: rule 9's count of 10 per script, the voices) may refuse some of route S's
  starts live at either rate.

## 14. T4 as run (ticket 0799, D270): the key live against stock

Written 2026-11-27 from 22:15 EST by impl-0799 (account B), branch `task-0799-quick-combat-acceptance` from main
d519d423a. `[L]` seen in this ticket's own live runs (laptop), `[C]` read in this repository's code or logs by this
ticket, `[I]` inferred. No EXE address, nothing from the EXE or the game's files.

### 14.1 How it was run `[L]`

- **Builds** (main d519d423a = 0796 + 0797 + 0798 merged): server.exe and the proxy by runbook 1.2 on the VP 5.5 pins
  (`keep/pins-5.5`, x64 DLL a2627c8ac), the composite by 1.5; SHA-256 server c18ac39d..., x64 DLL 2019c9d3..., proxy
  5e071479..., shell_composite.dll f1e22966... (`C:/c5-64bit-work/0799/ship/SHA256.txt`).
- **Where:** the laptop's VP 5.5 copy `tb1-55` (its Steam EXE: build 4390913 with CEG by the proxy's own line), headed
  testbed jobs (D63: nothing hidden there), a copy `TBCAP-REL55-TINY_0008` of the 5.5 save `REL55-TINY_0008` (Tiny,
  turn 8), Quick Combat sent off and read back, Quick Movement off, minor civs met in memory, `--uncapped`. Every
  displayed frame by dupcap (30 fps, the laptop's cap), the Lua listener's `os.clock()` stamps (RunCombatSim,
  EndCombatSim, SetDamage, CitySetDamage, Destroyed(InCombat), the turn events). The same save, cases and order in
  every arm, so the DLL rolls the same dice: every unit's damage after every case is the same in all three arms.
- **Arms** (one job each, 2026-11-27): **stock** = the instance as it is (no proxy, no server; job
  `20261127-214605-5dca`); **q1** = the product path (capture_job's product arm: proxy, server, composite) with
  VP64Options.ini `[Renderer]` the reporter's set (ServerRenderer, ServerUnits, ServerCities, ServerLandmarks,
  ServerFarmFields, ServerCombat = 1; ServerArc, ServerPath = 0) and `[Extras] EnableVisualAdditions = 1,
  QuickCombatAnimations = 1` (job `20261127-213443-2d60`); **q0** = the same with `QuickCombatAnimations = 0`, route S at
  1x (job `20261127-215712-80b7`). Each job stopped by the harness and restored by SHA-256, provision verify rc 0.
- **Cases** (`server/evidence/0799/fights_0799.py`, on 0785's fight capture): melee (Swordsman on a barbarian
  Swordsman), ranged (Archer on a barbarian Warrior, two plots), mounted (a Horseman's charge on a barbarian Spearman),
  city (Swordsman on Enns, a city state at war, kept from capture), kill (Swordsman on a barbarian Swordsman at 90
  damage), twice (two Swordsmen ordered one right after the other on ONE barbarian Swordsman: the second fight waits
  for the first), gunmelee (Great War Infantry on a barbarian Machine Gun, the reforming melee), ai (an AI turn the
  human watches: two barbarian Swordsmen beside two damaged human units, the turn ended through the harness after
  dupcap's READY, 16 s recorded, then the player's next turn).
- **Read by** `server/evidence/0799/an0799.py table` (per fight Run -> End, the damage and death events against their
  fight's End, the logs, and `hold_clock`: each hold's take and drop in vpproxy.log against RunCombatSim /
  EndCombatSim on one clock); its JSON `F:/c5-64bit-work/0799/lap/table-0799.json`.

### 14.2 Fight lengths `[L]`

Seconds. Run -> End = RunCombatSim to EndCombatSim in Lua (the fight as the EXE sees it); order -> End = the attack
order's Lua call to the case's last EndCombatSim; q1 / stock of order -> End.

| Case | Run -> End stock / q0 (route S 1x) / q1 (V2) | order -> End stock / q0 / q1 | q1 / stock |
|---|---|---|---|
| melee | 4.04 / 3.81 / 1.87 | 4.10 / 3.87 / 2.53 | 0.62 |
| ranged | 4.67 / 4.63 / 2.80 | 4.76 / 4.72 / 2.86 | 0.60 |
| mounted (charge) | 6.10 / 5.65 / 2.51 | 6.17 / 5.71 / 2.60 | 0.42 |
| city | 2.73 / 3.10 / 2.45 | 2.79 / 3.18 / 2.53 | 0.91 |
| kill | 4.82 / 3.81 / 1.97 | 4.90 / 3.87 / 2.00 | 0.41 |
| twice (two fights) | 4.66 + 4.90 / 3.62 + 4.03 / 1.97 + 2.13 | 9.66 / 7.74 / 4.21 | 0.44 |
| gunmelee (reforming) | 6.40 / 5.20 / 3.05 | 6.48 / 5.26 / 3.10 | 0.48 |
| ai: the fight in the AI turn | 7.11 / 2.77 / 1.77 | the AI turn (TurnEnd -> TurnStart) 13.89 / 9.19 / 8.03 | 0.58 (turn) |

The first q1 run (job `20261127-204717-c73e`, 14.5) gave the same seven fights within 0.3 s (melee 1.77, ranged 2.83,
mounted 2.23, city 2.40, kill 2.03, twice 1.96 + 2.11, gunmelee 3.14) and the same damage. The live V2 fights are 0.41-0.62
of stock's but the city attack (0.91: most of a city fight is its 1x part, 11.4). Against the offline lengths of 11.4
(melee 1.60, mounted 2.08, city 1.97, ranged 2.30, reforming 2.53) live is 0.3-0.5 s longer `[I]`: live, the server
starts a fight 0.2-0.5 s after the take (vpproxy.log `the server started it N ms after the take`). Against the owner's
video panels (section 8, V2: melee 2.07, ranged 1.82, mounted 2.90, city 2.08, reforming 2.24): live melee -10 %, mounted
-13 %, ranged +54 %, city +18 %, reforming +36 % (11.4's reasons hold: stock's long line-up in ranged and reforming
fights is not route S's).

### 14.3 The T4 checks `[L]`

| Check | Result (q1; q0 the same where not said) |
|---|---|
| the key in effect | server.log / render.log: `render host: quick combat V2: QuickCombatAnimations: in effect (QuickCombatAnimations = 1 from the file; EnableVisualAdditions = 1 from the file)` and `units: quick combat (0796): V2`; q0: `render host: quick combat off: QuickCombatAnimations: off: QuickCombatAnimations = 0 (from the file)` |
| EndCombatSim after the server's end | every hold dropped by **OwnerEnd** (q1 9 of 9, q0 9 of 9, the watchdog 0). On one clock (an0799 `hold_clock`: vpproxy.log's stamps = Lua `os.clock()` - 62.086 s; the take and RunCombatSim in one frame for every fight but the second of `twice`) each EndCombatSim comes -0.002 to +0.004 s from its drop, i.e. in the drop's frame, which follows the server's OwnerEnd |
| damage events after the end | every SetDamage / CitySetDamage / Destroyed of a fight's units after its EndCombatSim (+0.035 s, the next frame) in all eight cases and three arms (q1: 0 before, 18 after; the kill's Destroyed included) |
| no hold to the watchdog | 0 watchdog drops; the sound executor's watchdog 0 |
| no fight at the limit | no `ran to its limit`, no `refused by the choreography` in server.log or render.log; the longest V2 fight 3.05 s |
| flags back | hidden from the fight's start and shown again with the damage number in the frames after EndCombatSim (melee: hidden 1.0-2.5 s, back at 2.75 s, End 2.53 s; twice: back by 4.5 s, the second End 4.21 s), as in stock `[L, by eye on contact sheets]` |
| two fights in a row on one unit | the second hold is taken at the second order (Run - take +2.0 s in q1, +3.6 s in q0): the EXE's queue holds the second RunCombatSim behind the first fight's End (Run2 2.077 s, End1 2.042 s) and the server plays it after the first (drop 4.13 s after its take); the first fight's damage number shows while the second plays |
| the turn ends | `ai`: the end of the turn forced, ActivePlayerTurnEnd 0.63 s, the fight in the AI turn 1.77 s, ActivePlayerTurnStart 8.66 s, `wait_turn` code 0 (stock's AI turn 13.89 s, q0's 9.19 s) |
| sounds (counters only) | the shell's sound executor over the whole run: sound starts 394 (q0 652: the same fights at 1x), stale 0, after end 0, watchdog 0, stopped by owner end 26 and by stop record 17; refused 351 of 394 (q0 608 of 652): the test instance's effects slider is 0 and refuses one-shots (`unit-combat-server.md` 10.7-10.8); trigger stream `units trigger 1s` ss 394 / 652, es 176 / 176. Not heard and not logged through Miles (13.5's full check needs the slider raised) |

LOUD lines: one in each product arm, `render: LOUD: models: the scene pass's store drew 26 (q0 27) instance(s) the drawn
tap should have held at a still camera` (the model tap's R3 check at load, 74 s; not combat).

### 14.4 Seen on the way `[L]`

- **Every unit vanishes for about 0.3 s at two back-to-back orders (route S: q0 and q1, not stock).** In `twice`, right
  after the two orders (UI.SelectUnit of the first attacker, its mission, UI.SelectUnit of the second, its mission, in
  one Lua call) every unit in the crop is gone at about 0.2 s and fades back in by 0.5 s (contact sheets every 0.1 s;
  Visual Checks vc-20261127-221519-laptop-a468 (q0) and vc-20261127-221520-laptop-65b1 (q1), with the same case of the
  stock job as reference, where every unit stays). The same at 1x, so it is route S's (epic 0042), not the quick rate's;
  no single-order case shows it. Cause not known `[I]`: the second selection while the first fight is held. Reported to
  lead-0042 on thread 0042; a bug for the MC to number.
- **The first q1 fight starts 0.6 s after the order** (melee, both q1 runs: RunCombatSim 0.66 and 0.67 s after the
  order, against 0.06 s in stock and q0; every later fight 0.03-0.09 s). The take is in RunCombatSim's frame (+0.066 s),
  so the delay is before the DLL's combat call, not in the hold or the server `[C: hold_clock]`; nothing of the quick
  rate acts before a fight's record (11.1) `[C]`. Not explained; one case per arm `[I]`.
- **The AI turn's fight is off the crop:** the game's camera moves to the fight with the human's unit during the AI
  turn (all arms), so the `ai` recording shows the camera move and the result (-44, +4 XP), not the fight.
- After each fight the game's unit cycle selects the next unit and the camera pans to it (all arms, stock too).

### 14.5 Incidents `[L]`

- **A first-contact leader screen silenced the Lua channel** (job `20261127-204717-c73e`, the first q1 run, 2026-11-27
  21:0x): the seven fight cases recorded, then the `ai` case's set-up revealed plots (radius 3 around its pairs) where
  the Netherlands' units were; the meeting opened William's greeting, the InGame channel went silent, the harness's end
  of turn refused (`not_in_game`) and its stop refused after 300 s (rc 6: the game left running, nothing restored).
  0785's pattern (section 8). With MC-B's word (#20063): a read-only grab job (`unstick_0799.py --mode grab`, job
  `20261127-212441-de6a`: the greeting on screen, no box, the game using CPU), then `--mode unstick` (job
  `20261127-213004-28f4`): one Escape, the channel answered, the harness stop, the stuck product prep undone by
  `product_path.restore` over the stuck job's own `work/cap` (vpproxy.ini back to its recorded hash, set-proxy
  --original, front end, std-backup by hash with every entry equal, the save copy removed, provision verify rc 0).
  capture_job's own `--repair` is the stock arm's and would have left the proxy layout in place.
  **Fix** in `fights_0799.py`: reveal radius 1 only, and after each set-up, before the end of turn and after each
  recording a silent channel gets Escape (at most 3, logged in the case's `unsilence`); no key was needed in the reruns.
  Rule for fight drivers (adds to section 8's): reveal only what the camera needs; a set-up that reveals plots can meet
  a major civ.
- **A stray submit:** the series script (`lap0799.sh arms`, three arms chained) submitted the stock job 1 s after the
  failed q1 job ended, before the script was stopped; that job only backed up the standard files, refused at `TBCAP-...
  exists already` and changed nothing (its stop refused on the silent channel). After it each job was submitted by hand
  once the previous one had ended and been checked (MC-B #20068).

### 14.6 The owner's MP4 `[L]`

`Desktop/c5-64bit-patch-deliverables/quick-combat-0799/0799-quick-combat-live.mp4` (never in git, COMMON 27): three
panels side by side, STOCK / PATCH QuickCombatAnimations = 1 / PATCH QuickCombatAnimations = 0, the eight cases one after
another (each from 0.6 s before the order to 1.5 s after the longest arm's last EndCombatSim; the AI case from the end
of the turn), the recorded frames at 30 fps, each panel saying "fight over: EndCombatSim t" once its fight has ended;
1920 x 712, H.264, 2065 frames (68.8 s), 342 MB, SHA-256 581b97ce...; `video_0799.json` beside it. Captioned DIAGNOSTIC
(D112): a laptop test instance (VP 5.5, no Vibrant Textures, D94), the reporter's option set, not the installer-laid
release; no sound. Made by `python -X utf8 server/evidence/0799/an0799.py video --arm "STOCK (no patch)"=<stock job>
--arm "PATCH, QuickCombatAnimations = 1"=<q1 job> --arm "PATCH, QuickCombatAnimations = 0"=<q0 job> --out <mp4>` (plain
python: OpenCV).

### 14.7 Not verified (T4)

- **The owner's eye check** of the MP4 (the ticket's last step).
- ACCEPTANCE pictures per D112 (the full shipped system, installer-laid, the release's options file): none; every
  picture here is DIAGNOSTIC.
- The sound by ear or through the Miles logger (13.5): the slider was 0, so only the executor's counters are read.
- One run per arm (q1 twice): no spread of lengths; the laptop's 30 fps cap is not a player's frame rate.
- VP 5.4.8, EXE build 26577625, the workstation; air, naval, nuke and several volleys at V2.
- 12.5's case (route S refused at start for another reason with the key on).
