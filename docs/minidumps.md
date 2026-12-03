# Minidump Guide

A minidump (crash dump) is a diagnostic file that captures the state of the game when an unhandled exception occurs. This guide explains how to generate, locate, and analyze minidumps to help diagnose crashes in the Community Patch DLL.

## Table of Contents
- [What are Minidumps?](#what-are-minidumps)
- [When are Minidumps Generated?](#when-are-minidumps-generated)
- [Locating Minidump Files](#locating-minidump-files)
  - [Choosing a Different Folder](#choosing-a-different-folder)
- [Filename Format](#filename-format)
- [Version String Format](#version-string-format)
- [Obtaining Symbol Files (PDB)](#obtaining-symbol-files-pdb)
- [Analyzing Minidumps](#analyzing-minidumps)
  - [Using Visual Studio](#using-visual-studio)
  - [Using WinDbg](#using-windbg)
- [Submitting Minidumps](#submitting-minidumps)
- [Disabling Minidumps](#disabling-minidumps)
- [Keeping the logs of earlier games](#keeping-the-logs-of-earlier-games)
- [Additional Resources](#additional-resources)

## What are Minidumps?

Minidumps are diagnostic files containing a snapshot of the game's process memory at the moment a crash occurred. They include:
- Thread call stacks (showing the sequence of function calls)
- Function parameters and local variables
- CPU register states
- Exception information
- Version and build information

Minidumps can be shared with developers to help diagnose crashes that occurred on another machine, making them invaluable for bug reports.

## When are Minidumps Generated?

Minidumps are automatically generated when the game encounters an unhandled exception (crash) if the minidump feature is enabled in the DLL. The feature is enabled by default in both Debug and Release builds.

**Types of Minidumps:**
- **Debug builds:** Create comprehensive dumps with 11 minidump flags including full memory, handles, thread info, auxiliary state, and more (~100MB-1GB+)
- **Release builds:** Create detailed dumps with 8 minidump flags including thread info, handles, unloaded modules, and private memory, but without full memory (~1-20MB)

**Technical Details:**
- The DLL uses runtime loading of `dbghelp.dll` from `C:\Windows\System32\` to ensure access to the latest minidump capabilities (version 10.x) rather than the older version (6.11) shipped with the game
- Version information and dbghelp.dll version are embedded in the minidump's user stream for diagnostics

## Locating Minidump Files

Everything a crash report needs is written to one folder, `crashlogs`, inside the game's installation directory (next to `CivilizationV.exe`):

- `CvMiniDump_*.dmp` - the minidumps
- `crashes.log` - one entry per crash: exception, crash class, memory state and a stack excerpt
- `CvAssert.log` - every failed ASSERT and PRECONDITION; it only exists once one has fired. A crash classed as "Deliberate stop: a failed ASSERT/PRECONDITION" names the failed check here.

**Typical locations:**
- **Steam:** `C:\Program Files (x86)\Steam\steamapps\common\Sid Meier's Civilization V\crashlogs\`
- **Non-Steam:** `C:\Program Files (x86)\2K Games\Sid Meier's Civilization V\crashlogs\`

Zip the whole `crashlogs` folder for a bug report. `CvAssert.log` is opened only while an entry is written, so the folder can be copied while the game is still running.

### Choosing a Different Folder

If the installation directory is not writable (for example under `Program Files` without administrator rights), or to keep the reports of several profiles apart, move all three files together with a `CrashLogPath` entry in your `config.ini` in `Documents\My Games\Sid Meier's Civilization 5\`:

```ini
[Vox Populi]
CrashLogPath = D:\Civ5 crash reports
```

For scripted runs, the environment variable `VP_CRASHLOG_PATH` does the same and takes precedence over `config.ini`. The setting is read once at game start:

- It must be an absolute path (`D:\...` or `\\server\share\...`) of at most 150 characters. Missing folders are created at game start.
- It may only use characters of the Windows system code page (the "language for non-Unicode programs"), because the crash handler writes with ANSI file names. Most Latin-alphabet paths are fine; use a plain path if yours contains other scripts.
- If the value is unusable (relative, too long, unrepresentable, or the folder cannot be created or written to), the default `crashlogs` folder is used instead, so a bad setting never costs a crash report. `crashes.log` then explains it, e.g. `Crash log folder: crashlogs (config.ini [Vox Populi] CrashLogPath ignored: not an absolute path)`. A working override is recorded the same way: `Crash log folder: D:\Civ5 crash reports (from config.ini [Vox Populi] CrashLogPath)`.
- The `nodumps.please` / `nopopups.please` markers below always stay in the installation's `crashlogs` folder.

## Filename Format

Minidump filenames follow this format:

```
CvMiniDump_YYYYMMDD_HHMMSS_<version>_<buildtype>.dmp
```

**Examples:**
```
CvMiniDump_20260111_143025_5.1-0-gb44ce57d_Release.dmp
CvMiniDump_20260111_143025_5.1-3-gabc123d_Debug.dmp
CvMiniDump_20260111_143025_No-Tag_abc123d_Debug.dmp
```

**Components:**
- `YYYYMMDD`: Date (Year, Month, Day)
- `HHMMSS`: Time (Hour, Minute, Second)
- `<version>`: DLL version identifier (see [Version String Format](#version-string-format) below)
- `<buildtype>`: Either "Debug" or "Release"

**Version Identifier Formats:**
- `5.1-0-gb44ce57d` - Built exactly on release tag Release-5.1 (0 commits after tag, at commit b44ce57d)
- `5.1-3-gabc123d` - Built 3 commits after Release-5.1 at commit abc123d (git describe --long format)
- `No-Tag_abc123d` - Built when no release tags exist in repository (at commit abc123d)

**Note:** The version identifier always includes the commit hash (even on exact tags) to ensure precise version tracking and prevent ambiguity when debugging crashes. The "Clean" or "Dirty" status (indicating uncommitted changes) is recorded in the minidump's internal user stream but does not appear in the filename.

This naming helps identify when the crash occurred and which exact version of the DLL was running.

## Version String Format

The DLL embeds version information that appears in both the filename and the minidump's user stream. This version string uses standard git describe format to provide precise version tracking.

**Format Pattern:**
```
Release-<version>[-<distance>-g<commit>] <status>
```

**Version String Examples:**

| Version String | Meaning |
|----------------|---------|
| `Release-5.1-0-gb44ce57d Clean` | Built exactly on Release-5.1 tag (0 commits after tag, at commit b44ce57d) |
| `Release-5.1-0-gb44ce57d Dirty` | Built on Release-5.1 tag with uncommitted changes at commit b44ce57d |
| `Release-5.1-3-gabc123d Clean` | Built 3 commits after Release-5.1 at commit abc123d |
| `Release-5.1-3-gabc123d Dirty` | Built 3 commits after Release-5.1 with local changes at commit abc123d |
| `No-Tag abc123d Clean` | Built when no release tags exist in repository |

**Understanding Git Describe Format:**

The format `Release-5.1-3-gabc123d` breaks down as:
- `Release-5.1` - Most recent release tag
- `-3-` - Number of commits since that tag
- `g` - Prefix indicating git hash follows
- `abc123d` - Abbreviated commit hash (7-9 characters)

This allows developers to immediately know:
1. Which release the build is based on
2. How many commits ahead it is (hotfixes, patches)
3. The exact commit for reproducing the issue

**Status Indicators:**
- `Clean` - No uncommitted changes when built
- `Dirty` - Had uncommitted modifications when built

**Where to Find Version Info:**
1. **Minidump filename** - Version appears in the filename itself
2. **Minidump user stream** - Full version string embedded in the dump
3. **Game log** - Printed at startup: `"Gamecore was built from git version Release-5.1-3-gabc123d Clean"`
4. **WinDbg output** - Visible when analyzing the dump with `!analyze -v`

## Obtaining Symbol Files (PDB)

Symbol files (`.pdb`) are essential for meaningful minidump analysis. Without matching PDB files, you'll only see raw memory addresses instead of function names, source files, and line numbers.

**Where to find PDB files:**

| Source | Contains | How to Get |
|--------|----------|------------|
| **Debug.zip** (GitHub Release) | Release and Debug DLL+PDB for Standard and 43 Civ variants | Download from the [Releases page](https://github.com/LoneGazebo/Community-Patch-DLL/releases). The `Release/` subfolder has the PDB matching the installer DLL. |
| **CI Artifacts** | Release and Debug DLL+PDB for Clang and MSVC builds | Download from the GitHub Actions build for the specific commit (e.g. `VP_Clang_Release_*`). Note: CI artifacts are built from the final tagged commit and may not match the DLL shipped in the installer (see below). |
| **Local Build** | PDB for your build | `BuildOutput\Release\` (MSVC) or `clang-output\Release\` (Clang) after building |

**Important:** The PDB must match the exact DLL binary. For analyzing user crash dumps, always use the PDB from **Debug.zip** — it was built alongside the installer DLL and has a matching PDB signature. CI artifacts are built from the tagged commit after the installer is packaged, so their PDB signatures will not match the shipped DLL.

## Analyzing Minidumps

### Using Visual Studio

Visual Studio can open and analyze minidump files.

**Steps:**
1. Open Visual Studio (2008, 2013, 2019, or 2022)
2. File → Open → File and select the `.dmp` file
3. Click "Debug with Native Only" (or similar option)
4. Visual Studio will attempt to load symbols and show the call stack
5. Examine the **Call Stack** window to see where the crash occurred
6. Use the **Autos** or **Locals** windows to inspect variable values

**If symbols aren't loading automatically**, set the symbol path:
- Debug → Options → Debugging → Symbols
- Add the folder containing the matching `CvGameCore_Expansion2.pdb` from Debug.zip (see [Obtaining Symbol Files](#obtaining-symbol-files-pdb) above)

### Using WinDbg

WinDbg is a more powerful alternative that can analyze dumps even when Visual Studio cannot. It's particularly useful for Release builds.

**Download:**
- Windows 10/11: [WinDbg Preview from Microsoft Store](https://aka.ms/windbg)
- Older Windows: [Windows SDK](https://developer.microsoft.com/windows/downloads/windows-sdk/)

**Basic Analysis Steps:**

1. **Open the minidump in WinDbg**
   - Launch WinDbg
   - Press `Ctrl+D` or File → Open Dump File
   - Select your `.dmp` file

2. **Set the symbol path** (if you have the matching PDB file)
   ```
   .sympath C:\path\to\VP\BuildOutput\Release
   ```
   Replace with the path where your PDB file is located.

3. **Reload symbols**
   ```
   !sym noisy
   .reload /i
   ```
   The `/i` flag forces loading even if there are minor mismatches.

4. **Display the exception context**
   ```
   .ecxr
   ```
   This loads the register state at the time of the exception.

5. **View the call stack**
   ```
   k
   ```
   This displays the function call stack showing where the crash occurred.

**Example Output:**
```
0:000> k
ChildEBP RetAddr
0019f530 64b28588 CvGameCore_Expansion2!CvPlayer::GetCity+0x42
0019f750 64b28876 CvGameCore_Expansion2!CvDiplomacyAI::DoUpdateOpinion+0x128
0019f77c 64b2a0f6 CvGameCore_Expansion2!CvGame::update+0xa6
```

The call stack shows:
- Function names
- Source file locations (if symbols are loaded)
- Line numbers (if available)
- Memory addresses

**Common Commands:**
- `k` - Display call stack
- `kb` - Display call stack with parameters
- `kn` - Display call stack with frame numbers
- `.exr -1` - Display exception record
- `r` - Show register values
- `lm` - List loaded modules
- `!analyze -v` - Automated crash analysis (verbose)

**Advanced Example Workflow:**

If the initial exception context shows internal Windows functions, you may need to find the original exception in the call stack:

```
0:000> .cxr
0:000> kb
```

Look for `ntdll!KiUserExceptionDispatcher` in the stack - the frame below it usually contains the context record address for the original exception.

```
10 0019ef18 0067ff41 0019ef30 0019ef80 0019ef30 ntdll!KiUserExceptionDispatcher+0xf
```

Use the context record address (third parameter, `0019ef80` in this example):

```
0:000> .cxr 0019ef80
```

Then examine the exception:

```
0:000> .exr 0019ef30
ExceptionAddress: 0067ff41 (CvGameCore_Expansion2!CvPlayer::GetCity+0x42)
   ExceptionCode: c0000005 (Access violation)
  ExceptionFlags: 00000000
NumberParameters: 2
   Parameter[0]: 00000000
   Parameter[1]: 00000000
Attempt to read from address 00000000
```

This shows an access violation trying to read from a null pointer at `CvPlayer::GetCity`.

## Submitting Minidumps

When reporting a crash:

1. **Locate the `crashlogs` folder** (see [Locating Minidump Files](#locating-minidump-files))
2. **Zip the folder** - the minidump, `crashes.log` and `CvAssert.log` together; minidumps compress very well (use `.zip` format for GitHub compatibility)
3. **Note the exact version** you were running
4. **Describe what you were doing** when the crash occurred
5. **Attach to your bug report** on the forum or GitHub
6. **Zip your Logs folder** from `My Games\Sid Meier's Civilization 5\Logs` and include it as well
   - See [DEVELOPMENT.md](../DEVELOPMENT.md#to-enable-logging-for-bug-reports) for how to enable logging
   - The game empties the Logs folder when it starts. If you started it again after the crash, zip the crashed game's folder in `LogsArchive` instead (only there with `KeepLogs` set, see below); `crashes.log` names it in a `Logs copied to:` line

**Important:**
- Debug dumps can be very large (100MB-1GB+) - check if developers need Debug or Release dump
- Release dumps are usually sufficient for initial investigation
- Always zip your Logs folder separately and attach it along with the minidump

## Disabling Minidumps

Minidumps are always ON by default. If you need to disable them (not recommended for debugging), there are two ways:

**At runtime (players, no rebuild needed):**

Create an empty file named `nodumps.please` inside the `crashlogs` folder in the Civilization V installation directory (next to `CivilizationV.exe`):

```
<Civ5 install dir>\crashlogs\nodumps.please
```

The marker is read once at game start. While present, no dumps are written, the emergency memory reserve is not held, and `crashes.log` records `Minidump: Disabled by user (crashlogs\nodumps.please)` for any crash. Delete the file to re-enable minidumps.

There is also `crashlogs\nopopups.please`, which suppresses all error dialogs (asserts are auto-ignored, crash and precondition popups are skipped) for unattended or autoplay sessions. Logging (`CvAssert.log`, `crashes.log`) and minidump creation are unaffected by this marker.

The marker files apply to one installation (they are not moved by `CrashLogPath`). To opt out per user instead, add a section to your `config.ini` in `Documents\My Games\Sid Meier's Civilization 5\`:

```ini
[Vox Populi]
; Set to 0 to skip minidump creation on crashes
CrashMiniDumps = 0
; Set to 0 to suppress error dialogs (asserts, crash and precondition popups)
ErrorPopups = 0
```

Both keys default to 1. The game keeps this section when it saves `config.ini`. The DLL only reads the file, so edit it while the game is closed. For scripted runs, the environment variables `VP_CRASH_MINIDUMPS=0` and `VP_ERROR_POPUPS=0` do the same. Any one source (marker file, `config.ini` key or environment variable) disables the feature, and `crashes.log` names the source, e.g. `Minidump: Disabled by user (config.ini [Vox Populi] CrashMiniDumps = 0)`.

**At build time (developers):**

Define `DISABLE_MINIDUMP` in the project's preprocessor definitions (mirrors `DISABLE_CVASSERT`) and rebuild the DLL. This compiles out the minidump machinery entirely; `crashes.log` is still written on crashes and reports `DLL was built without minidump support!`.

**Note:** If you disable minidumps at build time, also set `GenerateDebugInfo=No` in the linker settings to reduce DLL size.

**Build-Time Version Generation:**

The version identifier is generated by running `update_commit_id.bat` (or `.sh`) before compilation, which:
1. Runs `git describe --tags --long HEAD` to get version info (the `--long` flag ensures commit hash is always included, even on exact tags)
2. Checks for uncommitted changes (Clean vs Dirty)
3. Writes to `commit_id.inc` which is included at compile time
4. Results in `CURRENT_GAMECORE_VERSION` constant embedded in the DLL

**Why `--long`?** This ensures every build has a commit hash in the version string, even when built on an exact release tag. This prevents ambiguity when debugging crashes and ensures minidump filenames are always unique and traceable to exact commits.

**For Developers:**

If you're modifying the minidump system:
- Review SDK 7.0A compatibility in [`CvGameCoreDLLUtil/include/CvGlobals.h`](../CvGameCoreDLLUtil/include/CvGlobals.h) for flag definitions
- Check release tagging instructions in [`NEW RELEASE INSTRUCTIONS.txt`](../NEW%20RELEASE%20INSTRUCTIONS.txt)
- Ensure dbghelp.dll version compatibility when adding new minidump flags

## Keeping the logs of earlier games

The game empties its log files every time it starts, before any mod is loaded, so the logs of a crashed game are lost once the game is started again. To keep copies, add this to the `[Vox Populi]` section of your `config.ini`:

```ini
[Vox Populi]
; Number of games whose logs are kept (0 = off, the default)
KeepLogs = 3
```

Each time the game is started, it then gets a folder `My Games\Sid Meier's Civilization 5\LogsArchive\<date and time the game was started>` with copies of its log files. They are brought up to date when the mods are loaded, at the start of every turn, when the game closes and after a crash, so a game that freezes or is closed from the Task Manager keeps everything up to its last turn. The oldest folders are deleted when the game is started again, leaving the newest `KeepLogs`. Each folder takes as much disk space as the Logs folder did (a few MB, or several hundred MB for a long game with the AI logs on). `LogsArchive` stays next to `Logs` when `CrashLogPath` or `VP_CRASHLOG_PATH` moves the crash output; after a crash, the `Logs copied to:` line in `crashes.log` names the folder.

## Additional Resources

### Documentation
- [DEVELOPMENT.md](../DEVELOPMENT.md) - How to build and debug the DLL
- [GeneralsGameCode Crashdumps Wiki](https://github.com/TheSuperHackers/GeneralsGameCode/wiki/crashdumps) - Another excellent crash dump guide
- [Original Minidump Workflow Guide Issue](https://github.com/LoneGazebo/Community-Patch-DLL/issues/6459)

### External References
- [Effective Minidumps](http://www.debuginfo.com/articles/effminidumps.html) - Technical article on minidump types
- [WinDbg Cheat Sheet](https://github.com/repnz/windbg-cheat-sheet) - Quick reference for WinDbg commands

### Tools
- [WinDbg Preview](https://aka.ms/windbg) - Modern debugging tool from Microsoft
- [Visual Studio](https://visualstudio.microsoft.com/) - IDE with integrated debugging

---