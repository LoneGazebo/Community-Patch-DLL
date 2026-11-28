# Idea 0595, stage 1: 62 majors on the x64 DLL headless, and the content for 100 (stage C0, the part that needs no EXE)

Written 2026-11-26/27 by impl-0595 (account A, from the queue) for the MC. Ticket `tracker/issues/0595-idea-more-civilisations.md`
(D208, D275). Base: the Architect's note `architect-2026-11-19-massive-maps-and-civs.md` (sections 3 and 6, stage C0) and
`research/03-dll-engine-boundary/player-limits.md` (epic 0334). Marks: `[C]` read in the named source by this ticket, `[L]`
a run of this ticket's, `[I]` inferred. Nothing of the product was changed. Workstation runs beside other teams' jobs:
every time here is an indication, not a result (COMMON 23, D106).

## 0. Short answers

| Question (C0, the Architect's note section 6) | Answer | Where |
|---|---|---|
| Does a 62-major x64 build of the 5.5 pin play headless? | **Not as built: three walls before or in play**, none in the EXE: (1) a closed major slot with no free civilisation crashes `CvGame::InitPlayers` at map generation; VP 5.5 has 43 civilisations, so the 62 build cannot start any new game on VP's own content; (2) VP's start-plot Lua gives regional luxuries to at most 48 regions (= majors); (3) in play, the religions vector outgrows its reserve of 63 entries (61 pantheons + religions) and every city's cached religion pointer dangles: a crash after turn 107. Each root-caused [C, L] | 3, 5 |
| ... past the walls (19 stand-in civilisations, one Lua constant, a scratch DLL with a doubled reserve: measurement only) | **yes**: 61 AI majors + 1 city state played 200 turns clean on 180 x 112 | 2.2 |
| Seconds per turn against the 43 game (42 + 20, the same map and inputs, side by side) | **about 1.5 times** over 200 turns (1.3 to 2.1 by window and pair); 8.3 s against 5.7 s mean, 16.5 s against 11.6 s at turns 151-200 on a busy workstation | 2 |
| Memory | **10-20 MB more** (about 1 MB per major): 453 MB against 435 MB at turn 199; the save body 75 MB against 71 MB at turn 200 | 2 |
| Does content for 100 exist? | VP 5.5 has 43 civilisations. Community lists name 48-58 VP-compatible custom civilisations (last edited 2017-2020, overlapping, none checked on VP 5.5): 100 is at the edge on paper, unproven. The DLL can seat repeated civilisations and keeps colours distinct to 67 majors, so the stages need not wait for content | 4 |
| Next stages | C1 is no longer "a build value": it needs the three fixes (U1, small, upstream-fit) and a luxury override in the variant's mod; C2 meets the same walls at 100 majors; C0b (content) waits for the owner's word on third-party mods; C3 as drafted | 6, 7 |

## 1. What was run

- **Builds** (COMMON 18; main's x64 pin, `deps/dll.lock` x64-vp55 a2627c8ac, VP 5.5, source the shared read-only copy
  `C:/c5-64bit-work/keep/pins-5.5/src-x64-a2627c8ac`):
  - **m62**: `tools/x64-dll/build_all.py --config release --offline --major-civs 62 --unvalidated-major-civs --jobs 8`
    (`/DMOD_GLOBAL_MAX_MAJOR_CIVS=62` on the DLL step only; the pin's marker defines from build.py's marker headers as for
    every build of the pin), then `server/build_server.py --deps <it> --config release --no-proxy` (server.exe has no
    define, MC decision G1): `F:/c5-64bit-work/0595/deps-m62`, layout `F:/c5-64bit-work/0595/layout-m62/bin`
    (`evidence/0595/build_m62.sh`; 2026-11-26 23:40-2026-11-27 00:10, build_all 1,368 s of which the DLL 783 s, link peak
    9.6 GB; smoke "Supporting 62 major civilizations", version "Release-5.5-28-ga2627c8ac1+m62 Copy"; narrowing 799 sites,
    0 new): DLL sha256 81ac53ef... (16,596,480 B), server.exe fb763344....
  - **m62r** (measurement only, to play past section 5's crash): the same pin with two local commits on a scratch branch
    `m62r-0595` of a `git clone --shared` of the local fork clone (`C:/c5-64bit-work/0595/fork`, never pushed): the
    header's commented `MOD_GLOBAL_MAX_MAJOR_CIVS (62)` line made live, and `m_CurrentReligions.reserve(MAX_CIV_PLAYERS * 2)`
    in `CvGameReligions::Init`; built by `perf/speedkit/build_as_pin.py ... --major-civs 62 --unvalidated-major-civs` with
    the pin's three marker defines in `CL` (`evidence/0595/scratch_m62r.sh`, `build_m62r.sh`; 8 min), DLL sha256
    5ba8098d...; layout `F:/c5-64bit-work/0595/layout-m62r/bin` (m62's with that DLL). Not a fix proposal: U1 makes it.
  - **m43**: the 43 take's candidate layout of the same pin, `deps/dll.lock` `release-43` =
    `F:/c5-64bit-work/0765/take43/layout/x64-a2627c8a-m43-p00ba21d` (DLL `48C508F6...`, release, the same configuration as
    m62; read only).
- **Game data**: the release descriptor Release-5.5 (`C5_RELEASE=Release-5.5`): game folder
  `F:/c5-64bit-work/0764/take/testdata/game/Sid Meier's Civilization V`, database
  `C:/c5-64bit-work/keep/release-5.5-db/Civ5DebugDatabase.db` (run_server.py copies it per run).
- **Map**: ticket 0594's 180 x 112 Tectonic (`tools/stressmap/tectonic_stress.py --factor 1.20`, 20,160 plots, about two
  times Huge, the largest map the stock EXE loads; the copy `F:/c5-64bit-work/0595/maps/Tectonic Stress 1.20.lua`,
  sha256 aff35324..., the same bytes as 0594's; a third-party script, never committed, D83).
- **Game** (one spec, `evidence/0595/c0_run.py`, a copy of 0594's `m0_run.py` with the counts as options): `WORLDSIZE_HUGE`,
  Standard speed, Prince, Ancient era, 9073's map options with start placement 16=2, seeds map 9071 / sync 9072, max turns
  3000, AI logging off (`--dll-log-flags 0`). Every major is an AI; the DLL's autoplay puts the observer in the last major
  slot (`OBSERVER_TEAM` = M - 1), so the 62 build seats at most 61 AI majors.

- **Two measurement-only inputs** (section 3 says why a 61-AI-major game cannot start without them on VP 5.5;
  `evidence/0595/make_c0_inputs.py`, outputs in `F:/c5-64bit-work/0595/inputs/`, not committed):
  - **db62**: the release database plus 19 stand-in civilisations, `CIVILIZATION_C0595_00` to `_18`, each a copy of one of
    the first 19 playable civilisations by ID (America ... Mongolia) with its rows of the 17 `Civilization_*` child tables
    (leaders, city names, free units, unit and building overrides, start biases ...; not the unique improvements, whose
    table names the civilisation as an owner): 62 playable civilisations, sha256 12d25572....
  - **lux4**: the map copy with one line after `AssignStartingPlots.Create()`: `MAX_REGIONS_PER_LUXURY = 4` (VP: 3),
    sha256 f7b0422b.... The constant is read only on the fallback and emergency paths of `AssignLuxuryToRegion`.

  | arm | layout | majors (AI) | city states | inputs | slots in use with the observer and the barbarian |
  |---|---|---|---|---|---|
  | **A62** | m62 | 61 | 1 | db62, lux4 | 64 of 64 |
  | **A43s** | m43 (the 43 game) | 42 | 20 | db62, lux4 | 64 of 64 |
  | A43 | m43 | 42 | 20 | the release database, the plain map | 64 of 64 |
  | **A62r** | m62r | 61 | 1 | db62, lux4, the religion probe | 64 of 64 |
  | **A43s2** | m43 | 42 | 20 | db62, lux4, the religion probe | 64 of 64 |

  A62 and A43s (2026-11-27 00:22) and A62r and A43s2 (00:53) are pairs run side by side; in each pair the arms differ only
  in the build and the counts. A43 is the 43 game on the plain inputs, for what the two inputs change by themselves.
  The religion probe (`evidence/0595/probe_religions.lua`, section 5) prints the pantheon and religion counts each turn.

- **Measured** per run: run_server.py's run folder (server.log, turn-times.tsv, server-report.txt, final-summary.txt), a
  save right after the new game (`C0-T000`) and at the end (`C0-END`), the server's memory every 5 s (psutil: private
  commit and working set with their peaks, `<name>.mem.csv`). Runs in `F:/c5-64bit-work/0595/runs/`.
- Commands: section 8.

## 2. Results: 61 majors against the 43 game [L]

### 2.1 Turns 1-107, the part of the 62 game the pin's code plays (2026-11-27 00:22-00:46 EST, A62 and A43s side by side)

A62 crashed after turn 107 (section 5); A43s, started the same minute on the same inputs, ran beside it, so the two
saw the same machine. `evidence/0595/compare.py ... A62 A43s A43 --upto 107`:

| turns | A62 (61 + 1), mean s/turn | A43s (42 + 20) | A62 / A43s | A43 (42 + 20, plain inputs, alone, during the m62 link) |
|---|---|---|---|---|
| 1-25 | 1.56 | 1.23 | 1.27 | 2.30 |
| 26-50 | 3.74 | 2.24 | 1.67 | 3.39 |
| 51-75 | 5.11 | 3.12 | 1.64 | 3.40 |
| 76-100 | 6.92 | 3.64 | 1.90 | 4.93 |
| 101-107 | 8.81 | 4.27 | 2.06 | 6.81 |
| 1-107, sum | 495 s | 286 s | 1.73 | 398 s |

| | A62 | A43s | A43 |
|---|---|---|---|
| server private commit after turn 1 / 50 / 100 / 107 (MB) | 354 / 371 / 393 / 403 | 347 / 364 / 376 / 391 | 345 / 364 / 382 / 383 |
| turn-0 save: body / `.Civ5Save` | 39.6 MB / 0.56 MB | 37.7 MB / 0.57 MB | 37.7 MB / 0.57 MB |
| major slots seated / distinct civilisations | 61 / 61 (19 of them stand-ins) | 42 / 42 | 42 / 42 |

- **In this pair the gap widens to turn 107**: 1.27 times early, 2.06 times at turns 101-107, for 1.45 times the majors
  (61 / 42); (61/42)^2 = 2.1 is the pairwise diplomacy term of `player-limits.md` 2.2. The second pair (2.2) does not
  keep widening: 1.43-1.49 over turns 101-200 [L for the ratios].
- **Memory is not a matter**: 12-17 MB more for 19 more majors over 107 turns (about 0.7-0.9 MB per major), against
  the 2-3 MB of fixed arrays `player-limits.md` 2.2 estimated for 22 -> 43; the per-major state in play (cities, units,
  AI caches) is the rest [L].
- The two 43 arms differ by 1.1 to 1.9 times in time (A43 ran alone but during the m62 build's LTO link and other
  teams' jobs; A43s beside A62): **times here are pairs run side by side or nothing** (COMMON 23). The two inputs
  left the 43 game's turn-0 save body within 201 bytes of the same size (37.7 MB); the games diverge (other civilisations
  were drawn).

### 2.2 Turns 1-200 on the scratch DLL m62r (2026-11-27 00:53-01:22 EST, A62r and A43s2 side by side)

Both arms ran 200 turns clean ("passed", Lua errors 0, `CvAssert.log` only the two headless-host diplomacy asserts of
every run). A62r is the same game as A62 through turn 107 (the probe's counts are identical line for line) and plays
through section 5's crash turn; A43s2 is the same game as A43s (`final-summary.txt` byte-equal at turn 200: the probe
changes nothing and the host is deterministic). A43s2 ended at 01:15, so A62r's turns from 177 on ran alone.

| turns | A62r (61 + 1), mean s/turn | A43s2 (42 + 20) | A62r / A43s2 |
|---|---|---|---|
| 1-25 | 1.47 | 1.09 | 1.34 |
| 26-50 | 2.83 | 1.88 | 1.51 |
| 51-75 | 5.27 | 3.54 | 1.49 |
| 76-100 | 6.04 | 3.50 | 1.73 |
| 101-150 | 8.84 | 6.12 | 1.44 |
| 151-200 | 16.54 | 11.57 | 1.43 (A62r alone from turn 177: low) |
| 1-200, sum | 1,659 s | 1,135 s | 1.46 |

| | A62r | A43s2 |
|---|---|---|
| server private commit after turn 1 / 50 / 100 / 150 / 199 (MB) | 356 / 370 / 397 / 427 / 453 | 346 / 364 / 382 / 408 / 435 |
| peak private commit (the end save's buffers included) | 465 MB | 567 MB |
| save body turn 0 / turn 200; `.Civ5Save` at turn 200 | 39.6 / 75.0 MB; 5.2 MB | 37.7 / 71.2 MB; 4.7 MB |
| map generation (`init2`) | 19.3 s | 20.7 s |
| at turn 200: majors alive, city states alive, cities, units | 56 of 61, 1 of 1, 234, 1,864 | 39 of 42, 19 of 20, 252, 1,682 |
| pantheons + religions at turn 200 (the vector's entries) | 61 + 9 = 70 | 42 + 8 = 50 |

- **Over 200 turns the 62 game costs about 1.5 times the 43 game's turn time** (1.3 to 1.9 by window across the two
  pairs), for 1.45 times the majors and 19 fewer city states; it does not grow with the square of the majors in these
  200 turns [L for the ratios]. Late turns of both are long on this busy machine (12-17 s at turns 151-200, headless).
- **Memory: 10-20 MB more** for the 62 game at every point (about 1 MB per extra major) [L].
- Both games found **more religions than the world's `MaxActiveReligions`** (Huge 7): 9 and 8; civilisations with an
  always-religion trait add theirs. Section 5's arithmetic uses the 13 religion types as the bound for that reason.
- The two games hold the same number of major cities (233): the map's room, not the major count, bounds the cities by
  turn 200; the 62 game has 19 more majors sharing that room, smaller empires, and more units [L].

## 3. Two walls before turn 0: a 62 build cannot start a new game on VP 5.5's own content [L, C]

Found 2026-11-27 00:10-00:21 EST with one-turn games of the m62 build on the plain inputs (`evidence/0595/bisect_init2.sh`,
runs `A62x-closedslot`, `A62y-obsciv`, `B62-m62`, `B62-m42`, `B62-m20`, `B62-m20cs20`, `B62-m61obs`; the crash read under
cdb by `evidence/0595/dbg_init2.sh`, output `F:/c5-64bit-work/0595/dbg/`).

| seating on the m62 build (plain inputs) | result |
|---|---|
| 61 AI majors + 1 city state (the C0 spec) | crash in map generation, `CvGame::InitPlayers`, at slot 61 |
| the same with slot 61 given a civilisation in server.cfg | the same crash (the host's `setWorldSize` resets slots above the world's default count, below) |
| 42 + 1, 20 + 1, 20 + 20 | the same crash, at the first closed major slot past the 43rd civilisation in use |
| 62 + 1 (every major slot seated, no closed slot) | `InitPlayers` passes; map generation fails in VP's `AssignStartingPlots.lua` (wall 2) |

### 3.1 Wall 1: a closed major slot needs a civilisation no other major uses

`CvGame::InitPlayers` (CvGame.cpp:657-745 at the pin) turns every closed major slot into an observer and, when the slot
has no civilisation, looks for one that no other major slot holds (lines 668-723). When every civilisation is in use it
finds none, the slot keeps `NO_CIVILIZATION`, and line 744 reads `GC.getCivilizationInfo(NO_CIVILIZATION)->
getDefaultPlayerColor()`. In the source that is a NULL dereference; in the release build the range check of
`getCivilizationInfo` is gone and the read is `m_paCivilizationInfo[0xFFFFFFFF]`, an access violation [C, the source; L,
cdb 2026-11-27: `rax=0xffffffff`, `iI` = 43 in the 42 + 1 game and 61 in the 61 + 1 game, `vColorsAlreadyUsed` 43 entries].

So a new game needs **closed major slots <= civilisations not seated**. With VP 5.5's 43 civilisations the 43 build meets
it exactly (42 + the observer: one closed slot, one civilisation left; the 30-major game of `vp55-patch-side.md` 8.5:
13 and 13), and the 62 build can never meet it below 62 seated majors (62 - n closed slots against 43 - n free). VP 5.4.8
had 44 civilisations: one to spare. Not a 62-only fault: the 43 build crashes the same way on any content with fewer than
43 civilisations [I, from the source].

Why setting the slot's civilisation does not help on the headless host: `server/src/srv_main.cpp` `PhasePregame` sets each
slot's civilisation, then calls `setWorldSize`, whose `resetSlots` (CvPreGame.cpp:2067-2147) resets every slot past the
world's default player count (Huge: 12) with `resetPlayer`, civilisation included [C]. What the EXE's front end does with a
closed slot's civilisation (its own random fill 0x50B090 covers slots 0-62, `player-limits.md` 3.1) is not checked: the
crash may not happen on the product path when the EXE fills closed slots [I]; C1 checks it.

### 3.2 Wall 2: VP's start-plot system gives regional luxuries to at most 48 regions

VP's `AssignStartingPlots.lua` (the VP 5.5 modpack, `(2) Vox Populi/Core Files/Overrides/`, read only) allows 16 luxury
types for regions (`MAX_LUXURIES_ASSIGNED_TO_REGION`, line 439) and each in at most 3 regions (`MAX_REGIONS_PER_LUXURY`,
line 440): 48 regions. Every major is a region. The 62 + 1 game failed in map generation with "FAILED to assign a Luxury
type to Region# 17" and `error("Please report to GitHub ...")` from `AssignLuxuryToRegion` (line 5989), after the fallback
and the emergency passes found no type [L, `B62-m62/Logs/Lua.log`; C, the file]. **So no map script that uses VP's
start-plot system can seat more than 48 majors** without that constant raised; the 43 game is below it. A 62- or
100-major variant needs its own value (an override of the file in the variant's mod, or a map script of its own), which
also changes how luxuries are spread (more regions share one type).

### 3.3 What C0 ran instead

The two inputs of section 1 (19 stand-in civilisations, the luxury constant at 4 = 64 regions) are the smallest changes
that get past both walls with no product or DLL change; A43s takes the same inputs so that A62 and A43s differ only in the
build and the counts. With them the 61 + 1 game starts (one-turn check `B62-std`, 2026-11-27 00:22, exit 0, 26.6 s).

## 4. Content: civilisations and colours for more than 43 majors

### 4.1 What the VP 5.5 database holds [C, 2026-11-26]

`C:/c5-64bit-work/keep/release-5.5-db/Civ5DebugDatabase.db` (the Release-5.5 descriptor's database), read only:

| What | Count | Note |
|---|---|---|
| `Civilizations` rows | 45 | 43 `Playable` = 1 and 43 `AIPlayable` = 1; the other two are `CIVILIZATION_MINOR` and `CIVILIZATION_BARBARIAN` |
| `MinorCivilizations` rows | 120 | 60 distinct default colours among them |
| `PlayerColors` rows | 150 | 43 are the playable civilisations' default colours; 107 are not, the first 24 by ID the plain ones (`PLAYERCOLOR_BLACK`, `_BLUE`, `_BROWN`, ... `_LIGHT_PURPLE`) |

**Correction to `player-limits.md` 0 item 6, 1.2 and 6.1 (they say 44 playable, VP 5.4.8):** VP 5.5 has **43** playable
civilisations. The 43 build is still filled by VP's own civilisations (42 AI majors + the observer in an autoplay game;
43 with a human), with none to spare.

### 4.2 What the DLL does with more majors than civilisations [C, the 5.5 pin's source]

- **Seated majors repeat civilisations** (closed major slots do not: section 3.1). VP's `CvPreGame::onGameStarted` (CvPreGame.cpp:2504-2600, "Hack to
  manually override the engine's random selection") gives every major slot without a civilisation a random one not yet
  chosen; when none is left it picks a random one of all AI-playable civilisations again (`urandLimitExclusive(vAICivs.size())`,
  line 2591). So a game with more majors than civilisations seats duplicates (the A62 arm: section 2).
- **A latent index fault in that fallback**: line 2592 indexes `vHumanCivs[uRand]` with a bound taken from `vAICivs.size()`.
  Harmless while both lists have the same length (43 and 43 in VP 5.5); with custom civilisations whose `Playable` and
  `AIPlayable` differ (more AI-playable than playable) it reads past the vector once the unchosen ones run out. An
  upstream-fit one-word fix (`vAICivs[uRand]`), drafted as a step ticket (section 7).
- **Colours stay distinct up to the colour table's size.** `CvGame::init` (CvGame.cpp:657-790) keeps each major's colour
  unless another major already has it; a repeated colour (a duplicate civilisation) gets the first `PlayerColors` row by ID
  that no major uses yet, so the duplicates take `PLAYERCOLOR_BLACK`, `_BLUE`, `_BROWN` and so on. That list is not
  checked against city-state colours or the barbarian's (`PLAYERCOLOR_BARBARIAN` is skipped only as a civilisation's own
  colour, not in the search), so past the 24 plain colours a duplicate can take a city-state's colour. With VP's table,
  43 + 24 = 67 majors get colours no other major and no default city-state colour uses [C]; whether two of them are
  told apart on screen is a design question [I].
- **City names**: a civilisation whose list is used up borrows from another live civilisation, then from any civilisation
  in the database (`CvPlayer::getNewCityName`, CvPlayer.cpp:4706-4800): duplicates share a list but do not run dry [C].
- **The 3D leader scene** stays limited to players 0-21 (`leader-scene-player-limit.md`); VP's Lua shows a static picture
  above 21, which is also what most custom civilisations bring. Not a C0 matter (no EXE here).

### 4.3 Custom civilisations compatible with VP: what exists [I, community lists, read 2026-11-26]

No maintained count exists. Three community sources, none dated after 2020, none naming VP 5.5:

| Source | What it lists | Count | Last edit |
|---|---|---|---|
| "Moded Civs Compatible with Vox Populi" (CivFanatics thread 614816, first post) | custom civilisations tested with VP and its usual companion mods | 58 (57 in its first list, 1 in its second) | 2017-07-01 |
| "Vox Populi Compatible Civilizations Showcase" (thread 574461, first post) | civilisations made or patched for VP | 48 (28 historical, 20 fictional) | 2020-01-04 |
| "Vox Populi Civilizations Compatibility Request Thread" (thread 572429) | requests; a post says about two dozen of JFD's civilisations were rated by their author for the Community Balance Patch | about 24 | - |

The lists overlap (JFD's civilisations are in the first two) and the overlap was not counted. So **on paper** 43 + 48
to 58 = 91 to 101 civilisations, and 100 is at the edge of what the lists show; whether those mods still load on VP 5.5
(written for VP of 2017-2020) is not known. Custom civilisations are third-party game content, not tooling: loading them
on a test instance is a step that needs the owner's word (AGENTS 4), drafted as step C0b (section 7). For the C1 and C2
stages content is no blocker once section 3.1's crash is fixed (U1) or closed slots carry civilisations: the DLL seats
duplicates (4.2), so a 62- or 100-major game can run on VP's 43 civilisations; the stand-ins of 3.3 are the headless
form of the same thing.

## 5. Wall 3, in play: the religions vector outgrows its reserve and every city's cached pointer dangles [L; cause C]

The A62 game (2026-11-27 00:22-00:4x EST) crashed in turn 108: 0xC0000005, read of 0x300000001, in
`CvReligionBeliefs::GetCivilianWorkRate` (CvBeliefClasses.cpp:4975) <- `CvUnit::workRate` (CvUnit.cpp:15887) <-
`CvBuilderTaskingAI::GetTurnsToBuild` <- `CvHomelandAI::PlotWorkerMoves` <- `CvPlayerAI::AI_unitUpdate` <-
`CvGame::updateMoves` (`F:/c5-64bit-work/0595/runs/A62/server-symbolized.log`; `CvAssert.log` holds only the two
headless-host diplomacy asserts every run has).

Cause [C, the 5.5 pin's source]: `CvUnit::workRate` takes the origin city's `GetMajorityReligion()`, which returns
`m_pMajorityReligionCached`, a pointer into `CvGameReligions::m_CurrentReligions`, a `std::vector<CvReligion>`
(CvReligionClasses.cpp:4519-4525). The vector gets one entry per pantheon founded (`FoundPantheon`, line 1123) and one
per religion founded (`FoundReligion`, line 1316), and none is ever erased. `CvGameReligions::Init` reserves
`MAX_CIV_PLAYERS` = 63 entries, with the comment "extremely important, this vector should never be reallocated because
we cache pointers to its entries in CvCityReligions!" (lines 341-344). The 64th entry reallocates the vector; every
city's cached pointer then points into freed memory, and the next read of a belief list through it fails.

- Who can reach 64 entries: pantheons are founded by majors (VP's 43-civ code lets a pantheon belief be taken again when
  all are used, `player-limits.md` 1.1), religions are capped by the world's `MaxActiveReligions` (Huge 7) and the 13
  religions of the database. So 22 build: at most 22 + 13 = 35; 43 build: 43 + 13 = 56; **62 build: 61 + 7 = 68 on
  Huge, past 63** once 57 majors have a pantheon [C, arithmetic]. Every build with M >= 51 can reach it (M + 13 > 63).
- **Confirmed [L], 2026-11-27 00:33-00:43 EST**: the same game again with `evidence/0595/probe_religions.lua` (run
  `A62p`; it played the same turns as A62, and A62r prints the same counts, section 2.2): every one of the 61 majors had a pantheon by the end of turn 41, the first religion
  in turn 95, the second in turn 102, and at the start of turn 107 the vector held **63 entries, its whole reserve** (61 pantheons + 2
  religions). The next religion founded in turn 107 made the 64th; the game crashed in the moves that followed, this time
  in `CvReligionBeliefs::GetCityRangeStrikeModifier` (CvBeliefClasses.cpp:2427, read of 0x15e100000000), another read
  through a city's cached religion pointer. Two runs, two different faulting reads after the same event: freed memory.
- **The scratch DLL m62r (reserve doubled) plays through it [L]**: A62r prints the same counts as A62p through turn 107
  (the same game), then 64 entries at the start of turn 108 and 65 at turn 109, and plays on (section 2.2).
- The 43 game cannot reach it (at most 56 entries, above); A43 and A43s each ran 200 turns clean (section 2).
- The fix is one line in the DLL (reserve `MAX_CIV_PLAYERS + ` the number of religion types, or keep indices in place of
  pointers) and harms nothing at 22 or 43; it belongs to the variant's branch (C1, C2) and is upstream-fit (U1 c).

## 6. What C0 means for the stages

- **C1 (62 majors in the product) is not "a build value like 43" on VP 5.5.** Three DLL or Lua walls stand before a game
  plays: the closed-slot crash at start (3.1, met by any 62 game on VP's own 43 civilisations), the 48-region luxury cap
  of VP's start-plot system (3.2), and the religions vector crash once 57 or more majors have pantheons (5, met in turn
  108 of a Huge game). Each is small and named; none is in the EXE. The Architect's "62 majors need no EXE change and no
  new DLL code today" (note 0 item 4, 3.1) holds for the EXE, not for the DLL and VP's Lua.
- **Turn time, not memory, is the cost**, as for maps (0594): about 1.5 times the 43 game's over 200 turns (1.3 to 2.1
  by window and pair) for 1.45 times the majors (section 2). Memory is about 1 MB per major.
- **C2 (100 majors, 127 slots)** meets the same three walls at a larger size (100 regions: the luxury constant at 7 or
  more; 99 pantheons + religions: a reserve of 127 or more, or the pointer cache replaced), plus the ones the
  Architect named (the known-players mask past 64 majors, 80 and 127 slots). Every such pass is found only by playing
  at size: C2 should play its game far enough for every major to found a pantheon and the religions to run out
  (past turn 110 on Standard), not a few turns.
- **Content**: VP 5.5 has 43 civilisations; 100 distinct ones rest on community mods that nobody has checked on 5.5
  (4.3). With U1's fix (a) the DLL can seat repeated civilisations, so C1 and C2 do not wait on content; C0b counts it.

## 7. Step tickets (drafts for the MC; ids to be given by the MC, COMMON rule 26)

Each is filed ready or blocked with a blocker (D274), priority 1 (D275), `answers: MC`, `trust: any`, kind task, parent
0595 (or the epic the MC opens for the idea). Hours [I].

**C0b. Load the community's VP-compatible custom civilisations on VP 5.5, and count what loads** (blocked; blocker: "the
owner's word to download third-party civilisation mods (CivFanatics, Steam Workshop) onto a Goldberg test-instance copy,
and which lists to take (section 4.3)"; machines: workstation, game-instance).
- title: "Idea 0595, step C0b: how many VP-compatible custom civilisations load together on VP 5.5 with distinct colours"
- touches: the study (section 4), the ticket, an evidence folder (a list of names, versions and hashes only; no mod file
  committed, D83).
- acceptance: the lists of 4.3 reduced to one list without overlap; each mod fetched from its author's page onto a Goldberg
  copy (never the owner's install), loaded with VP 5.5 in the front end; for each, loads yes or no, its `Playable` /
  `AIPlayable` flags and its colour (a duplicate default colour named); a headless database of VP 5.5 plus every mod that
  loads (run_server.py takes it with `--db`) and one 10-turn headless game on the m62 build (section 1, with the lux4 map
  copy of 3.3) with every seat a distinct civilisation and no stand-in; the count against 100 and 61.
- size 6-12 h.

**C1. 62 majors in the product** (ready; machines: workstation, game-instance and headless; no EXE change).
- title: "Idea 0595, step C1: the 62-major build through the product, as 43 was (parity baseline, purity, save test, a
  product game)"
- touches: `tools/x64-dll/` (62 as a validated `--major-civs` value), `tools/release/` only if the take carries it,
  `deps/dll.lock` (a `test-62` key, not a release key), the study, `player-limits.md` 8, the ticket.
- first, the three walls of sections 3 and 5, each with a choice for the MC: wall 1 by U1's `InitPlayers` fix on a variant
  branch of the fork (a closed slot with no free civilisation takes a repeated one), or by checking that the EXE's
  front end fills closed slots with civilisations (then the product never meets it, and only the headless host needs
  stand-ins); wall 2 by an override of VP's `AssignStartingPlots.lua` constant in the variant's mod (as the 43 variant's
  (3b) mod carries `AdvancedSetup.lua`; 16 x 4 = 64 regions), with how it spreads luxuries looked at on one map; wall 3
  by U1's religions-vector fix on the same variant branch (the 62 build crashes in play without it).
- acceptance: as 0334's Part B for 43 (`player-limits.md` 8.1-8.4): the x64 m62 and its 32-bit twin built from the pins;
  the parity proof x64 62 = x86 62 over a whole game (`tools/d10`, the 43 recipe); the purity list kept; the save test
  passes; cross-variant loads fail at once (0354's refusal); one 61-AI-major game of 200 turns on the product path on a
  Goldberg copy of the new build, with the leader-scene check of 8.4 for a leader above slot 21; the front end's major and
  city-state sliders with 62 majors (VP's `AdvancedSetup.lua` reads `GameDefines`, `player-limits.md` 3.2); turn time and
  memory against the 43 game of section 2. Not in it: the installer and a release (the owner decides whether a 62 variant
  ships, D150); the choice of value (62 is the mark; 50 would leave 13 city states) is the owner's, asked with the result.
- size 30-50 h.

**C2. The DLL to 127 slots, headless** (ready; machines: workstation; headless only; a fork branch of its own from the x64
pin, never pushed to upstream branches).
- title: "Idea 0595, step C2: the DLL and the headless server to 127 player slots (100 majors + 26 city states + the
  barbarian), 200 turns headless"
- touches: the DLL fork (a branch of its own: `CvDLLUtilDefines.h` `MAX_CIV_PLAYERS` 126 and `REALLY_MAX_PLAYERS/TEAMS`
  with their users, `KnownPlayersBitArray` past 64 majors in `CvPreGame.h` and `CvDllNetInitInfo.h` with the pregame
  save block that writes it, every player or team id kept in a `char`/`int8`/`uint8` or a 64-bit mask found by a search of
  the whole DLL and each named), `server/` (the totals the server is compiled with and its boot guard, `srv_common.h`; the
  headless host's slot loops), the study, the ticket.
- acceptance: a build value behind a define so that the 22 and 43 builds are byte-for-byte the same game (the D10
  identity test and the turn-time pair on standard maps show no change); 100 AI majors (99 + the observer) + 26 city
  states + the barbarian play 200 turns headless on a map large enough for them (0594's 226 x 141 or larger, below
  32,768 plots so that 0594's tactical-AI wall stays out of the way; the three walls of sections 3 and 5 handled as C1
  does, the luxury constant at 7 or more for 100 regions, a religions reserve of at least 99 + 13); turn time and memory against the 62 and 43 games of
  section 2; every wall met named and root-caused (D185). The remote-mode records that are 64 wide (`server/src/feed/
  srv_feed.cpp`, `server/src/units/srv_units_records.h`, `render/include/c5r/units/scene_file.h`) are listed for C3, not
  changed.
- size 40-80 h.

**C3. The EXE past 64 slots** (blocked; blocker: "C2's result, and the owner's yes for each EXE code write (D200, D228:
only behind Full EXE Optimizations, new build only)").
- as the Architect's note section 6, C3 (route P): the slot table 0x2DDFE40 (old-build VA) moved and its users corrected (the poll, the reset 0x51AFD0 and 14 more functions, `player-limits.md` 3.1), the slot
  poll's end, the launch passes (0-62), the save body's 64-team and 64-player loops, the three Lua functions' checks,
  the object key's `player < 64` check; found by the build table's means on 26577625 and by live tracing (0592 showed on
  2026-11-19 that in-memory `.text` writes run on that build, D205). Size 60-120 h, high uncertainty [I].

**U1. Upstream drafts: three DLL faults met past 43 majors** (ready; machines: workstation,
headless; drafts only, nothing sent without the owner's word, D95; the fixes on a scratch branch of the fork, never pushed).
- title: "Upstream drafts: three faults met past 43 majors (InitPlayers on a closed slot with no free civilisation; onGameStarted
  indexes vHumanCivs with vAICivs' size; the religions vector outgrows its reserve)"
- touches: `research/03-dll-engine-boundary/upstream-drafts-3505.md` (a new section), the study, the ticket.
- acceptance: (a) `InitPlayers` (CvGame.cpp:668-745 at the 5.5 pin): when no unused civilisation is found for a closed
  slot, take any playable one (or skip the colour look-up), so that `getCivilizationInfo(NO_CIVILIZATION)` is never
  dereferenced; shown on the m62 build headless: the 61 + 1 game of section 3 starts on the plain release database
  (with the lux4 map copy), and a 22-build game is the same game as before (D10 identity, the change only acts when no
  civilisation is free); who meets it upstream: a 43-civ install whose content has fewer than 43 playable civilisations
  [I]. (b) the one-word fix `vAICivs[uRand]` (CvPreGame.cpp:2592), and the condition under which the old line reads out
  of range (more AI-playable than playable civilisations, more majors than unchosen civilisations). (c) section 5's
  religions vector: a reserve that covers every pantheon and religion (`MAX_CIV_PLAYERS` + the religion types), or
  indices in place of the cached pointers; shown by the A62 game of section 5 passing its crash turn on the m62 build,
  and a 22-build game unchanged (D10 identity). All three checked against upstream master and scrubbed (D95).
- size 3-5 h.

## 8. Commands (this ticket, 2026-11-26/27)

All from the repository root of this branch, Git Bash; scripts in `research/07-architecture-decisions/evidence/0595/`.

```
bash research/07-architecture-decisions/evidence/0595/build_m62.sh                 # build_all m62 + server layout; 1,368 s + 400 s under load
python -I tools/stressmap/tectonic_stress.py --game-dir "<Release-5.5 game dir>" --factor 1.20 --out F:/c5-64bit-work/0595/maps
python -I -X utf8 research/07-architecture-decisions/evidence/0595/make_c0_inputs.py --db C:/c5-64bit-work/keep/release-5.5-db/Civ5DebugDatabase.db \
    --clones 19 --map "F:/c5-64bit-work/0595/maps/Tectonic Stress 1.20.lua" --lux 4 --out F:/c5-64bit-work/0595/inputs
bash research/07-architecture-decisions/evidence/0595/run_arm.sh A43 F:/c5-64bit-work/0765/take43/layout/x64-a2627c8a-m43-p00ba21d 42 20 200 36000
MAP="F:/c5-64bit-work/0595/inputs/Tectonic Stress 1.20 lux4.lua" bash research/07-architecture-decisions/evidence/0595/run_arm.sh \
    A62 F:/c5-64bit-work/0595/layout-m62 61 1 200 36000 --db F:/c5-64bit-work/0595/inputs/Civ5DebugDatabase.db
MAP="F:/c5-64bit-work/0595/inputs/Tectonic Stress 1.20 lux4.lua" bash research/07-architecture-decisions/evidence/0595/run_arm.sh \
    A43s F:/c5-64bit-work/0765/take43/layout/x64-a2627c8a-m43-p00ba21d 42 20 200 36000 --db F:/c5-64bit-work/0595/inputs/Civ5DebugDatabase.db
bash research/07-architecture-decisions/evidence/0595/bisect_init2.sh             # the one-turn seatings of section 3 (plain inputs)
bash research/07-architecture-decisions/evidence/0595/scratch_m62r.sh             # scratch clone + branch m62r-0595 (its kitbuild step stops: see below)
bash research/07-architecture-decisions/evidence/0595/build_m62r.sh               # build_as_pin --major-civs 62 + layout-m62r; 8 min
MAP=".../Tectonic Stress 1.20 lux4.lua" bash research/07-architecture-decisions/evidence/0595/run_arm.sh A62r F:/c5-64bit-work/0595/layout-m62r 61 1 200 36000     --db F:/c5-64bit-work/0595/inputs/Civ5DebugDatabase.db --lua-probe "$PWD/research/07-architecture-decisions/evidence/0595/probe_religions.lua"
    # A62p: the same on layout-m62; A43s2: the 43 layout, 42 20, the same inputs and probe
python -I -X utf8 research/07-architecture-decisions/evidence/0595/compare.py F:/c5-64bit-work/0595/runs A62r A43s2 --upto 200
bash research/07-architecture-decisions/evidence/0595/dbg_init2.sh B62-m42        # one of them again under cdb
python -I -X utf8 research/07-architecture-decisions/evidence/0595/summarize.py F:/c5-64bit-work/0595/runs A62 A43s A43
```

Traps met: the first start of the m43 layout's server sat 258 s in its boot phase at 0.4 s of CPU (2026-11-26 23:41,
A43; every later start of either layout booted in 1-2 s; cause not looked for [I: a first read of the layout from F:
under load]). `run_arm.sh`'s fixed argument order: a run with a wrong layout argument fails at once (exit 2), it does not
pick a default. `perf/speedkit/kitbuild.py` takes only `VP64_` defines and passes no `--major-civs`, so it cannot build a
source whose `MOD_GLOBAL_MAX_MAJOR_CIVS` line is live (build.py refuses a live line that differs from `--major-civs`);
`build_m62r.sh` runs kitbuild's own step, `build_as_pin.py`, with the count. The local fork clone did not hold the 5.5
pin: `scratch_m62r.sh` fetches it from the fork_url setting, as 0594's `setup_fork.sh` does.

## 9. Sources

- The 5.5 pin's DLL source (`C:/c5-64bit-work/keep/pins-5.5/src-x64-a2627c8ac`, read only): `CvGame.cpp` 657-790,
  `CvPreGame.cpp` 2067-2147, 2504-2600, `CvPlayer.cpp` 4706-4800, `CvGlobals.cpp` 4128-4134, `CvDLLUtilDefines.h`,
  `CvPreGame.h` 297-304, `CvPlot.h` 875-960.
- VP 5.5's `AssignStartingPlots.lua` in the Release-5.5 test game folder (read only, nothing copied): lines 439-440,
  5940-5990.
- `server/src/srv_main.cpp` 624-765 (the headless host's pregame and start phases).
- Community threads (read 2026-11-26 through a web search and the first posts only):
  <https://forums.civfanatics.com/threads/modded-civs-rated-as-compatible-with-the-vox-populi.614816/>,
  <https://forums.civfanatics.com/threads/vox-populi-compatible-civilizations-showcase.574461/>,
  <https://forums.civfanatics.com/threads/vox-populi-civilizations-compatibility-request-thread.572429/>.

## 10. Not verified

- Every time here is a workstation indication beside other teams' jobs (COMMON 23); only the side-by-side pairs are
  compared, and each pair ran once. One map (Tectonic 180 x 112), one seed, Standard speed, Prince, 200 turns.
- The 62 game ran on stand-in civilisations (19 copies) and a raised luxury constant; that real custom civilisations or
  the product path play the same is not shown.
- Whether the EXE's front end gives closed slots civilisations (then wall 1 is a headless-host matter only) is not
  checked (3.1).
- Section 5's crash is shown for one game (two runs of it, same turn, two faulting reads); its cause is read in the source
  and supported by the probe's count, and by the scratch DLL with a larger reserve passing that turn (section 2.2), not by
  a debugger at the reallocation.
- The community counts (4.3) are first posts of three threads, last edited 2017-2020; the overlap is not counted and no
  mod was loaded.
- Nothing about the EXE: this stage ran without it.
