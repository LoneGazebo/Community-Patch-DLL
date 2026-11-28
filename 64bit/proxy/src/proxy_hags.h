// proxy_hags.h - ticket 0869: the reports' line on Hardware-accelerated GPU scheduling (HAGS), read from the registry
// value HKLM\SYSTEM\CurrentControlSet\Control\GraphicsDrivers HwSchMode (REG_DWORD; absent = the OS and driver default,
// 1 = off, 2 = on: the value the Windows Settings switch "Hardware-accelerated GPU scheduling" writes; it takes effect at
// the next start of Windows). Hand-written. SPDX-License-Identifier: GPL-3.0-or-later
//
// Read only: the key is opened with KEY_QUERY_VALUE (a standard user may read it; no administrator rights), nothing is
// written. The registry functions come in as pointers because both users look advapi32 up by name (their import lists
// do not change): proxy/src/proxy_report.cpp SystemText (the error report, in the EXE) and proxy/helper/vp64helper.cpp
// SystemLines (the diagnostic report; the helper's imports stay kernel32, user32, gdi32, shell32). The tests give fake
// ones (proxy/tools/rt_tests/session_unit.cpp TestHags). Header only: the helper links none of the proxy's sources, and it
// is built against VC9's headers (no C++11 library). Knowledge base: research/06-tooling-and-workflows/diagnostic-report.md
// section 7.
#pragma once

#include <windows.h>
#include <stdio.h>
#include <string>

namespace ProxyHags
{
typedef LONG(WINAPI* RegOpenFn)(HKEY, LPCSTR, DWORD, REGSAM, PHKEY);
typedef LONG(WINAPI* RegQueryFn)(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
typedef LONG(WINAPI* RegCloseFn)(HKEY);

static const char* const kKey = "SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers";
static const char* const kValue = "HwSchMode";

// The line's text after "gpu scheduling (HAGS): ", from what the open and the query returned. Pure.
//   openStatus   RegOpenKeyExA's result (2 = ERROR_FILE_NOT_FOUND: no such key, read as the value being absent)
//   queryStatus  RegQueryValueExA's result (used when the open succeeded; 2 = no such value)
//   type, size   the value's type and byte count as the query returned them; value the DWORD it read
inline std::string Describe(LONG openStatus, LONG queryStatus, DWORD type, DWORD size, DWORD value)
{
	char buf[200];
	if (openStatus == ERROR_FILE_NOT_FOUND || (openStatus == ERROR_SUCCESS && queryStatus == ERROR_FILE_NOT_FOUND))
		return "HwSchMode absent = the OS and driver default";
	if (openStatus != ERROR_SUCCESS)
	{
		_snprintf_s(buf, sizeof(buf), _TRUNCATE, "not readable (the key's open: error %ld)", (long)openStatus);
		return buf;
	}
	// ERROR_MORE_DATA: longer than a DWORD (the query filled type and the size it needs): said so below
	if (queryStatus != ERROR_SUCCESS && queryStatus != ERROR_MORE_DATA)
	{
		_snprintf_s(buf, sizeof(buf), _TRUNCATE, "not readable (HwSchMode: error %ld)", (long)queryStatus);
		return buf;
	}
	if (queryStatus == ERROR_MORE_DATA || type != REG_DWORD || size != sizeof(DWORD))
	{
		_snprintf_s(buf, sizeof(buf), _TRUNCATE, "HwSchMode not a DWORD (type %lu, %lu bytes)", (unsigned long)type,
		            (unsigned long)size);
		return buf;
	}
	const char* what = value == 1 ? "off" : value == 2 ? "on" : "not a value Windows documents (1 off, 2 on)";
	_snprintf_s(buf, sizeof(buf), _TRUNCATE, "HwSchMode %lu = %s", (unsigned long)value, what);
	return buf;
}

// The whole line, with its line end: "gpu scheduling (HAGS): <Describe>; HKLM\...\GraphicsDrivers, as set (in effect
// after a restart of Windows)\n". Missing functions (advapi32 not found) give "not readable (advapi32 not available)".
inline std::string Line(RegOpenFn regOpen, RegQueryFn regQuery, RegCloseFn regClose)
{
	std::string what;
	if (!regOpen || !regQuery || !regClose)
		what = "not readable (advapi32 not available)";
	else
	{
		HKEY hk = NULL;
		const LONG o = regOpen(HKEY_LOCAL_MACHINE, kKey, 0, KEY_QUERY_VALUE, &hk);
		LONG q = ERROR_SUCCESS;
		DWORD type = 0, value = 0, size = sizeof(value);
		if (o == ERROR_SUCCESS)
		{
			q = regQuery(hk, kValue, NULL, &type, (LPBYTE)&value, &size);
			regClose(hk);
		}
		what = Describe(o, q, type, size, value);
	}
	return "gpu scheduling (HAGS): " + what + "; HKLM\\" + kKey + ", as set (in effect after a restart of Windows)\n";
}
}  // namespace ProxyHags
