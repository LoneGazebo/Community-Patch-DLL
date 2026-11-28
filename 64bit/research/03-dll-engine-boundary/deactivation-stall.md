# The 487 s `LoadUnitLibraries` at the final deactivation: disk latency on a stock EXE path (ticket 0821, 2026-11-27)

**Result.** The stall was disk latency, not a lock and not this project's code. The F: drive was saturated for the
whole 487 s: 0 % idle, about 360 ms per request, about 10 reads/s. The EXE's mod-change path reads its art files one
small synchronous read at a time on the main thread, so its time grows with the latency of each request. The part of
`SetActiveDLCandMods` after `LoadUnitLibraries` (413 s) was the debugger's own freeze of the process while it wrote the
2.3 GB dump. The stock EXE shows the same slowdown with no patch module loaded: the boot `LoadUnitLibraries` of the
same session took 33.5 s at about 103 ms per request (4.5 s normally). This is a stall class, not a hang. It ends when
the disk answers. Fix ticket: none (the cause is not ours). Row K34 in
`../06-tooling-and-workflows/known-crash-causes.md`.

Inputs (all read by impl-0821 on 2026-11-27 00:20-01:10 EST, no game launched):

- Dump `F:/c5-64bit-work/0812/dumps/end-stuck/c5h-55-a-x86-51160-20261126-234915.dmp`: a full dump, `cdb -pv` +
  `.dump /ma` through `tools/harness/dump.py`, written by impl-0812. It is a 32-bit view of the WOW64 process, and its
  debug session time is 23:49:39 EST.
- The game: instance c5h-55-a (on F:, Goldberg), EXE build 26577625 (loaded away from its preferred base, so
  every address in the dump is relocated), pid 51160. This was 0812's live leg: one EXE, 10 proxy loads, then a final BACK out of the
  mods. The base 32-bit DLL from `Assets\DLC\Expansion2` was loaded. The proxy had been unloaded in order at 23:41.
  `shell_composite.dll` was still mapped.
- 0812's `stopwatch-s1.log` (a copy of the instance's `stopwatch.log`), the instance's `Logs/` folder and
  `shell_composite.log`, `F:/c5-64bit-work/0812/session.log`.
- The workstation's disk record `%USERPROFILE%/c5-ops/diskwatch/diskwatch-20261126.jsonl` (5 s records;
  `tools/diskwatch`).
- Scripts and raw debugger output: `F:/c5-64bit-work/0821/` (`cmd*.txt`, `out*.txt`, `dw.py`, `corr.py`,
  `fprocs.py`, `chain.py`, `map_new_to_old.csv`). They are kept local because they hold build-26577625 addresses (D202).

Addresses below are DX11 VAs of **build 4390913** at ImageBase 0x400000. The return addresses on the dump's stack were
carried from 26577625 to 4390913 with `tools/exebuild/addr_match.py` (run new to old: `bytes16` matches, or caller
votes such as 37/37, all of them "high"). No address, offset or value of build 26577625 is written here (D202); the
carried product addresses of that build live only in the local per-build table `<exe_tables>/26577625/table.json`
(`tools/exebuild/table.py`, folder named in `deps/local-settings.ini`).

## 1. Timeline: stopwatch, wall clock, disk and dump [C for the logs, L for the disk]

The stopwatch clock maps onto the wall clock through `Database.log`'s last write. Its mtime, 23:41:09.75, is the end
of `Cache Game Database Data` (stopwatch 377883.015), so wall = stopwatch - 292613.27 s from midnight on 2026-11-26.
The mapping checks out against `stopwatch.log`'s own mtime, 23:56:14.68: its last line, 378787.94, maps to 23:56:14.67.

| Wall (EST) | Event | Source |
|---|---|---|
| 23:40:42 | 0812's driver clicks BACK in the mods menu (the deactivation) | `session.log` |
| 23:40:45.6 | the last Present before the mod change; the next one comes 928.8 s later (`stats el=929123ms`) | `shell_composite.log` |
| 23:41:09.75 | `Cache Game Database Data` ends; `Rescan Localized Audio`; **`LoadUnitLibraries via Database` starts** | stopwatch, `Database.log` mtime |
| 23:41:17-23:49:12 | F: is saturated: 96 of 98 records under 5 % idle, read latency median 360 ms (max 838), queue median 6.2, 9.8 reads/s, 0.23 MB/s read | diskwatch |
| 23:48:35 | 0812 takes the `end-stuck` screenshot | `session.log` |
| 23:49:15 | `dump.py` starts (its file-name stamp); cdb attaches non-invasively, which suspends every thread | dump file name |
| **23:49:17** | **one 5 s F: record of normal service: 930 reads/s, 1,552 writes/s, read latency 1.6 ms, idle 21 %** | diskwatch |
| **23:49:17.1** | **`LoadUnitLibraries via Database, 487.051609` ends** | stopwatch 378370.406 |
| 23:49:27 onward | F: is saturated again (314-1,127 ms per request until 23:55) | diskwatch |
| 23:49:39 | the dump's snapshot time; the main thread is in the Landmark restart (section 2) | `.time` |
| about 23:56:05 | the dump file is complete (mtime 23:56) and cdb detaches (`qd`) | file mtime |
| 23:56:10.2 | `SetActiveDLCandMods, 924.491762` ends; Presents resume at 23:56:14.6 | stopwatch, `shell_composite.log` |

So the 924 s of `SetActiveDLCandMods` were made up of about 25 s of the usual work, 487 s of `LoadUnitLibraries` on the
saturated drive, and about 413 s (stopwatch 378370.4 to 378783.0) during which cdb held the process suspended to write
2.3 GB onto the same saturated F:. Without the dump, the part after `LoadUnitLibraries` takes 5-9 s in this session
(the same block in the earlier cycles) [C]. The end of `LoadUnitLibraries` coincided with the drive's one burst of
service (the 23:49:17 record), not with the dump: the main thread recorded 23:49:17.1 and then ran on into the next
phase, so cdb's suspension came after that, between 23:49:17.1 and 23:49:39 [C from the order of the stopwatch line
and the dump's stack].

## 2. What the dump shows [C]

**Main thread** (thread 0, id d260): **`ntdll!NtReadFile` <- `KERNELBASE!ReadFile`**, a synchronous read of 1,762
bytes from a file handle into a buffer that already holds `<Asset>  <Mesh file="HB_IND_Mine_Gem.gr2"
source="Max"...`. The stack also holds the strings `HB_IND_Mine_Gem.fxsxml`, `.fxsxml` and `xml`. The handle is a
`File` opened for read; the minidump keeps no name for it. cdb's walk lost the chain after nine EXE frames (the EXE has
no unwind data), so the chain was recovered by scanning the stack (`dps` from the read frame up to the thread's stack base)
for return addresses that follow a call. They were then carried to build 4390913. The function starts in the middle
column were found from the padding before each function [I]. The heuristic found 0x6B8E50, which the knowledge base
already names, unaided:

| Return address, build 4390913 | Function it lies in, build 4390913 | Known as |
|---|---|---|
| 0x820783 | 0x820750 | FFileIO ReadFile wrapper (`../02-exe-internals/addresses.md`) |
| 0x82074A, 0x8354D9, 0x819E35, 0x82C424 | 0x820710 (next to 0x820750), 0x835460, 0x819E10, 0x82C360 | the EXE's file and stream layer under the asset loader (not named before) |
| 0x8E2BEC, 0x4C5DD1, 0x81BFCC, 0x81C28B | 0x8E2A20, 0x4C5DA0 (37 of 37 callers agree), 0x81BE80, 0x81C250 | the `.fxsxml` asset read and parse (not named before) |
| 0x77DE0A | **0x77DE00 `cvLandmarkLibraryEntry::BindAsset`** (loads the row's `.fxsxml`) | `../05-graphics-composition/cities-and-landmarks.md`, `stubs/unit.md` |
| 0x5CCB86 | **0x5CC9E0**, the per-row step of the landmark library load | `cities-and-landmarks.md` |
| 0x560490 | **0x560340 ArtDefine_Landmarks library load** (`cvLandmarkLibrary.cpp:475`) | `addresses.md` |
| 0x636630 | **0x636590 LandmarkSystem::Startup / art reload** (ecx 0xDB13D8) | `addresses.md`, `world-systems-and-stubs.md` |
| 0x6B9A73 | **0x6B8E50 `SetActiveDLCandMods`**, inside its Landmark Shutdown + Startup block 0x6B9A55-0x6B9A7A, which runs after `LoadUnitLibraries` | `sources/shell-gates/stubs/coupling.md` |

Deeper frames reach the front end's Lua and the frame loop (0x583601, 0x6CE4AA, 0x9045D5, ...). No frame of
`shell_composite.dll`, `steam_api*.dll` or any game DLL lies on the live part of the main stack. The scan's only hits
on those modules are data words above StackBase. So the thread was in **stock EXE code end to end**.

The other 76 threads, by top frame: 34 in `NtWaitForSingleObject` (among them the EXE's job workers), 30 showing only
`RtlUserThreadStart` (created about 22:18, zero CPU time), 5 in `NtWaitForMultipleObjects`, 2 thread-pool workers,
2 sleeping, 1 in `MsgWaitForMultipleObjects`, 1 in a condition-variable wait, and thread 73 in a read (below). The main
thread waits on I/O inside `ReadFile`, not on a critical section, SRW lock or event, so no other thread holds anything
it is queued behind at this instant. **Thread 73 (Miles, `Mss32`)
is also in `NtReadFile`** (30,720 bytes, the music stream), a second reader stalled on the same drive
at the same instant. `shell_composite.dll` thread 74 sleeps in its 500 ms loop. Process times at the snapshot: main
thread 12 min 17 s user and 2 min 44 s kernel over 1 h 32 min of uptime [C, `!runaway`].

What the dump does **not** show: the main thread inside `LoadUnitLibraries` itself. The snapshot came about 22 s after
it ended. The phase it shows comes straight after it in the same function (0x6B8E50), and the reload of the unit and
landmark libraries goes through the same kind of per-asset `.fxsxml` load (0x405C70(2) "LoadUnitLibraries via
Database" for units, 0x636590 -> 0x560340 -> 0x5CC9E0 -> 0x77DE00 for landmarks; `../02-exe-internals/
world-systems-and-stubs.md`). So the claim that `LoadUnitLibraries` spent its 487 s in the same synchronous reads is
[I], supported by section 3 [L].

## 3. `LoadUnitLibraries` against the drive's latency, the whole session [L]

There were 21 `LoadUnitLibraries via Database` spans in pid 51160 (2026-11-26 22:17-23:49). The F: values are
medians of the diskwatch records inside each span (`corr.py`):

| Span (EST) | Kind | LUL s | F: read latency median / max ms | F: idle median % |
|---|---|---|---|---|
| 22:18:59-22:19:33 | **boot, before any patch module was loaded** | **33.5** | 102.7 / 281 | 13 |
| 22:24:26-22:24:40 | first activation (proxy loaded) | 14.2 | 1.0 / 3.2 | 54 |
| 22:38-22:50, six spans | activations and deactivations | 5.6-7.8 | 0.3-2.6 | 68-99 |
| 22:56:16-22:56:39 | deactivation | 23.2 | 54 / 336 | 12.5 |
| 23:02:39-23:02:51 | activation | 11.6 | 79 / 168 | 59 |
| 23:05:24-23:05:54 | deactivation | 30.7 | 429 / 753 | 0 |
| 23:14:45-23:15:01 | activation | 15.8 | 1.4 / 17.5 | 49 |
| 23:18-23:21, two spans | deactivation, activation | 6.4, 10.4 | 3.1, 1.1 | 99, 61 |
| 23:24:11-23:24:53 | deactivation | 41.6 | 158 / 751 | 0.5 |
| 23:26-23:34, four spans | both kinds | 7.2-9.0 | 0.2-0.5 | 73-87 |
| 23:37:40-23:38:06 | activation | 25.9 | 219 / 253 | 0 |
| **23:41:10-23:49:17** | **final deactivation** | **487.1** | **355 / 838** | **0** |

- Every span with a quiet F: (latency of a few ms) took 5.6-10.4 s, except two activations: 14.2 s (the first one,
  which reads Vox Populi's assets for the first time in the process) and 15.8 s (latency max 17.5 ms). The 4390913
  baseline is 4.5-5.5 s (`../02-exe-internals/load-sequence.md`). Every span longer than 20 s had F: latency in the
  tens to hundreds of ms. This holds for activations (proxy loaded) and deactivations (base DLL) alike.
- **Stock with no patch module**: the boot span ran before the first proxy load. The proxy's first run folder is
  `20261126-222336-51160-1`, and `shell_composite.log` starts at 22:23:41 "loaded into pid 51160". At boot that span
  took 33.5 s at about 103 ms per request [C for the order, L for the times].
- The time does not grow in proportion to the median latency: (span - 5 s) / latency gives between 60 and 1,360
  requests. The 5 s records average a drive that alternates between long stalls and short bursts (23:43:32, 23:48:02,
  23:48:42 and 23:49:17 in the last span), and the share of requests that miss the cache is not known [I]. The final
  span is the longest because the drive stayed in its stalled state for 8 minutes with only short bursts. It ended
  within the 23:49:17 burst.
- Who was on F: during the final span (diskwatch's process sample; its bytes count all disks) [L]: 0749's
  `render_host_test` runs from `F:/c5-64bit-work/0749` (binaries and run folders on F:), 0595's A43 headless server
  (`server.exe` from an F: layout, `build_loc.py` / `build_db.py` writing to F:), 0042's `lld-link` writing to
  `F:/c5-64bit-work/0042`, the harness's `dialogwatch.py` on the instance folder, and the game itself. This matches
  the pattern of `../06-tooling-and-workflows/d-drive-load.md` 11-13: several concurrent readers and writers of many
  small files on the USB SSD give hundreds of ms per request at well under 1 MB/s.

## 4. Root cause, and whether stock shows the same

**Root cause [C for the mechanism, L for the timing]:** the EXE's `SetActiveDLCandMods` (0x6B8E50) restarts the unit
and landmark art libraries on the main thread. They read each asset's `.fxsxml` (and more) through the FFileIO wrapper
0x820750 as blocking `ReadFile` calls, one at a time. On a drive that takes 300-800 ms per request, a few hundred to a
thousand such requests take minutes. The CPU was idle because the main thread was waiting in the kernel for the disk
(0812 measured 0.2 CPU-s per 5 s). No lock, deadlock or code of this project was involved: the proxy was already
unloaded, and no patch module was on the main stack.

**Stock [I, with an L data point]:** the whole chain is stock EXE code, so a stock EXE on the same disk does the same
thing. The same session's boot span, with no patch module loaded, was 7 times its quiet length at about 103 ms per
request. A stock deactivation under load was not run: no launch was allowed for this analysis, and the boot span
already answers the question. The same holds for any player whose install sits on a slow or busy disk, such as an HDD
during a virus scan or a USB drive: every mod change (entering or leaving the Mods menu, VP on or off) can take
minutes and looks hung. The patch adds nothing to it and removes nothing from it.

**Ours, partly, in the test setup [C]:** the instance was on F: while F: was saturated. The runbook already says not
to do this (`../06-tooling-and-workflows/runbook.md`: "Do not put a game instance on F: while F: is saturated"), but
the harness's 50 ms latency check runs only at launch. A run that starts on a quiet F: (13 % idle at 22:18) can still
hit the drive's stalls later. Any wait that treats "stopwatch silent for N minutes" as a hang (0812's driver,
`wait_game`'s 900/1500 s) should read the diskwatch record for the instance's drive before calling a hang [I].
This is a harness suggestion, not a product fix.

**Not covered:**
- Whether the EXE's FFileIO opens files so that the OS cache is bypassed (for example `FILE_FLAG_NO_BUFFERING`). The
  cycles before the last one had read the same assets, and the dump still caught a blocking read; a cache that was
  evicted or bypassed are both possible [I]. One open by the EXE seen under Process Monitor, or a read of its
  `CreateFile` flags, would settle it.
- The number of files `LoadUnitLibraries` reads for Vox Populi (it bounds the stall: requests × latency).
- Whether a proxy or server timeout counts wall time across a slow activation (`LoadUnitLibraries` runs after the
  proxy has booted). The activations in this session lasted up to 25.9 s and all 10 boots were orderly [L]; longer
  activations were not tried. K25 (`known-crash-causes.md`) is the same class for the server's holds and was fixed
  by counting step time.
- K33 (the player's hang at `Reload GameCore DLL` after a mod reload, ticket 0805) did not reproduce. In this session
  `Reload GameCore DLL` itself also stretched under load (up to 84.5 s at stopwatch 377341.8). A slow disk is one
  possible reading of the player's report [I]; nothing links the two beyond that.
