// vp_overlays.h - ticket 0877 (fork issue #14): the overlays and graphics hookers the patch can meet, found without
// installing any of them: which known hook modules are loaded in this process, which known overlay programs are running,
// and where a function's first instruction jumps (another hooker's inline hook). Hand-written.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Why: with RivaTuner Statistics Server (RTSS) running, the world of the 64-bit patch stays grey (fork issue #14, solved
// by its reporter by closing RTSS; a CivFanatics player met the same). The compositor saw Present #0 and never another
// Present, while the EXE went on executing command lists: RTSS's hook sat on dxgi's Present before ours and took the
// Present back over our jump (research/05-graphics-composition/hooks-overlays-and-ceg.md section 7). This header lets
// the four parts that write logs and reports name it:
//   shell/composite/shell_composite.cpp  the EXE's process: one LOUD line in shell_composite.log, the hook lines
//   proxy/src/proxy_report.cpp           the error report's [system] lines (the EXE's process)
//   proxy/helper/vp64helper.cpp          `vp64helper status` and the diagnostic report's [system] lines (programs)
//   server/src/remote/srv_remote_main.cpp, srv_exe_crash.cpp   server.log / server-report.txt, the server's report
//
// Header only, included by relative path (no builder's include path changes). C++ of the helper's and the proxy's
// toolchain: VC9's headers, no C++11 library. kernel32 only, and the snapshot functions by name (no import changes).
// No path is written into a line: only a module's or a program's file name (the reports leave out the player's folders).
// The tables below are the publicly known file names of each product [I: not every one checked on a machine; RTSS's
// two names from the MC's re-scope of 0877 and the product's documentation]; nothing of any product is shipped or run.
#pragma once

#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

namespace VpOverlays
{
// grave: 1 = known to break the 64-bit patch's picture (the LOUD line); 0 = named so a report shows it
struct Known
{
	const char* file;
	const char* product;
	int grave;
};

// Modules a hooker loads into the game's (and the server's) process.
static const Known kModules[] = {
    {"RTSSHooks.dll", "RivaTuner Statistics Server (RTSS)", 1},
    {"RTSSHooks64.dll", "RivaTuner Statistics Server (RTSS)", 1},
    {"GameOverlayRenderer.dll", "Steam overlay", 0},
    {"GameOverlayRenderer64.dll", "Steam overlay", 0},
    {"DiscordHook.dll", "Discord overlay", 0},
    {"DiscordHook64.dll", "Discord overlay", 0},
    {"graphics-hook32.dll", "OBS Studio game capture", 0},
    {"graphics-hook64.dll", "OBS Studio game capture", 0},
    {"nvspcap.dll", "NVIDIA overlay (capture)", 0},
    {"nvspcap64.dll", "NVIDIA overlay (capture)", 0},
    {"EOSOVH-Win32-Shipping.dll", "Epic Games overlay", 0},
    {"EOSOVH-Win64-Shipping.dll", "Epic Games overlay", 0},
    {"SpecialK32.dll", "Special K", 0},
    {"SpecialK64.dll", "Special K", 0},
    {"ReShade32.dll", "ReShade", 0},
    {"ReShade64.dll", "ReShade", 0},
    {"fraps32.dll", "Fraps", 0},
    {"fraps64.dll", "Fraps", 0},
    {"bdcam.dll", "Bandicam", 0},
    {"bdcam64.dll", "Bandicam", 0},
    {"NahimicOSD.dll", "Nahimic (audio software) on-screen display", 0},
};

// Programs whose running is the sign of a hooker (the helper runs outside the game's process).
static const Known kPrograms[] = {
    {"RTSS.exe", "RivaTuner Statistics Server (RTSS)", 1},
    {"RTSSHooksLoader.exe", "RivaTuner Statistics Server (RTSS) hook loader", 1},
    {"RTSSHooksLoader64.exe", "RivaTuner Statistics Server (RTSS) hook loader", 1},
    {"MSIAfterburner.exe", "MSI Afterburner (often starts RTSS)", 0},
};

// Graphics DLLs that, loaded from anywhere but the Windows system folder, are a wrapper (ReShade, a DXVK build, ...).
static const char* const kWrapped[] = {"d3d11.dll", "dxgi.dll", "d3d9.dll", "d3d10.dll", "d3d10_1.dll", "d3d10core.dll"};

struct Found
{
	std::string file;     // the module's or program's file name, never its folder
	std::string product;  // what it is
	int grave;
};

inline std::string Narrow(const wchar_t* w)
{
	std::string s;
	for (; w && *w; ++w) s += (*w >= 32 && *w < 127) ? (char)*w : '?';
	return s;
}

inline const wchar_t* BaseNameW(const wchar_t* path)
{
	const wchar_t* b = path;
	for (const wchar_t* p = path; p && *p; ++p)
		if (*p == L'\\' || *p == L'/') b = p + 1;
	return b;
}

// The entry of `list` whose file is `file` (ASCII, case-insensitive), or NULL. Pure.
inline const Known* Find(const Known* list, size_t n, const char* file)
{
	for (size_t i = 0; i < n; ++i)
		if (_stricmp(list[i].file, file) == 0) return &list[i];
	return NULL;
}

inline bool AnyGrave(const std::vector<Found>& f)
{
	for (size_t i = 0; i < f.size(); ++i)
		if (f[i].grave) return true;
	return false;
}

// "RTSSHooks.dll (RivaTuner Statistics Server (RTSS); known to leave the patch's world grey), ..." or `none`. Pure.
inline std::string Describe(const std::vector<Found>& f, const char* none)
{
	if (f.empty()) return none;
	std::string s;
	for (size_t i = 0; i < f.size(); ++i)
	{
		if (i) s += ", ";
		s += f[i].file + " (" + f[i].product + (f[i].grave ? "; known to leave the patch's world grey" : "") + ")";
	}
	return s;
}

// The player-facing advice once a grave entry is found. Pure.
inline std::string Advice()
{
	return "close RivaTuner Statistics Server (and MSI Afterburner, which starts it) before you start the game, or set "
	       "RTSS's Application detection level to None for CivilizationV_DX11.exe and server.exe (fork issue #14)";
}

// ---- probes ----------------------------------------------------------------------------------------------------------
inline bool InFolder(const wchar_t* path, const wchar_t* dir)
{
	const size_t n = wcslen(dir);
	if (!n || _wcsnicmp(path, dir, n) != 0) return false;
	const wchar_t* rest = path + n;
	if (*rest == L'\\') ++rest;
	return *rest && !wcschr(rest, L'\\');
}

// The known hook modules loaded in this process and the graphics DLLs loaded from outside the system folder, in table
// order. GetModuleHandleW only (no snapshot, no loader lock wait beyond the call's own): cheap enough for a 2 s tick.
inline std::vector<Found> LoadedModules()
{
	std::vector<Found> out;
	for (size_t i = 0; i < sizeof(kModules) / sizeof(kModules[0]); ++i)
	{
		wchar_t w[64];
		_snwprintf_s(w, _countof(w), _TRUNCATE, L"%hs", kModules[i].file);
		if (GetModuleHandleW(w))
		{
			Found f;
			f.file = kModules[i].file;
			f.product = kModules[i].product;
			f.grave = kModules[i].grave;
			out.push_back(f);
		}
	}
	wchar_t sys[MAX_PATH] = L"", wow[MAX_PATH] = L"";
	GetSystemDirectoryW(sys, MAX_PATH);
	typedef UINT(WINAPI * WowDirFn)(LPWSTR, UINT);
	WowDirFn wowDir = (WowDirFn)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetSystemWow64DirectoryW");
	if (wowDir && !wowDir(wow, MAX_PATH)) wow[0] = 0;
	for (size_t i = 0; i < sizeof(kWrapped) / sizeof(kWrapped[0]); ++i)
	{
		wchar_t w[32];
		_snwprintf_s(w, _countof(w), _TRUNCATE, L"%hs", kWrapped[i]);
		HMODULE m = GetModuleHandleW(w);
		wchar_t path[MAX_PATH] = L"";
		if (!m || !GetModuleFileNameW(m, path, MAX_PATH)) continue;
		if (InFolder(path, sys) || (wow[0] && InFolder(path, wow))) continue;
		Found f;
		f.file = kWrapped[i];
		f.product = "a graphics wrapper: loaded from outside the Windows system folder (for example ReShade)";
		f.grave = 0;
		out.push_back(f);
	}
	return out;
}

// The known overlay programs running now (a process snapshot; kernel32's functions by name). `err` set when the
// snapshot could not be taken.
inline std::vector<Found> RunningPrograms(std::string* err)
{
	std::vector<Found> out;
	if (err) err->clear();
	typedef HANDLE(WINAPI * SnapFn)(DWORD, DWORD);
	typedef BOOL(WINAPI * WalkFn)(HANDLE, LPPROCESSENTRY32W);
	HMODULE k = GetModuleHandleW(L"kernel32.dll");
	SnapFn snap = (SnapFn)(void*)GetProcAddress(k, "CreateToolhelp32Snapshot");
	WalkFn first = (WalkFn)(void*)GetProcAddress(k, "Process32FirstW");
	WalkFn next = (WalkFn)(void*)GetProcAddress(k, "Process32NextW");
	if (!snap || !first || !next)
	{
		if (err) *err = "the process snapshot functions are not available";
		return out;
	}
	HANDLE h = snap(TH32CS_SNAPPROCESS, 0);
	if (h == INVALID_HANDLE_VALUE)
	{
		char b[80];
		_snprintf_s(b, sizeof(b), _TRUNCATE, "no process snapshot (error %lu)", GetLastError());
		if (err) *err = b;
		return out;
	}
	PROCESSENTRY32W pe;
	memset(&pe, 0, sizeof(pe));
	pe.dwSize = sizeof(pe);
	for (BOOL ok = first(h, &pe); ok; ok = next(h, &pe))
	{
		const Known* kn = Find(kPrograms, sizeof(kPrograms) / sizeof(kPrograms[0]), Narrow(BaseNameW(pe.szExeFile)).c_str());
		if (!kn) continue;
		bool dup = false;
		for (size_t i = 0; i < out.size(); ++i) dup = dup || out[i].file == kn->file;
		if (dup) continue;
		Found f;
		f.file = kn->file;
		f.product = kn->product;
		f.grave = kn->grave;
		out.push_back(f);
	}
	CloseHandle(h);
	return out;
}

// The known hook modules loaded in another process `pid` (a module snapshot, 32-bit modules too, so the 64-bit server
// sees the EXE's), in table order without repeats; `err` set when the snapshot could not be taken (the process gone,
// access refused).
inline std::vector<Found> LoadedModulesOf(DWORD pid, std::string* err)
{
	std::vector<Found> out;
	if (err) err->clear();
	typedef HANDLE(WINAPI * SnapFn)(DWORD, DWORD);
	typedef BOOL(WINAPI * WalkFn)(HANDLE, LPMODULEENTRY32W);
	HMODULE k = GetModuleHandleW(L"kernel32.dll");
	SnapFn snap = (SnapFn)(void*)GetProcAddress(k, "CreateToolhelp32Snapshot");
	WalkFn first = (WalkFn)(void*)GetProcAddress(k, "Module32FirstW");
	WalkFn next = (WalkFn)(void*)GetProcAddress(k, "Module32NextW");
	if (!snap || !first || !next)
	{
		if (err) *err = "the module snapshot functions are not available";
		return out;
	}
	HANDLE h = INVALID_HANDLE_VALUE;
	for (int i = 0; i < 5 && h == INVALID_HANDLE_VALUE; ++i)   // ERROR_BAD_LENGTH while the process loads: try again
	{
		h = snap(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
		if (h == INVALID_HANDLE_VALUE && GetLastError() != ERROR_BAD_LENGTH) break;
	}
	if (h == INVALID_HANDLE_VALUE)
	{
		char b[80];
		_snprintf_s(b, sizeof(b), _TRUNCATE, "no module snapshot (error %lu)", GetLastError());
		if (err) *err = b;
		return out;
	}
	std::vector<std::string> names;
	MODULEENTRY32W me;
	memset(&me, 0, sizeof(me));
	me.dwSize = sizeof(me);
	for (BOOL ok = first(h, &me); ok; ok = next(h, &me)) names.push_back(Narrow(me.szModule));
	CloseHandle(h);
	for (size_t i = 0; i < sizeof(kModules) / sizeof(kModules[0]); ++i)
		for (size_t j = 0; j < names.size(); ++j)
			if (_stricmp(names[j].c_str(), kModules[i].file) == 0)
			{
				Found f;
				f.file = kModules[i].file;
				f.product = kModules[i].product;
				f.grave = kModules[i].grave;
				out.push_back(f);
				break;
			}
	return out;
}

// The [system] line for a process: "overlays in this process (the EXE): <Describe>\n".
inline std::string ModulesLine(const char* who)
{
	return std::string("overlays in this process (") + who + "): " + Describe(LoadedModules(), "none of the known ones") +
	       "\n";
}

// The [system] line for the programs: "overlay programs running: <Describe>\n".
inline std::string ProgramsLine()
{
	std::string err;
	const std::vector<Found> f = RunningPrograms(&err);
	return "overlay programs running: " + (err.empty() ? Describe(f, "none of the known ones") : "not readable (" + err + ")") +
	       "\n";
}

// The one LOUD line (no line end) for the modules `f` of process `who`, or "" when none is grave. Pure.
inline std::string LoudText(const std::vector<Found>& f, const char* who)
{
	if (!AnyGrave(f)) return std::string();
	std::string names;
	for (size_t i = 0; i < f.size(); ++i)
		if (f[i].grave) names += std::string(names.empty() ? "" : ", ") + f[i].file;
	return std::string("LOUD: overlay: RivaTuner Statistics Server (RTSS) is hooked into ") + who + " (" + names +
	       "): with it the 64-bit patch's world stays grey; " + Advice();
}

// ---- jumps -------------------------------------------------------------------------------------------------------
// Where the instruction at `p` jumps, for the jumps hookers write over a function's first bytes, or NULL. `code` holds
// the bytes read at `p` (at least 14; the caller reads them). Pure apart from the read of an indirect jump's pointer,
// which the caller allows with `readPtr` (NULL: an indirect jump is not followed). Handles E9 rel32, EB rel8, FF 25
// (x86: [abs32]; x64: [rip+disp32]), 68 imm32 C3 (push/ret, x86), 48 B8 imm64 FF E0 (mov rax, imm64; jmp rax, x64).
typedef bool (*ReadPtrFn)(const void* at, const void** value);
inline const void* JumpDest(const unsigned char* code, const void* p, ReadPtrFn readPtr)
{
	const char* at = (const char*)p;
	if (code[0] == 0xE9)
	{
		LONG rel;
		memcpy(&rel, code + 1, 4);
		return at + 5 + rel;
	}
	if (code[0] == 0xEB) return at + 2 + (signed char)code[1];
	if (code[0] == 0xFF && code[1] == 0x25)
	{
		LONG disp;
		memcpy(&disp, code + 2, 4);
#ifdef _WIN64
		const void* slot = at + 6 + disp;
#else
		const void* slot = (const void*)(ULONG_PTR)(ULONG)disp;
#endif
		const void* v = NULL;
		return readPtr && readPtr(slot, &v) ? v : NULL;
	}
#ifndef _WIN64
	if (code[0] == 0x68 && code[5] == 0xC3)
	{
		ULONG imm;
		memcpy(&imm, code + 1, 4);
		return (const void*)(ULONG_PTR)imm;
	}
#else
	if (code[0] == 0x48 && code[1] == 0xB8 && code[10] == 0xFF && code[11] == 0xE0)
	{
		ULONG_PTR imm;
		memcpy(&imm, code + 2, 8);
		return (const void*)imm;
	}
#endif
	return NULL;
}

// True when [p, p + n) is committed, readable memory (VirtualQuery; the page may still change after the call).
inline bool Readable(const void* p, size_t n)
{
	MEMORY_BASIC_INFORMATION mbi;
	if (!p || VirtualQuery(p, &mbi, sizeof(mbi)) != sizeof(mbi)) return false;
	if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
	return (const char*)p + n <= (const char*)mbi.BaseAddress + mbi.RegionSize;
}

inline bool ReadPtrChecked(const void* at, const void** value)
{
	if (!Readable(at, sizeof(void*))) return false;
	memcpy(value, at, sizeof(void*));
	return true;
}

// "RTSSHooks.dll+0x1A2B0" or "a page outside every module" for an address. No path.
inline std::string ModuleAt(const void* p)
{
	HMODULE m = NULL;
	wchar_t path[MAX_PATH] = L"";
	char b[160];
	if (p && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
	                            (LPCWSTR)p, &m) &&
	    m && GetModuleFileNameW(m, path, MAX_PATH))
	{
		_snprintf_s(b, sizeof(b), _TRUNCATE, "%s+0x%lX", Narrow(BaseNameW(path)).c_str(),
		            (unsigned long)((const char*)p - (const char*)m));
		return b;
	}
	return "a page outside every module (a hooker's trampoline)";
}

// Follow the jumps at the start of `fn` (at most `maxHops`). Returns the chain as text ("" when `fn` does not start with
// a jump), and in *reaches whether `wanted` is one of the hops (the compositor's detour: its hook is intact).
inline std::string JumpChain(const void* fn, int maxHops, const void* wanted, bool* reaches)
{
	std::string s;
	if (reaches) *reaches = false;
	const void* p = fn;
	for (int hop = 0; hop < maxHops; ++hop)
	{
		unsigned char code[16];
		if (!Readable(p, sizeof(code))) break;
		memcpy(code, p, sizeof(code));
		const void* d = JumpDest(code, p, &ReadPtrChecked);
		if (!d) break;
		if (wanted && d == wanted)
		{
			if (reaches) *reaches = true;
			s += std::string(s.empty() ? "" : " -> ") + "this DLL's detour";
			break;
		}
		s += std::string(s.empty() ? "" : " -> ") + ModuleAt(d);
		p = d;
	}
	return s;
}

// The file name of the first module (not `self`) a jump chain from `fn` lands in, "" if none: the foreign hooker.
inline std::string FirstForeignModule(const void* fn, int maxHops, HMODULE self)
{
	const void* p = fn;
	HMODULE start = NULL;
	GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)fn,
	                   &start);
	for (int hop = 0; hop < maxHops; ++hop)
	{
		unsigned char code[16];
		if (!Readable(p, sizeof(code))) break;
		memcpy(code, p, sizeof(code));
		const void* d = JumpDest(code, p, &ReadPtrChecked);
		if (!d) break;
		HMODULE m = NULL;
		wchar_t path[MAX_PATH] = L"";
		if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		                       (LPCWSTR)d, &m) &&
		    m && m != self && m != start && GetModuleFileNameW(m, path, MAX_PATH))
			return Narrow(BaseNameW(path));
		p = d;
	}
	return std::string();
}
}  // namespace VpOverlays
