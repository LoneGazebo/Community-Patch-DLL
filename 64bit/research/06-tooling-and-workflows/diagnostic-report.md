# The diagnostic report on demand (`vp64helper report`, ticket 0861)

*Written 2026-11-28 by impl-0861 (account B), branch `task-0861-diag-report`. Code: `proxy/helper/vp64helper.cpp`
(`CmdReport` and the functions above it). Test: `proxy/tools/test_vp64helper.py` (`report_cases`). The error report it
copies its rules from: `proxy/src/proxy_report.h` / `.cpp` (issue 3521, D119-D124), designed in
`research/07-architecture-decisions/architect-2026-11-14-failure-popup-and-report.md`; the helper's other verbs:
`release-driver.md` W3c.*

## 1. Why

The owner asked on 2026-11-28 whether there is a non-crash form of the error report, for a player whose world draws
wrong (or stutters) but does not fail. There was none: the proxy (`ProxyReport::Write`) and the server write the
report folder only on a failure of the 64-bit path, and players collected the files by hand. Upstream issue 13695
(ticket 0858) showed the cost: the one file with the cause, `shell_composite.log`, was not in the player's report.

## 2. How a player makes it [C, tested 2026-11-28]

- **Double-click** `vp64helper.exe` in the patch's folder (`MODS\(1) Community Patch`, beside the proxy DLL; in the
  modpack form the DLC folder that holds the proxy), after closing the game. Started with no argument and without a
  console (no output handle, `AttachConsole(ATTACH_PARENT_PROCESS)` fails), the helper asks in a message box "Make a
  diagnostic report ...?"; Yes makes it, opens Explorer with the zip selected and says where it is in a second box.
  With a console or an output handle (cmd, a test's pipe) no argument still prints the usage and exits 2, as before.
- **Command**: `vp64helper.exe report [--config <config.ini>] [--options <vpproxy.ini>] [--vp64-options <VP64Options.ini>] [--no-ui]`
  from the patch's folder. `--no-ui` opens nothing and prints `open: explorer /select,<zip>` (the tests; COMMON
  rule 14). Exit 0 done; 1 the folder, `report.txt` or the zip could not be written; 2 usage (`--report`, `--pid` or a
  `--no-ui-choice` with `report` are usage errors).
- **Installer**: the finished page (`tools/installer/patch64.iss` `DiagReportText`) names both ways and the folder;
  `tools/installer/README.md` "Where players find the reports". No Start-menu shortcut: the installer has none
  (`DisableProgramGroupPage=yes`, no `[Icons]`, `Uninstallable=no`), and one would need its own removal step in
  `install.iss` and the removal tests; the double-click covers the same need. `docs/INSTALL.md` (the player's page) is
  not changed by 0861 (outside its touches): a follow-up line there should name the double-click.

## 3. What it writes [C, tested 2026-11-28]

`<folder of config.ini>\VP64\reports\<yyyymmdd-hhmmss>-diagnostic[-n]\` (the error reports' root, so the removal's
`/REMOVELOGS=1` deletes both kinds and players look in one place; the `-diagnostic` suffix keeps the name apart from
an error report of the same second) and the same files in `<that folder>.zip` beside it: a stored zip (no
compression: the helper has no compression library and its imports stay kernel32, user32, gdi32, shell32), UTF-8
names (flag bit 11), CRC-32 per entry; Python's `zipfile.testzip()` reads it back clean. GitHub issues take a `.zip`,
not a folder.

| File | Source | Rule that finds it |
|---|---|---|
| `report.txt` | made here | sections `[patch]` (the helper's path, the newest run's `vpproxy.log` first line = the proxy's build id, the x64 folder), `[switch]` (what `vp64helper status` reads: config.ini off/on/partial and the keys that differ, VP64Options.ini's state and ServerRenderer, vpproxy.ini `mode`/`failed`), `[runs]` (the run root and why, the run attached, up to 10 run names newest first, the composite log's path), `[system]`, `[attachments]`, `[not attached]` (each file that could not be read, with the Windows error), `[server minidump]` (named, never copied), `[left out]` |
| `vpproxy.ini` | `--options`, else beside the helper | as the other verbs |
| `VP64Options.ini` | `--vp64-options`, else `cfgini::OptionsIniPath` (VP64_OPTIONS, else beside config.ini) | as the other verbs |
| `GraphicsSettingsDX11.ini` | beside config.ini | the EXE's own file |
| `manifest.json` | `<x64 dir>\manifest.json`; x64 dir = `x64_dir=` of vpproxy.ini resolved against the helper's folder, else `VP64` | `proxy_rt_logic.cpp` ParseSettings |
| `shell_composite.log` | `<player>\Logs\shell_composite.log`, player = the folder before the last `MODS` of `<helper dir>\shell_composite.dll`, or config.ini's folder when an `Assets\DLC` pair is on the path; else beside the helper | `proxy_shell.cpp` OutDirFor (the proxy sets VPSHELL_OUT_DIR so) |
| `shell_composite.<x>.log` | the newest `shell_composite.*.log` in the same folder, only when it was written after `shell_composite.log`: a process whose rename of the older log was refused writes `shell_composite.<pid>.log` (ticket 0385); older kept logs (`shell_composite.<stamp>.log`) are not attached | `shell_composite.cpp` PrepareDefaultLog |
| every `*.log`, `*.txt` of the newest run folder (at most 40) | `run_root=` of vpproxy.ini, else `<player>\Logs\VP64\run` by the same player rule applied to `<x64 dir>\run`, else `<x64 dir>\run`; the newest run = the last by name among names of the form `<8 digits>-<6 digits>-<pid>-<n>` (they start with the time) | `proxy_rt.cpp` MakeRunFolder, `proxy_rt_logic.cpp` UserLogsDir, IsRunFolderName |
| `vpproxy-outside-run.log` | `<player>\Logs\VP64\vpproxy.log` (a boot without a run folder: mode=off) | `proxy_rt.cpp` OpenLog |
| `vpproxy-log-key.log` | `log=` of vpproxy.ini | `proxy_rt.cpp` OpenLog |

A file up to 256 KB is copied whole; a larger one keeps its first 64 KB and its last 192 KB, each cut at a line
start, with one line between them naming the bytes left out (the start of a log holds the build and set-up lines,
e.g. the overlay tap's description at the first load, its end the last frames and the pacing totals). The error
report keeps only a 64 KB tail of each log (`kTailBytes`). A name already taken in the folder gets `<n>-` in front.

**Privacy** (the error report's rules, D119/D122: reports go to public issues): every text, `report.txt` included,
goes through `ScrubText`, a copy of `ProxyReport::Scrub` in the same order (the profile folder in UTF-8 and ANSI, with
either separator and JSON's doubled backslashes, becomes `%USERPROFILE%`; USERNAME, COMPUTERNAME, USERDOMAIN as whole
words become `<user>` / `<computer>`; a SteamID64 becomes `<steamid>`). The helper does not link the proxy's sources
(`build_proxy.py` step 5b compiles two files), so the scrub is a copy; a change to one must go to the other (both
files name each other). Never read or copied: saves, config.ini itself (its patch keys are summed up under
`[switch]`), the run folder's `db\` and any other subfolder, `*.dmp` (named with its size only), the EXE's own logs.
The [system] lines are `SystemText`'s without the EXE-process lines (address space, the process's memory): the helper
is not the EXE.

## 4. An in-game key: not worth it now (decided 2026-11-28, from the error report's code) [C]

`ProxyReport::Write` runs inside the EXE (the proxy DLL) and its `Input` is filled by the boot and failure paths of
`proxy_rt.cpp`, `proxy_pacing.cpp`, `proxy_route_s.cpp` and others. A key in the game could call it with an
"on-demand" stage and would add what only the running EXE knows: the SHA-256 lines of the DLLs and server.exe, the
`[session]` masks, the `[exe]` build line, the `[mods]` list from the mods database, and the live process's memory and
address-space lines. Against it:

1. The problems the report is for are in the logs after the game: a wrong picture's cause is in
   `shell_composite.log` and the server's logs, a stutter's numbers in the pacing lines, and the pacing totals are
   written only at the process's end (ticket 0697). A mid-game report would miss them.
2. A key needs an input path in the EXE (the proxy's keyboard hook work, ticket 0720, is about the EXE's own hook),
   a binding that does not clash with the game's or EUI's keys, and words for the player; or an in-game button, which
   is front-end Lua outside the patch's DLL path.
3. Writing a megabyte of copies on the game's thread during a stutter adds a hitch to what the player reports.
4. The extra sections are mostly in `vpproxy.log` already (the boot lines name the pack check, the purity check and
   the build id), which the helper's report carries.

Revisit when a report case needs the live process state (memory, address space): the cheapest form is then a Lua
channel command or key that calls `ProxyReport::Write` with stage `on-demand`, proxy-side, in its own ticket.

## 5. The error report and the two files (acceptance 2 of 0861)

The error report's `shell_composite.log` tail and a whole copy of `GraphicsSettingsDX11.ini` go into
`proxy_report.cpp` (one place for every caller) by ticket 0858 (impl-0858b, branch `task-0858-fix`), on MC-B's word
of 2026-11-28 (#20450/#20453): 0861 does not touch that file. Until 0858 merges, an error report lacks both; the
diagnostic report carries both.

## 6. Tests [L, 2026-11-28, workstation]

`python -I proxy/tools/test_vp64helper.py --scratch C:/c5-64bit-work/0861/scratch3 --asan` -> `test_vp64helper:
517/517 checks passed` (under 2 min with `--asan`). 28 checks per build are the report's: two layouts,
MODS and the modpack form, under a fake `%USERPROFILE%` with fake user and computer names and a SteamID64 planted in
the logs and settings; the zip against the folder byte for byte; the files present and left out (an older run, a
folder that is not a run, an older kept composite log, the dump, a save, the run's database); a newer
`shell_composite.<pid>.log`; no name, id or profile path in any file; the head-and-tail cut; report.txt's sections; a
second report's own folder and a missing file under `[not attached]`; three usage errors. The ASan build runs every
case with no AddressSanitizer report; the build step (`build_proxy.py` step 5b) checks the imports stay kernel32,
user32, gdi32, shell32. The installer: `test_installer.py -k test_finished_page` passes (the i3 fixture build with the
new paragraph), and a scratch check of the same fixture's finished page found the new paragraph's words.
Not verified: the double-click's message boxes and the Explorer call (no window on the workstation, COMMON rule 14),
and a report on a real player install.

## 7. The HAGS line in both reports (ticket 0869, 2026-11-28)

*impl-0869 (account B), branch `task-0869-hags-line`. Code: `proxy/src/proxy_hags.h` (header only), called at the end
of `proxy_report.cpp` SystemText (the error report) and of `vp64helper.cpp` SystemLines (this report).*

**Why.** lead-0686's request of 2026-11-28 (D303): the product's ring hand-over waits on a cross-process GPU fence that
the OS GPU scheduler resolves, and Hardware-accelerated GPU scheduling (HAGS) changes that scheduler; every frame-rate
report with the 5x slowdown so far is on AMD. A report without the HAGS state cannot be read against it. Changing HAGS
is a system setting plus a restart of Windows, which agents never do (AGENTS.md section 4); reading it is harmless.

**What is read [C, the code and its tests].** `HKLM\SYSTEM\CurrentControlSet\Control\GraphicsDrivers`, value
`HwSchMode` (REG_DWORD), the value the Settings switch "Hardware-accelerated GPU scheduling" (System > Display >
Graphics) writes: absent = the OS and driver default, 1 = off, 2 = on. The key is opened with `KEY_QUERY_VALUE` only
(a standard user may read it; no administrator rights, nothing written). The meaning of 1 and 2 is Microsoft's
documented one `[I]` (not checked against a Windows source here). WOW64 does not redirect `HKLM\SYSTEM`, so the 32-bit
EXE and the 32-bit helper read the same value as a 64-bit process `[I]`.

**The line** (last line of `[system]`, after the display lines, in both reports):
```
gpu scheduling (HAGS): <state>; HKLM\SYSTEM\CurrentControlSet\Control\GraphicsDrivers, as set (in effect after a restart of Windows)
```
`<state>` is one of: `HwSchMode absent = the OS and driver default` (no value, or no key); `HwSchMode 1 = off`;
`HwSchMode 2 = on`; `HwSchMode <n> = not a value Windows documents (1 off, 2 on)`; `HwSchMode not a DWORD (type <t>,
<b> bytes)` (also a value longer than 4 bytes, ERROR_MORE_DATA); `not readable (the key's open: error <e>)`;
`not readable (HwSchMode: error <e>)`; `not readable (advapi32 not available)`.

**Reading a report against it.** The value is the setting as stored, not proof that the scheduler runs in that mode:
a change takes effect only after a restart of Windows, and a GPU or driver without HAGS support runs without it
whatever the value says. "Absent" is common: Windows writes the value only once the player moves the switch, and the
default then depends on the Windows version and the driver. If a report case needs the mode in effect, the next step
is `D3DKMTQueryAdapterInfo` with `KMTQAITYPE_WDDM_2_7_CAPS` (fields `HwSchSupported`, `HwSchEnabled`) from gdi32 by
name; not done by 0869 (outside its acceptance) `[I]`.

**Tests [L, 2026-11-28, workstation].** `proxy/tools/rt_tests/session_unit.cpp` TestHags (run by
`python -I proxy/tools/test_proxy_session.py`): a fake registry for the three values of the acceptance (absent, 1, 2),
the key, value name and access asked for (HKLM, the GraphicsDrivers key, `KEY_QUERY_VALUE` only) and the key closed;
negatives: no key, the open refused, the query refused, a string value, a value longer than a DWORD, the values 0 and 3,
no advapi32; and SystemText on the real registry has exactly one such line, last *(2026-11-28, ticket 0877: no longer last: the two overlay lines of section 8 follow it; the check now asks for them right after it)*. `proxy/tools/test_vp64helper.py`
(report cases): report.txt holds one HAGS line of a known form under `[system]`. Results (2026-11-28 14:30):
`test_proxy_session.py --only unit --asan` 15/15 (session_unit 177/177 in the clang-cl -m32 build and under MSVC
ASan, no AddressSanitizer report); `test_vp64helper.py --asan` 533/533, the helper's imports still kernel32, user32,
gdi32, shell32. The workstation's value: `HwSchMode absent = the OS and driver default` `[L]`. Evidence:
`proxy/evidence/0869/acceptance0869.txt`. Not verified: the full proxy DLL build (`build_proxy.py`), an error report
from a real failure, a machine with the value 1 or 2 (only the fake).

## 8. Overlays in both reports and in `vp64helper status` (ticket 0877, 2026-11-28)

Fork issue #14's grey world was RivaTuner Statistics Server (RTSS) hooking the game's Present
(`../05-graphics-composition/hooks-overlays-and-ceg.md` section 7). Neither report could name it: the helper's report
showed only the compositor's raw hook bytes. Now, from `shell/common/vp_overlays.h` (no path in any line):

- **The error report** (`proxy/src/proxy_report.cpp` SystemText, in the EXE) and **the server's report**
  (`server/src/remote/srv_exe_crash.cpp` SystemText): after the HAGS line, `overlays in this process (the EXE)` /
  `(server.exe): <modules or "none of the known ones">` and `overlay programs running: <programs or "none of the known
  ones">`.
- **server.log** at kRt_Boot: `overlay: in server.exe: ...` and `overlay: in the EXE (pid N): ...` (the EXE's modules
  through a module snapshot of its pid), and the LOUD line when RTSS is in either.
- **`vp64helper status`**: `status: overlay programs running: ...`, one `status: last game (shell_composite.log): <line>`
  per distinct `LOUD: overlay` line of the last game's compositor log (at most 4; the compositor writes them once 0866
  has merged and the shell part of 0877 is in), and one `status: WARNING: ...` naming RTSS with the way out. The exit
  code stays the switch's.
- **`vp64helper report`**: the programs line in `[system]`, then `overlay lines of the last game (shell_composite.log):
  <n or none>` with the lines, and the same WARNING; it is also said to the player first (after 0872's grey-world
  warning), in the message box and the console lines.

The player's message: "RivaTuner Statistics Server (RTSS) is running: with it the 64-bit patch's world stays grey.
Close RivaTuner Statistics Server (and MSI Afterburner, which starts it) before you start the game, or set RTSS's
Application detection level to None for CivilizationV_DX11.exe and server.exe." (from the compositor's line instead:
"In the last game RivaTuner Statistics Server (RTSS) or another overlay was hooked into the game ..."). The RTSS
setting is the product's per-program switch, from its documentation, not tried `[I]`.

**Tests [L, 2026-11-28, workstation].** `proxy/tools/rt_tests/session_unit.cpp` TestOverlays (through
`test_proxy_session.py --only unit`): the tables (RTSS grave in any case, the Steam overlay not), Describe and the LOUD
text, the jump decoding with the bytes of the player's report (E9 to 0x0AE56570 and 0x70ED004A), EB, FF 25 through a
reader, push/ret, an unhooked prologue; live: this process has none, a stand-in `RTSSHooks.dll` (a copy of the test
program mapped with `DONT_RESOLVE_DLL_REFERENCES`, nothing run) is found by GetModuleHandleW and by the snapshot and
gone after FreeLibrary, a pid that does not exist gives its error. `proxy/tools/test_vp64helper.py` overlay cases: no
warning on the workstation, a copy of Windows' PING.EXE named `RTSS.exe` running for a few seconds named in status
and report with one WARNING each, not named once it ended, the compositor's LOUD line shown once (repeats folded) with
its warning, the report's section and no fake user name. `server/tests/remote/test_exe_crash_report.py` and
`test_dll_fatal_report.py` (part 1, the unit): both server.log lines and both SystemText lines, the 64-bit unit reading
its 32-bit stand-in EXE's modules without an error. Results: session_unit 201/201 (and under `--asan`: 15/15, no
AddressSanitizer report), test_vp64helper 295/295 (585/585 with `--asan`), test_exe_crash_report 108/108,
test_dll_fatal_report 45/45. Evidence: `server/evidence/0877/`. Not verified: the full proxy DLL and server.exe builds
(`build_proxy.py`, `build_server.py`; the changed files compiled by the tests' own builders), real RTSS (never run on
our machines), the compositor's part (waits for 0866).
