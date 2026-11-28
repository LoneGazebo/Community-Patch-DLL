// test_fileexist.cpp - ticket 0864: the disk half of the server's FIFileSystem::Exist (server/src/srv_ifaces.cpp, block
// "0864 FILE EXIST", extracted by run_fileexist_test.py into fileexist.gen.h). Usage: test_fileexist.exe WORKDIR, run with
// WORKDIR as the working folder. WORKDIR must exist; the program makes WORKDIR\game\Assets\Maps with two files in it.
// One line per case: "PASS name" or "FAIL name -- detail"; a last line "RESULT n/m"; exit 0 when every case passes,
// 1 otherwise, 2 on a set-up error.
// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdio.h>
#include <string>
#include "fileexist.gen.h"

static int s_nPass = 0, s_nAll = 0;

static void Check(const char* szName, bool bGot, bool bWant, const std::wstring& name)
{
	++s_nAll;
	if(bGot == bWant)
	{
		++s_nPass;
		printf("PASS %s\n", szName);
	}
	else
		printf("FAIL %s -- got %d, want %d for \"%ls\"\n", szName, bGot ? 1 : 0, bWant ? 1 : 0, name.c_str());
	fflush(stdout);
}

static std::wstring Slashes(std::wstring s)
{
	for(size_t i = 0; i < s.size(); ++i)
		if(s[i] == L'\\')
			s[i] = L'/';
	return s;
}

static bool Touch(const std::wstring& p)
{
	HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if(h == INVALID_HANDLE_VALUE)
		return false;
	DWORD n = 0;
	WriteFile(h, "-- map\n", 7, &n, NULL);
	CloseHandle(h);
	return true;
}

int wmain(int argc, wchar_t** argv)
{
	if(argc < 2)
	{
		printf("usage: test_fileexist.exe WORKDIR\n");
		return 2;
	}
	wchar_t full[MAX_PATH];
	if(!GetFullPathNameW(argv[1], MAX_PATH, full, NULL))
		return 2;
	const std::wstring work(full);
	const std::wstring game = work + L"\\game";
	const std::wstring maps = game + L"\\Assets\\Maps";
	CreateDirectoryW(game.c_str(), NULL);
	CreateDirectoryW((game + L"\\Assets").c_str(), NULL);
	CreateDirectoryW(maps.c_str(), NULL);
	const std::wstring file = maps + L"\\Continents0864.lua";
	const std::wstring wide = maps + L"\\Carte é世 0864.lua";
	if(!Touch(file) || !Touch(wide))
	{
		printf("set-up failed: could not write the files under %ls\n", maps.c_str());
		return 2;
	}
	const std::wstring rel = L"Assets\\Maps\\Continents0864.lua";
	const std::wstring missing = maps + L"\\Missing0864.lua";
	const std::wstring gameTrail = game + L"\\";
	const std::wstring rootRel = file.substr(2);	// "\...\Continents0864.lua" without the drive

	Check("absolute file", fileexist::DiskExist(file.c_str(), NULL), true, file);
	Check("absolute file, game folder given too", fileexist::DiskExist(file.c_str(), game.c_str()), true, file);
	Check("absolute folder (counts, as in the EXE)", fileexist::DiskExist(maps.c_str(), NULL), true, maps);
	Check("absolute file with '/' separators", fileexist::DiskExist(Slashes(file).c_str(), NULL), true, Slashes(file));
	Check("absolute non-ASCII file name", fileexist::DiskExist(wide.c_str(), NULL), true, wide);
	Check("relative to the game folder", fileexist::DiskExist(rel.c_str(), game.c_str()), true, rel);
	Check("relative with '/' separators", fileexist::DiskExist(Slashes(rel).c_str(), game.c_str()), true, Slashes(rel));
	Check("relative, game folder with a trailing separator", fileexist::DiskExist(rel.c_str(), gameTrail.c_str()), true, rel);
	Check("relative, game folder with '/' separators", fileexist::DiskExist(rel.c_str(), Slashes(game).c_str()), true, rel);
	Check("root-relative takes the game folder's drive", fileexist::DiskExist(rootRel.c_str(), game.c_str()), true, rootRel);
	Check("relative with no game folder: the process folder", fileexist::DiskExist((L"game\\" + rel).c_str(), NULL), true,
	      L"game\\" + rel);
	Check("relative with an empty game folder: the process folder", fileexist::DiskExist((L"game\\" + rel).c_str(), L""),
	      true, L"game\\" + rel);
	// refused
	Check("missing absolute file", fileexist::DiskExist(missing.c_str(), game.c_str()), false, missing);
	Check("missing relative file", fileexist::DiskExist(L"Assets\\Maps\\Missing0864.lua", game.c_str()), false,
	      L"Assets\\Maps\\Missing0864.lua");
	Check("relative to the game folder, no game folder given (not in the process folder)",
	      fileexist::DiskExist(rel.c_str(), NULL), false, rel);
	Check("relative, another game folder", fileexist::DiskExist(rel.c_str(), work.c_str()), false, rel);
	Check("empty name", fileexist::DiskExist(L"", game.c_str()), false, L"");
	Check("NULL name", fileexist::DiskExist(NULL, game.c_str()), false, L"(null)");

	printf("RESULT %d/%d\n", s_nPass, s_nAll);
	return s_nPass == s_nAll ? 0 : 1;
}
