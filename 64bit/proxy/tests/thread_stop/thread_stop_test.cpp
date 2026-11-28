// Ticket 0812: offline test of proxy/src/proxy_thread_stop.h as the proxy uses it: a worker thread of a DLL that the
// host loads and frees with FreeLibrary, stopped before the loader lock (Stop(w, false, ...)) or in DLL_PROCESS_DETACH
// (Stop(w, true, ...)). One source, two programs: with TS_DLL it is the DLL, without it the host. The DLL reports
// through a named shared page (it survives the unload).
//
// Worker kinds (Start's argument):
//   0 normal  : a tick, then WaitStopOr(1 ms); ends by Leave (the proxy's form)
//   1 stuck   : its "tick" blocks on an event nobody sets (a thread held inside its work)
//   2 tight   : no wait at all between ticks, only StopAsked: the shortest path from the stop to Leave (the race)
//   3 returns : the old form's negative control: ends by returning from its procedure, never by Leave
//
// Host usage: thread_stop_host.exe <case> <dll path>; prints "case <name>: ..." lines and "thread_stop_host: PASS" or
// "thread_stop_host: FAIL <why>"; exit code 0 = pass.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct Shared
{
	volatile LONG attaches;
	volatile LONG detachResult;   // -1: the detach did not stop a thread
	volatile LONG detachMs;
	volatile LONG lines;
	volatile LONG ticks;
	char line[400];
};

static Shared* OpenShared()
{
	wchar_t name[64];
	_snwprintf_s(name, 64, _TRUNCATE, L"Local\\vp64_0812_ts_%lu", GetCurrentProcessId());
	HANDLE m = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(Shared), name);
	return m ? static_cast<Shared*>(MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared))) : NULL;
}

#ifdef TS_DLL
#include "proxy_thread_stop.h"

static ProxyThreadStop::Worker g_w;
static HANDLE g_never;
static int g_kind;
static bool g_stopAtDetach;
static Shared* g_sh;

static void LineToShared(const char* line)
{
	if (!g_sh) return;
	InterlockedIncrement(&g_sh->lines);
	strncpy_s(g_sh->line, sizeof(g_sh->line), line, _TRUNCATE);
}

static DWORD WINAPI Worker(LPVOID)
{
	for (;;)
	{
		if (g_kind != 1 && ProxyThreadStop::StopAsked(g_w)) break;
		InterlockedIncrement(&g_sh->ticks);
		if (g_kind == 1) WaitForSingleObject(g_never, INFINITE);  // held inside its work
		if (g_kind == 0 && ProxyThreadStop::WaitStopOr(g_w, NULL, 1)) break;
	}
	if (g_kind == 3) return 0;  // the negative control: the return path, no leaving flag
	ProxyThreadStop::Leave(g_w);
}

extern "C" __declspec(dllexport) int Start(int kind, int stopAtDetach)
{
	g_kind = kind;
	g_stopAtDetach = stopAtDetach != 0;
	g_never = CreateEventW(NULL, TRUE, FALSE, NULL);
	return ProxyThreadStop::Start(g_w, Worker, NULL) ? 1 : 0;
}

extern "C" __declspec(dllexport) int StopOrderly(DWORD timeoutMs, DWORD* ms)
{
	return (int)ProxyThreadStop::Stop(g_w, false, timeoutMs, "test worker", LineToShared, ms);
}

BOOL WINAPI DllMain(HMODULE, DWORD why, LPVOID reserved)
{
	if (why == DLL_PROCESS_ATTACH)
	{
		g_sh = OpenShared();
		if (g_sh) InterlockedIncrement(&g_sh->attaches);
	}
	if (why == DLL_PROCESS_DETACH && reserved == NULL && g_sh && g_stopAtDetach)
	{
		DWORD ms = 0;
		g_sh->detachResult = (LONG)ProxyThreadStop::Stop(g_w, true, 300, "test worker", LineToShared, &ms);
		g_sh->detachMs = (LONG)ms;
	}
	return TRUE;
}
#else
// The results as proxy_thread_stop.h numbers them.
enum
{
	kNoThread = 0,
	kJoined,
	kLeft,
	kPinned,
	kParked,
	kNotStarted
};

static const char* g_dll;
static Shared* g_sh;
static int g_fails;

static void Check(const char* name, bool ok, const char* detail)
{
	printf("%s %s%s%s\n", ok ? "ok  " : "FAIL", name, detail && *detail ? "  " : "", detail ? detail : "");
	if (!ok) ++g_fails;
	fflush(stdout);
}

typedef int (*StartFn)(int, int);
typedef int (*StopFn)(DWORD, DWORD*);

static bool Mapped(HMODULE h)
{
	MEMORY_BASIC_INFORMATION mbi;
	return VirtualQuery(h, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT;
}

static HMODULE LoadAndStart(int kind, int stopAtDetach)
{
	HMODULE h = LoadLibraryA(g_dll);
	if (!h) return NULL;
	StartFn start = reinterpret_cast<StartFn>(GetProcAddress(h, "Start"));
	if (!start || !start(kind, stopAtDetach)) return NULL;
	return h;
}

static void Reset()
{
	g_sh->detachResult = -1;
	g_sh->detachMs = 0;
	g_sh->lines = 0;
	g_sh->ticks = 0;
	g_sh->line[0] = 0;
}

static void WaitTicks(LONG n)
{
	for (int i = 0; i < 2000 && g_sh->ticks < n; ++i) Sleep(1);
}

int main(int argc, char** argv)
{
	if (argc < 3) return 2;
	const char* c = argv[1];
	g_dll = argv[2];
	g_sh = OpenShared();
	if (!g_sh) return 2;
	char d[500];

	if (!strcmp(c, "orderly"))
	{
		// Before the loader lock: joined on the handle, then the unload has nothing to stop.
		Reset();
		HMODULE h = LoadAndStart(0, 1);
		Check("orderly: loaded and started", h != NULL, "");
		if (!h) return 1;
		WaitTicks(5);
		DWORD ms = 0;
		const int r = reinterpret_cast<StopFn>(GetProcAddress(h, "StopOrderly"))(1000, &ms);
		_snprintf_s(d, sizeof(d), _TRUNCATE, "result %d in %lu ms", r, ms);
		Check("orderly: Stop before the loader lock joins the thread (kJoined, < 200 ms)", r == kJoined && ms < 200, d);
		FreeLibrary(h);
		_snprintf_s(d, sizeof(d), _TRUNCATE, "detach result %ld", g_sh->detachResult);
		Check("orderly: the detach finds no thread (kNoThread) and the image is unmapped", g_sh->detachResult == kNoThread && !Mapped(h), d);
		Check("orderly: no LOUD line", g_sh->lines == 0, g_sh->line);
	}
	else if (!strcmp(c, "detach"))
	{
		// Under the loader lock: the thread leaves by ExitThread, the detach sees it out of the image, nothing waits.
		Reset();
		HMODULE h = LoadAndStart(0, 1);
		Check("detach: loaded and started", h != NULL, "");
		if (!h) return 1;
		WaitTicks(5);
		const DWORD t0 = GetTickCount();
		FreeLibrary(h);
		const DWORD took = GetTickCount() - t0;
		_snprintf_s(d, sizeof(d), _TRUNCATE, "result %ld in %ld ms, FreeLibrary %lu ms", g_sh->detachResult, g_sh->detachMs, took);
		Check("detach: Stop under the loader lock: kLeft within 100 ms", g_sh->detachResult == kLeft && g_sh->detachMs < 100, d);
		Sleep(300);  // the thread finishes its exit after the image is gone
		Check("detach: image unmapped, the host alive 300 ms later, no LOUD line", !Mapped(h) && g_sh->lines == 0, g_sh->line);
	}
	else if (!strcmp(c, "race"))
	{
		// The shortest path from the stop to Leave, 300 load/unload cycles under the loader lock: never a crash.
		int left = 0, joined = 0, notStarted = 0, other = 0;
		DWORD maxMs = 0;
		for (int i = 0; i < 300; ++i)
		{
			Reset();
			HMODULE h = LoadAndStart(2, 1);
			if (!h)
			{
				++other;
				break;
			}
			if (i % 3 == 0) WaitTicks(1);  // mixes stops before the first tick and during the loop
			FreeLibrary(h);
			if (g_sh->detachResult == kLeft) ++left;
			else if (g_sh->detachResult == kJoined) ++joined;
			else if (g_sh->detachResult == kNotStarted) ++notStarted;
			else ++other;
			if ((DWORD)g_sh->detachMs > maxMs) maxMs = (DWORD)g_sh->detachMs;
			if (Mapped(h)) ++other;
		}
		Sleep(300);
		_snprintf_s(d, sizeof(d), _TRUNCATE, "%d left, %d joined, %d never started, %d other; longest stop %lu ms", left,
		            joined, notStarted, other, maxMs);
		// Every third cycle waits for a tick, so at least 100 threads were in their loop when stopped.
		Check("race: 300 cycles under the loader lock, each kLeft, kJoined or kNotStarted (no wait), each image unmapped, "
		      "the host alive",
		      other == 0 && left + joined + notStarted == 300 && left + joined >= 100 && maxMs < 100, d);
	}
	else if (!strcmp(c, "parked"))
	{
		// A thread held inside its work: under the loader lock it is left suspended with one LOUD line, never killed.
		Reset();
		HMODULE h = LoadAndStart(1, 1);
		Check("parked: loaded and started", h != NULL, "");
		if (!h) return 1;
		WaitTicks(1);
		FreeLibrary(h);
		_snprintf_s(d, sizeof(d), _TRUNCATE, "result %ld after %ld ms; line: %s", g_sh->detachResult, g_sh->detachMs, g_sh->line);
		Check("parked: kParked after the 300 ms bound, one LOUD line naming the thread", g_sh->detachResult == kParked &&
		      g_sh->detachMs >= 250 && g_sh->lines == 1 && strstr(g_sh->line, "LOUD: thread stop: the test worker") != NULL, d);
		Sleep(300);
		Check("parked: image unmapped, the host alive 300 ms later (the parked thread runs nothing)", !Mapped(h), "");
	}
	else if (!strcmp(c, "pinned"))
	{
		// A thread held inside its work, stopped before the loader lock: the image is pinned, one LOUD line; FreeLibrary
		// then leaves it mapped and a second LoadLibrary returns it without DLL_PROCESS_ATTACH.
		Reset();
		g_sh->attaches = 0;
		HMODULE h = LoadAndStart(1, 1);
		Check("pinned: loaded and started", h != NULL, "");
		if (!h) return 1;
		WaitTicks(1);
		DWORD ms = 0;
		const int r = reinterpret_cast<StopFn>(GetProcAddress(h, "StopOrderly"))(300, &ms);
		_snprintf_s(d, sizeof(d), _TRUNCATE, "result %d after %lu ms; line: %s", r, ms, g_sh->line);
		Check("pinned: kPinned after the 300 ms bound, one LOUD line saying pinned", r == kPinned && ms >= 250 &&
		      g_sh->lines == 1 && strstr(g_sh->line, "is pinned") != NULL, d);
		FreeLibrary(h);
		Check("pinned: FreeLibrary leaves the image mapped (no detach ran)", Mapped(h) && g_sh->detachResult == -1, "");
		HMODULE h2 = LoadLibraryA(g_dll);
		_snprintf_s(d, sizeof(d), _TRUNCATE, "first %p, second %p, attaches %ld", h, h2, g_sh->attaches);
		Check("pinned: a second LoadLibrary returns the same image without an attach", h2 == h && g_sh->attaches == 1, d);
	}
	else if (!strcmp(c, "returns"))
	{
		// Negative control: a thread that ends by returning sets no leaving flag; under the loader lock its handle never
		// signals, so the check must NOT call it out of the image: kParked (the old form cannot be stopped this way).
		Reset();
		HMODULE h = LoadAndStart(3, 1);
		Check("returns: loaded and started", h != NULL, "");
		if (!h) return 1;
		WaitTicks(5);
		FreeLibrary(h);
		_snprintf_s(d, sizeof(d), _TRUNCATE, "result %ld after %ld ms", g_sh->detachResult, g_sh->detachMs);
		Check("returns (negative): no leaving flag, the handle not signalled under the loader lock: kParked, not kLeft",
		      g_sh->detachResult == kParked, d);
	}
	else
	{
		printf("thread_stop_host: unknown case %s\n", c);
		return 2;
	}
	printf("thread_stop_host: %s %s\n", g_fails ? "FAIL" : "PASS", c);
	return g_fails ? 1 : 0;
}
#endif
