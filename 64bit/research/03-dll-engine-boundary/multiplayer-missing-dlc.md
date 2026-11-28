# Multiplayer: "a DLC that is not installed" in the staging room with the patch (ticket 0864, fork issue #10)

Written 2026-11-28 from 14:49 EST by impl-0864 (account B, branch `task-0864-mp-missing-dlc` from main 25873407f).
**Current state (2026-11-28 16:5x):** cause found [C] and confirmed [L]; fixed on this branch (section 6), proved on one instance (section 5); the two-instance join was not reached in Goldberg (section 5).

## 1. The report and what it shows

Fork issue #10 (Cyclopia31, 2026-11-28 13:56 UTC): VP 5.5 beta with EUI as a **modpack**, a LAN or internet game of two
humans. Two staging-room pictures: the joining player's Ready check is a red cross with the tool tip **"Ready is
unavailable because another player is using a DLC that is not installed on your computer."**; the host forces the start
with Launch Game and the game then plays (20 turns). Loading a save in multiplayer shows the same. The in-game "force
resync" option is not offered to the host. The reporter's 32-bit test with the same modpack and no patch: no message
(issue comment 2026-11-28 17:32 UTC). So it comes with the patch.

## 2. Where the message comes from [C]

- The tool tip is `TXT_KEY_MP_READY_CHECK_UNAVAILABLE_DATA_HELP` (`Assets/Gameplay/XML/NewText/EN_US/CIV5GameTextInfos_FrontEndScreens.xml`
  line 1533 of the Goldberg copy c5h-mpk).
- VP's staging room (`(1) Community Patch/Core Files/Overrides/StagingRoom.lua`, the modpack copy under
  `Assets/DLC/VP_MODPACK/Mods/`; 5.5 line 755-758, 5.4.8 line 682-685) disables the local Ready check and sets that tool
  tip when **`PreGame.CanReadyLocalPlayer()`** returns false. `PreGame` is the EXE's Lua library; what the EXE checks in
  it is section 3.

## 3. What `PreGame.CanReadyLocalPlayer` checks: the DLL asks the file system for the map script [C]

- **The EXE's Lua function only asks the DLL** [C, disassembly of the golden copy of EXE build 26577625 with
  `llvm-objdump` (LLVM 19), read only, 2026-11-28 15:1x; per D202 no address of that build is written here]:
  `PreGame.CanReadyLocalPlayer` takes the context's PreGame object, calls the game DLL's
  `ICvPreGame1::canReadyLocalPlayer()` (x86 slot 8, `proxy/model/policy-table.tsv`) and pushes the boolean. Nothing
  else: no DLC list, no Steam query. On the product route that call crosses to the server (the generated forwarder;
  no local answer exists for it).
- **The DLL's answer** (`CvPreGame.cpp` `canReadyLocalPlayer`, identical in VP 5.4.8 and in the 5.5 pin 8459e414d
  [C, source]): false when any slot that is not closed has `civilizationKeyAvailable(p)` false, **or when
  `mapScriptName()` is not empty and `FFILESYSTEM.Exist(mapScriptName())` is false**; else true. The DLL's `setReady(p,
  true)` for the active player is refused the same way (`if(!bIsReady || p != activePlayer() || canReadyLocalPlayer())`),
  so the Ready check cannot be set at all. The staging room's tool tip text says "DLC", but the check is this one: a
  civilization key not in the database, or a map script the file system does not find.
- **`FFILESYSTEM` in the server always answers "no"** [C, source]: on x64 the DLL's `FIFileSystem::GetInstance` is the
  closed-library stub `tools/x64-dll/closedlib-stubs/FireWorks/FExeExports.cpp`, which takes the host EXE's export
  `GetFileSystemMgr`; the host is `server.exe`, whose export (`server/src/srv_exports.cpp`) returns `SrvFileSystem`
  (`server/src/srv_ifaces.cpp`). `SrvFileSystem` overrides only the two `Create` methods (ticket 0488: files inside the
  run folder); both `Exist` overloads are the generated defaults of `HostFileSystemGen` (`server/gen/host_ifaces.gen.h`
  in a server build: `HostIfaceHit(HI_FILESYS, 8|9); return HostDefault<bool>::Get();`), i.e. **false**.
- **So with the patch `canReadyLocalPlayer()` is false whenever a map script is set** [C], which is every multiplayer
  set-up (the set-up screen always names one) and every multiplayer load (the save's pregame carries it). Every human
  in the staging room, host included, sees the tool tip and cannot ready; the host's Launch Game still starts the game
  (it does not need the host's own ready), which is the reporter's work-around. The game itself is not affected:
  `FFILESYSTEM.Exist` has no other caller in the DLL [C: `git grep FFILESYSTEM` of the 5.5 pin source: this call and
  one `Create` in `CvGame.cpp` (the save's database)]. Single player never asks.
- **What the EXE's own `Exist` does** [C, same disassembly, described in words]: the char and wchar forms note whether
  the name contains `\` or `/`; when the EXE's file catalog is enabled they look the name up there (pak files and the
  pre-scanned folders; a bare file name is found this way); otherwise, and for a path the catalog does not hold, they
  check the disk after turning `/` into `\`. A map script name is a full path (`config.ini` `LastMapScript` is one, e.g.
  `...\Documents\My Games\Sid Meier's Civilization 5\Maps\Crescent.lua`), so stock answers by the disk or the catalog.

## 4. Force resync not offered [C]

VP 5.5's EUI `DiploCorner.lua` (`(3a) VP - EUI Compatibility Files/LUA/DiploCorner.lua` line 556) shows the force-resync
button only when `Exe.CanScheduleResync()` is ok. On the product route the proxy replaces VP 5.5's `Exe` table and
answers `Can/TryScheduleResync` with `false, "not_implemented"` (`vp55-patch-side.md` 2.2, `proxy/src/proxy_lua.cpp`
`ReplaceExeTable`): the resync acts on an EXE flag that the 64-bit DLL in the server cannot write. So the button is
hidden with the patch by design; a port would be an EXE data write needing the MC's word (D136 class). It is a separate
item from the DLC message.

## 5. Reproduction and the fix, live [L]

**ARM P, one instance, the release as shipped [L, 2026-11-28 16:21-16:25 EST, workstation, c5h-55-mpk2 (F:, new for
this ticket: `provision.py --root F:/c5-instances create c5h-55-mpk2 --like c5h-new-mpk --profile modpack55
--exe-build 26577625 --dll <keep>/vp-release/dlls/vp55-ia/CvGameCore_Expansion2.dll --user-src <3 ini files>`, 8.24 GB,
153 s), 0.1b5h1 installer laid, hidden]:** main menu, MULTIPLAYER, STANDARD, LOCAL NETWORK, Host Game, Host Game
(Continents, Small, Quick; Goldberg networking still off: hosting a LAN game needs no peer). In the staging room the
host is **alone**, and its own Ready check already shows the tool tip "Ready is unavailable because another player is
using a DLC that is not installed on your computer"; a click on it leaves the host not ready. So no other player and
no DLC is involved. The run's `proxy-calls.tsv`: `canReadyLocalPlayer` 78 calls, `setReady` 65; `server.log` at 158.5
s: `engine call not served by the server (generated stub, answers zero/NULL): FIFileSystem::Exist, first call` [L].
Pictures: Visual Checks feed, issue 0864 (DIAGNOSTIC; `shot-mp6`, `shot-mp7`). Logs kept:
`C:/c5-64bit-work/0864/evidence/P1/`.

**ARM F, one instance, the fix [L, 2026-11-28 16:29-16:33 EST, the same instance and layout with this branch's
`server.exe` and proxy swapped in by hash (`drv_0864.sh swap F:/c5-64bit-work/0864/srv`; build of dd3342539 on pin
8459e414d, proxy b08fb381...; the release's x64 DLL a2627c8ac kept), the same clicks (`server/evidence/0864/host_lan.sh`)]:**
the host's Ready check shows the stock tool tip "Ready Status"; a click makes the host ready (its row turns green).
`vpproxy.log` at 94.6 s: `kRtH_FileExist: first answer of the EXE's FIFileSystem::Exist(char): 1 for
'Assets\Maps\Continents.lua'` (so the DLL calls the char overload, and the set-up screen's map script name is relative
to the game folder [L]); `server.log` has no unserved `FIFileSystem::Exist` line; `canReadyLocalPlayer` 78 calls,
`setReady` 65. Pictures `shot-F1-tip`, `shot-F1-after` (DIAGNOSTIC). Logs: `C:/c5-64bit-work/0864/evidence/F1/`.

**Two instances on one machine: the join fails in Goldberg, not reached [L, 2026-11-28 16:37-16:44 EST, c5h-55-mpk host
+ c5h-55-mpk2 joiner, 0.1b5h1 on both, `gbe_lan.sh on` on both (ports 47600 / 47601)]:** the joiner's LOCAL NETWORK
GAMES list shows the host's game (name, Continents, Small, 1/6, DLC Yes), so the announce through the custom broadcast
list works; Join Game ends in "Error joining multiplayer session." twice. The joiner's `Logs/net_connection_debug.log`:
`JoinRoomFailed: Failed to join game after joining lobby. Error Code: 0`; the host's logs show no join attempt (kept:
`C:/c5-64bit-work/0864/evidence/`). So two Goldberg clients on one machine do not complete a Steam-lobby join as set up
here [L]; why (gbe's TCP between the two peers, a firewall rule for a new program, or the game's own session port on one
machine) is not established [I]. Not pursued past the 1 h reproduction timebox: the one-instance arms already show the
check is local to each player (a lone host fails it) and that the fix answers it. A real two-PC test (or the laptop
plus the workstation) would close it. Every Goldberg file was put back by hash, the installer removed from both,
`provision.py verify --quick` ok on both, both claims released.

Plan (MC-B #20939, 2026-11-28): the pair c5h-55-mpk (C:) and c5h-55-mpk2 (F:, provisioned for this ticket like
c5h-55-mpk: profile `modpack55`, EXE build 26577625, Goldberg), both hidden on the workstation. The current release's
installer `0.1b5h1/VP64-Patch-0.1b5h1-for-VP5.5.exe` (MC-B #20990: so ARM P shows the bug is in the current release)
laid by `server/evidence/0860/drv_0860.sh install` (`EXE0860=` names it) over VP 5.5's own release DLL.
Goldberg on a loopback LAN by `server/evidence/0864/gbe_lan.sh` (each instance's own `install/steam_settings`:
`disable_networking=0`, `offline=0`, a second `account_steamid` and name on the joiner, `custom_broadcasts.txt` naming
`127.0.0.1:<the other instance's listen_port>`; originals backed up by SHA-256 and put back by hash; gbe sends its
announce broadcasts to its default port range and its own port, so two instances with ports outside that range on one
machine see each other only through the custom list [C, `gbe_fork/dll/network.cpp` `send_announce_broadcasts`]).
Arms (MC-B #20990): **P**, the release as shipped on both (the reproduction); **F**, this branch's `server.exe` and
proxy swapped into both layouts by hash (`drv_0864.sh swap`, the composite's manifest rewritten). Each: both games to
the main menu, MULTIPLAYER, LAN, host a game on one, join it from the other, diagnostic pictures of both staging rooms
with the Ready check's tool tip, then Ready on each. No game played beyond the launch. The stock arm is the reporter's
(fork #10, 32-bit with the same modpack: no message). Driver `server/evidence/0864/drv_0864.sh`.

## 6. Cause and fix

**Cause** [C, section 3; live confirmation in section 5]: the server's file system answers `Exist` with false for every
name, and the DLL's `canReadyLocalPlayer()` asks it whether the map script exists. Not a DLC problem, not the
modpack: the mods form is hit the same way [I: same code path, not run]. Not the EXE, not Steam, not Goldberg.

**Fix (route "ask the EXE", chosen by the MC 2026-11-28 15:2x, #20978: parity, no options key; built in ticket 0864
v5, branch `task-0864-mp-missing-dlc`; the alternative was a disk check in the server alone):** `SrvFileSystem`
(`server/src/srv_ifaces.cpp`) gets both `Exist` overloads.
- **The EXE's own answer:** remote mode sets a hook (`SrvSetFileExistHook`, `server/src/srv_common.h`; set in
  `RemoteMain`, `server/src/remote/srv_remote_main.cpp`) whose body `VpRemoteFileExist`
  (`server/src/remote/srv_remote_human.cpp`) sends the new host call **`kRtH_FileExist`** (`proxy/include/vp_wire.h`,
  0xFFF20002, beside `kRtH_IniGetKeyValue`; args u32 form `kExistChar` + str or `kExistWide` + wstr; ret b) on the
  calling thread's channel. The proxy (`VpHumanServe`, `proxy/src/proxy_hooks_human.cpp`) calls the EXE's own
  `FIFileSystem::Exist` overload of the same form (char or wchar, as the DLL called it) on the object of the EXE's
  export `GetFileSystemMgr` (the function the in-process DLL's FireWorks code calls; an exported function, no code
  write, D228) and returns its answer: file catalog and disk, exactly as stock. The only caller is inside an engine ->
  DLL call (`canReadyLocalPlayer`, `setReady`) on the EXE's thread, so the call is nested on that channel. The first
  answer is logged once in `vpproxy.log` (`kRtH_FileExist: first answer ...`).
- **The fallback** (no hook, i.e. direct/headless mode; not a service thread; the host call failed, e.g. a test host
  without the export): the disk half of the EXE's check, block "0864 FILE EXIST" (`fileexist::DiskExist`): `/` turned
  into `\`, a relative name joined to `SrvGameDir()` (the EXE's working folder), a name that starts with one `\` on the
  game folder's drive, then `GetFileAttributesW != INVALID_FILE_ATTRIBUTES` (a folder counts, as in the EXE). Logged
  once in `server.log` (`file system: Exist(...) answered by the server's disk check`).
- Both overloads are marked implemented in the host-interface census (`HostIfaceMarkImplemented`).
- **Tests:** `python -I server/tests/fileexist/run_fileexist_test.py --out <dir outside the repo> [--asan]`: the
  fallback block extracted and compiled on its own (clang-cl x64 /W3 /WX; MSVC ASan x64 after a canary), 18 cases
  (absolute file and folder, `/` form, non-ASCII name, relative to the game folder in four forms, root-relative,
  relative to the process folder; refused: missing, empty, NULL, relative with no or another game folder). The host
  call is checked live (section 5, ARM F). Results: section 5.
The force-resync button (section 4) is a separate decision (an EXE data write, D136 class).

## 7. Other generated defaults of the server's file system, and a related finding (MC-B #20979, 2026-11-28)

- `SrvFileSystem` still answers with the generated defaults: `Delete` x2, `ReadAll` x4, `GetLength` x2,
  `GetLastWriteTime`, `IsFileCatalogEnabled`, `GetErrorHandler` [C, `server/gen/host_ifaces.gen.h` of a build]. **None
  can change a game today:** the DLL (5.5 pin 8459e414d source, `grep FFILESYSTEM`) calls the file system only twice,
  `Create` (the save's embedded database, ticket 0488) and this `Exist`; the x64 closed-library stubs never reach it
  (`CvWorldBuilderMap` reads and writes through Win32, `tools/x64-dll/closedlib-stubs/CvWorldBuilderMap/*.cpp`; the
  FireWorks stubs only resolve `GetFileSystemMgr`); lua51 and the database and localization DLLs do not use it [C].
  `proxy/model/policy-table.tsv` classes `GetLength` as `server_local` like `Exist`, yet it is a default: harmless while
  nothing calls it.
- **Related, real:** VP's Modpack Maker in the DLL (`CvGame.cpp` `DeleteMPMP`, `CreateMPMP`, `CopyModDataToMPMP`,
  `AddUIAddinToMPMP`, `WriteMPMP`) works with paths relative to the process's working folder
  (`Assets\DLC\VP_MODPACK...`, `CopyFile` from `Assets\DLC\Expansion2\UI\...`, `GetCurrentDirectoryA`). In stock that is
  the game folder; the server's working folder is its run folder (`server.log`: `cwd ...\Logs\VP64\run\<run>`), so with
  the patch on, Ctrl-Shift-M would build the modpack inside the run folder (pruned later by `keep_runs`) and find no
  Expansion2 UI files to copy [C source + log; I: not run]. Proposed as a low-priority ticket in 0864's hand-back.
