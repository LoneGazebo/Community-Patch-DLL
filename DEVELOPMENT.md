## How can I build the GameCoreDLL

* Install the git command line client and make sure it's in your path (it is needed for a pre-build script to run).
* Clone the repo. The Visual Studio solution file `VoxPopuli_vs2013.sln` is included in the repository folder
* Significant portions of the mods are Lua / SQL / XML files. Those can be modified without rebuilding the game core
* You need both **Visual C++ 2008 SP1** and **Visual C++ 2010 SP1** installed to build with the v90 toolset
  * See the [Build Toolchain Guide](docs/build-toolchain.md) for detailed information on:
    * Why both versions are required (compiler vs MSBuild integration)
    * Archived download links for the installers
    * Installation order and troubleshooting
  * It is possible to use a recent IDE like Visual Studio 2022 Community as your development environment
* If prompted on loading the solution file whether you want to retarget projects, select "No Upgrade" for both options and continue
* If you encounter an "unexpected precompiler header error", install [this hotfix](http://thehotfixshare.net/board/index.php?autocom=downloads&showfile=11640)
* A tutorial with visual aids has been posted [here](https://forums.civfanatics.com/threads/how-to-compile-the-vox-populi-dll.665916/), courtesy of ASCII Guy
* To build the 43 Civ version of the DLL:
  * Open the file `Community-Patch-DLL\CvGameCoreDLLUtil\include\CustomModsGlobal.h`
  * Remove everything **before** the `#` in this line: `// #define MOD_GLOBAL_MAX_MAJOR_CIVS (43)`
  * Save the file.
* Release builds use Whole Program Optimization: after pass 1 the linker generates all the code on one core, which takes several minutes while link.exe grows to about 700 MB. That is normal, so let it finish; there is no need to turn Whole Program Optimization off (the released DLL is built with it).
  * If link.exe instead stays at about 190 MB with no CPU use, see [Build hangs at end of pass 1](docs/build-toolchain.md#build-hangs-at-end-of-pass-1-release-builds)
* If the compiler stops responding at the end of pass 2, try deleting the hidden .vs folder as well as the BuildOutput/BuildTemp folders in the project directory, then reopening the solution file.
* There are also clang-based build scripts available (`build_vp_clang.py` for local dev, `build_vp_clang_sdk.py` for CI). See the [Build Toolchain Guide](docs/build-toolchain.md#alternative-clang-build) for details.

**Note for contributors:** Please verify your changes compile without new warnings in both MSVC and clang builds before submitting a PR. CI runs both compilers.

## How do I add, remove, rename or move a source file

The DLL's `.cpp` and `.h` files are listed by hand in every Visual Studio project and filters file under `CvGameCoreDLL_Expansion2/` (`VoxPopuli.vcxproj` and the older `CvGameCoreDLL_Expansion2*.vcxproj` projects) and in the `CPP` list of `build_vp_clang.py` and `build_vp_clang_sdk.py`. `scripts/dll_source_files.py` (Python 3, no packages needed) changes all of them in one step, so no build is left behind:

```
python scripts/dll_source_files.py add    CvFoo.cpp [--create]
python scripts/dll_source_files.py remove CvFoo.cpp [--delete]
python scripts/dll_source_files.py rename CvFoo.cpp CvBar.cpp
python scripts/dll_source_files.py move   CvFoo.cpp Lua
python scripts/dll_source_files.py check  [--place VoxPopuli --place build_vp]
```

* Paths are relative to `CvGameCoreDLL_Expansion2`. A `.cpp` also covers the `.h` of the same name next to it (`--no-header` to leave it alone); a `.h` path covers that header only.
* `add` needs the file on disk (`--create` makes an empty `.cpp` and `.h`). `remove` keeps the files unless `--delete` is given. `rename` and `move` also move the files (with `git mv` when they are tracked). The script does not edit `#include` lines: after a rename or move it lists the files that still include the old header.
* New entries go in sorted position next to the files of the same folder and copy the layout most entries of that file already use (the per-file precompiled header settings of `VoxPopuli.vcxproj`, the filter of the folder in the `.filters` files; `--filter NAME` picks another filter). Line endings, encoding and the order of the other entries are kept.
* Every command takes `--dry-run`, which prints the changes as a diff and writes nothing.
* `check` lists every source file that is listed in one place and missing from another, listed twice, or listed but no longer on disk, and exits with 1 if there is any. `--place` limits it to the files you build with. Running `add` for a file that is already listed in some places adds it only where it is missing.
* The 64-bit build in `64bit/`, where that folder is present, compiles the same `CPP` list; a rename or move also updates the file column of its warning baseline `64bit/tools/x64-dll/narrowing-baseline.tsv`.
* Tests: `python scripts/test_dll_source_files.py`.

## How do I debug this

### To enable logging (for bug reports)
[This thread](https://forums.civfanatics.com/threads/how-to-enable-logging.487482) provides a basic understanding of how logging works. See below for more details.
	
* Logs provide some useful information on AI decisions and other problems
* Logging can be enabled in `My Games\Sid Meier's Civilization V\config.ini`
* Set the following options to 1:
  * `ValidateGameDatabase`
  * `LoggingEnabled`
  * `MessageLog`
  * `AILog`
  * `AIPerfLog`
  * `BuilderAILog`
  * `PlayerAndCityAILogSplit`
* Make sure to save your changes! Enabling logging only needs to be done once every time the game is installed.
* The log files will now be written to `My Games\Sid Meier's Civilization V\Logs`
  * Place them in a `.zip` file and attach them to your bug report!

### To analyze crash dumps (minidumps)
* When the game crashes, a minidump file is automatically generated in the game directory
* Minidumps capture the state of the game at the moment of the crash
* See the [Minidump Guide](docs/minidumps.md) for detailed information on:
  * Locating and understanding minidump files
  * Analyzing dumps with Visual Studio or WinDbg
  * Submitting dumps with bug reports

### To debug the GameCoreDLL
* Use Visual Studio to build the `DEBUG` configuration of the project (as opposed to the `RELEASE` config)
* Place the generated `.dll` and `.pdb` file (from the `BuildOutput` folder) in the mods folder (Community Patch Core), replacing the dll there.
* Start Civ V and load the mod
* Make sure Visual Studio is open with the solution file loaded
* In the Visual Studio debugger menu select "Attach to process" and pick `Civilization5.exe`
* Start the game. In case it crashes the debugger will show you where and why.
  * It may be you only see an address, no code. In that case the crash is outside of the game core dll ...
  * However it may still be possible to learn something from the callstack!
* You do not have to play yourself - the FireTuner from the Civ V SDK has an autoplay feature under the Game tab, so you can lean back and watch the AI
  * You must first enable the tuner in `My Games\Sid Meier's Civilization V\config.ini` (first option)
* You can also set (conditional) breakpoints in the code to inspect the value of interesting variables.
  * It is useful to place breakpoints where bugged functions are called, as you will see the callstack leading to that function call, and the value of the variables passed to it
* Do not make changes to the code while the mod is running, this will desync the debugger
* You may encounter benign exceptions, usually soon after beginning the debugging process
  * An example of this is an error informing you that a PDB file was not found.
  * These are nothing to worry about, you only want to catch unhandled exceptions (i.e. crashes)
  * If you encounter these exceptions, uncheck the box labelled "Break when this exception is thrown"
  * Then detach the debugger and reattach it to the process to resume debugging. You may have to do this a few times

## How do I use Visual Studio 2022 Diagnostic Tools

It is possible to use available out-of-box Diagnostic Tools to measure DLL performance.
The things which you can do is profiling memory usage and profiling CPU performance.

### Profiling memory

To start with profiling memory, firstly follow the steps above to start a debug session.
When you have debug session started:
- Use Visual Studio shortcut Ctrl + T to open search bar and switch to "Feature Search".
- Type "Diagnostic Tools" to find the appropriate window.
- You will see window with graphs and with some tabs below.
- Click at "Summary" tab, press "Enable heap profiling".
- Go to "Memory Usage" tab and press "Take Snapshot" when you need to capture current
  memory allocations.
- Taken snapshot will appear below and now you are able to click there to investigate
  memory allocations. You also can click on text in "Heap Diff" column to view diff
  with previous snapshot (if any). Doing so you will easily find how much memory DLL 
  uses and find possible leaks.

How it looks like. Summary view:

![](docs/images/example-memory-profiling-1.webp)

Details view:

![](docs/images/example-memory-profiling-2.webp)

### Profiling CPU

CPU profiling will help you find the most "heavy" (in terms of time) functions. To start
with profiling CPU performance, start a debug session and open "Diagnostic Tools". Then
do the following:
- Open "Summary" tab. When you will be ready to start CPU profiling, press 
  "Record CPU profile". Time range on the graph will be colored in green if CPU 
  profiling was enabled there.
- When you finished with profiling and you want to investigate your results, switch to
  the "CPU Usage" tab, disable "Record CPU profile" button and click on text "Break All"
  to break application.
- Select the time range which you want to investigate right on graph. Use "Zoom Out" 
  button if time range does not fit. 
- Under the "Categories" uncheck "UI", "Graphics" and "Runtime".
- Under the "Threads" uncheck all threads and leave only "CivilizationV_DX11.exe thread"
  selected (you can find its' id under the "Continue" button in main toolbar).
- Under the "Settings" uncheck "Show Just My Code", leave only "Show Native Code".
- Click on "Open details ..." text and select "Modules" as current view.
- Now you can expand `cvgamecore_expansion2` and there you will notice all the data you 
  need. There you can navigate between functions, switch between different views and so 
  on.

How it looks like:

![](docs/images/example-cpu-profiling.webp)