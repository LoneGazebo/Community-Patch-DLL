// proxy_thread_stop.h - the proxy's worker threads stop in order (ticket 0812, research/03-dll-engine-boundary/
// proxy-design.md section 39). Header only: each user (proxy_pack.cpp, proxy_shell.cpp, proxy_farm_guard.cpp,
// proxy_kbhook.cpp) compiles its own copy, and the offline tests compile it as it is.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Written 2026-11-26 for this repository. Toolchain: clang-cl -m32, VC9 headers, C++03. x86 only (EIP).
//
// What the loader does (measured, proxy/tests/thread_stop/exp_loaderlock.cpp, Windows 11 26100, 2026-11-26):
//   - in DLL_PROCESS_DETACH under FreeLibrary a worker that returns (or calls ExitThread) blocks in ntdll for the
//     loader lock, so a wait on its handle there always runs out (WAIT_TIMEOUT after the full bound);
//   - GetModuleHandleExW(PIN) inside DLL_PROCESS_DETACH fails (error 31) and the image is unmapped anyway: a pin is
//     possible only before the loader lock;
//   - a worker that set a flag and called ExitThread sits in ntdll (its EIP outside the image) until the detach ends;
//     it then finishes its exit after the image is gone, without running any of the image's code again.
// Hence two ways to stop:
//   Stop(w, false, ...)  before the loader lock (from Shutdown, on SetDLLIFace(NULL)): signal the stop event, wait on
//                        the thread's handle with a bound. If the thread has not ended in time, the image is pinned
//                        (GetModuleHandleExW PIN) and one line is logged: a thread that outlives the image is never
//                        killed.
//   Stop(w, true, ...)   under the loader lock (DLL_PROCESS_DETACH; mode=off and an unload without SetDLLIFace(NULL)
//                        have no earlier point): signal, then wait with a bound until the thread has set its leaving
//                        flag AND SuspendThread/GetThreadContext shows its EIP outside this image (after the flag the
//                        thread's only code is the call of ExitThread, so an EIP outside the image is inside
//                        ExitThread, which never returns). Nothing is killed. If the bound runs out (the thread has
//                        been inside its work all that time: blocked), one line is logged and the thread is left
//                        suspended, never resumed: it runs no code of the unmapped image. A pin is impossible there.
// A thread created but not yet in its procedure when the detach comes (it waits in ntdll for the loader lock to run
// its DLL_THREAD_ATTACH; the trampoline sets `started` first thing) is suspended at once: it holds no lock of ours.
// The thread side: wait on the stop event (StopAsked, WaitStopOr), and end only through Leave(w): never return from the
// thread procedure (the return path runs the image's code after the last point the detach can see).
#ifndef PROXY_THREAD_STOP_H
#define PROXY_THREAD_STOP_H

#include <windows.h>
#include <stdio.h>

namespace ProxyThreadStop
{
enum Result
{
	kNoThread = 0,  // nothing to stop
	kJoined,        // the thread ended (its handle signalled)
	kLeft,          // under the loader lock: the thread is inside ExitThread, out of the image's code
	kPinned,        // before the loader lock: not ended in time; the image is pinned, the thread runs on
	kParked,        // under the loader lock: not out of its work in time; left suspended
	kNotStarted     // under the loader lock: the thread never reached its procedure (it waits in ntdll for the loader
	                // lock to run its DLL_THREAD_ATTACH): left suspended at once, it never runs the image's code
};

struct Worker
{
	HANDLE thread;
	HANDLE stop;            // manual-reset: set once by Stop
	DWORD tid;
	volatile LONG leaving;  // set by Leave just before ExitThread
	volatile LONG started;  // set by the trampoline before the thread procedure runs
	LPTHREAD_START_ROUTINE fn;
	void* arg;
};

inline void Init(Worker& w)
{
	w.thread = NULL;
	w.stop = NULL;
	w.tid = 0;
	w.leaving = 0;
	w.started = 0;
	w.fn = NULL;
	w.arg = NULL;
}

inline DWORD WINAPI Trampoline(LPVOID p)
{
	Worker* w = static_cast<Worker*>(p);
	InterlockedExchange(&w->started, 1);
	return w->fn(w->arg);
}

inline const char* ResultText(Result r)
{
	switch (r)
	{
	case kNoThread: return "no thread";
	case kJoined: return "ended";
	case kLeft: return "left by ExitThread (under the loader lock)";
	case kPinned: return "NOT ended in time: the image is pinned";
	case kParked: return "NOT out of its work in time: left suspended";
	case kNotStarted: return "never started (waiting for the loader lock): left suspended";
	}
	return "?";
}

// Creates the stop event and the thread (64 KB stack reservation, as the proxy's workers had). False: nothing runs.
// w must stay where it is while the thread lives (the proxy's are globals).
inline bool Start(Worker& w, LPTHREAD_START_ROUTINE fn, void* arg)
{
	Init(w);
	w.fn = fn;
	w.arg = arg;
	w.stop = CreateEventW(NULL, TRUE, FALSE, NULL);
	if (!w.stop) return false;
	w.thread = CreateThread(NULL, 64 * 1024, Trampoline, &w, STACK_SIZE_PARAM_IS_A_RESERVATION, &w.tid);
	if (!w.thread)
	{
		const DWORD err = GetLastError();
		CloseHandle(w.stop);
		w.stop = NULL;
		SetLastError(err);
		return false;
	}
	return true;
}

// Thread side.
inline bool StopAsked(const Worker& w)
{
	return w.stop != NULL && WaitForSingleObject(w.stop, 0) == WAIT_OBJECT_0;
}

// Waits ms (or for `other`, a timer, when given): true when the stop was asked.
inline bool WaitStopOr(const Worker& w, HANDLE other, DWORD ms)
{
	if (!w.stop)
	{
		if (other) WaitForSingleObject(other, ms);
		else Sleep(ms);
		return false;
	}
	if (!other) return WaitForSingleObject(w.stop, ms) == WAIT_OBJECT_0;
	HANDLE h[2] = {w.stop, other};
	return WaitForMultipleObjects(2, h, FALSE, ms) == WAIT_OBJECT_0;
}

// The thread's only way out. Nothing with a destructor may be alive on the caller's stack.
__declspec(noreturn) inline void Leave(Worker& w)
{
	InterlockedExchange(&w.leaving, 1);
	ExitThread(0);
}

// The image this header's copy is compiled into (VirtualQuery: no loader call, safe under the loader lock).
inline void ImageRange(DWORD* base, DWORD* size)
{
	MEMORY_BASIC_INFORMATION mbi;
	*base = 0;
	*size = 0;
	if (!VirtualQuery(reinterpret_cast<const void*>(&ImageRange), &mbi, sizeof(mbi))) return;
	const DWORD b = reinterpret_cast<DWORD>(mbi.AllocationBase);
	const IMAGE_DOS_HEADER* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(b);
	if (dos->e_magic != IMAGE_DOS_SIGNATURE) return;
	const IMAGE_NT_HEADERS* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(b + dos->e_lfanew);
	*base = b;
	*size = nt->OptionalHeader.SizeOfImage;
}

// True when the thread's EIP is inside [base, base + size) or cannot be read.
inline bool EipInImage(HANDLE t, DWORD base, DWORD size)
{
	if (SuspendThread(t) == (DWORD)-1) return true;
	CONTEXT c;
	ZeroMemory(&c, sizeof(c));
	c.ContextFlags = CONTEXT_CONTROL;
	const BOOL ok = GetThreadContext(t, &c);  // also makes the suspension take effect
	ResumeThread(t);
	return !ok || (c.Eip >= base && c.Eip - base < size);
}

inline void Close(Worker& w)
{
	if (w.thread) CloseHandle(w.thread);
	if (w.stop) CloseHandle(w.stop);
	w.thread = NULL;
	w.stop = NULL;
	w.tid = 0;
}

typedef void (*LineFn)(const char* line);

// Stops w. loaderLock: called from DLL_PROCESS_DETACH. log (may be NULL) gets one line when the thread is not stopped
// in order (kPinned, kParked); name says which thread. *waitedMs (may be NULL): the time the stop took.
inline Result Stop(Worker& w, bool loaderLock, DWORD timeoutMs, const char* name, LineFn log, DWORD* waitedMs)
{
	if (waitedMs) *waitedMs = 0;
	if (!w.thread)
	{
		Close(w);
		return kNoThread;
	}
	const DWORD t0 = GetTickCount();
	if (w.stop) SetEvent(w.stop);
	Result r = kParked;
	char line[600];
	line[0] = 0;
	if (!loaderLock)
	{
		if (WaitForSingleObject(w.thread, timeoutMs) == WAIT_OBJECT_0)
			r = kJoined;
		else
		{
			HMODULE self = NULL;
			const BOOL pinned =
			    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
			                       reinterpret_cast<LPCWSTR>(&ImageRange), &self);
			r = kPinned;
			_snprintf_s(line, sizeof(line), _TRUNCATE,
			            "LOUD: thread stop: the %s thread %lu did not end within %lu ms of its stop: the proxy image is "
			            "%s and the thread runs on (never killed; the next activation of this DLL gets this image "
			            "without a new boot) (ticket 0812)",
			            name, (unsigned long)w.tid, (unsigned long)timeoutMs,
			            pinned ? "pinned" : "NOT pinned (GetModuleHandleExW failed)");
		}
	}
	else
	{
		DWORD base = 0, size = 0;
		ImageRange(&base, &size);
		if (w.started == 0 && WaitForSingleObject(w.thread, 0) != WAIT_OBJECT_0)
		{
			// Created but never in its procedure: under the loader lock it cannot get there (its DLL_THREAD_ATTACH needs
			// the lock), and once suspended it never will; it holds none of the proxy's locks. Checked again after the
			// suspension: a thread that started meanwhile is resumed and stopped as any other.
			SuspendThread(w.thread);
			if (w.started == 0)
			{
				r = kNotStarted;
				_snprintf_s(line, sizeof(line), _TRUNCATE,
				            "thread stop: the %s thread %lu never reached its procedure (it waits for the loader lock): "
				            "left suspended, it runs nothing of the unloaded image (ticket 0812)",
				            name, (unsigned long)w.tid);
				if (waitedMs) *waitedMs = GetTickCount() - t0;
				if (log) log(line);
				Close(w);
				return r;
			}
			ResumeThread(w.thread);
		}
		for (;;)
		{
			if (WaitForSingleObject(w.thread, 0) == WAIT_OBJECT_0)
			{
				r = kJoined;
				break;
			}
			if (w.leaving != 0 && size != 0 && !EipInImage(w.thread, base, size))
			{
				r = kLeft;
				break;
			}
			if (GetTickCount() - t0 >= timeoutMs) break;
			Sleep(1);
		}
		if (r == kParked)
		{
			_snprintf_s(line, sizeof(line), _TRUNCATE,
			            "LOUD: thread stop: the %s thread %lu was not out of its work within %lu ms of its stop, under the "
			            "loader lock: left suspended (never resumed, never killed; a pin is impossible there). A suspended "
			            "thread may still hold a process lock (the heap's, the log's, the EXE's) and then hangs the next "
			            "load or allocation that needs it (ticket 0812)",
			            name, (unsigned long)w.tid, (unsigned long)timeoutMs);
			if (log) log(line);  // before the suspension: the thread may be inside a log line of its own
			line[0] = 0;
			SuspendThread(w.thread);
		}
	}
	if (waitedMs) *waitedMs = GetTickCount() - t0;
	if (line[0] && log) log(line);
	if (r != kPinned) Close(w);  // a pinned thread runs on and still reads w.stop: its handles stay open
	return r;
}
}  // namespace ProxyThreadStop

#endif  // PROXY_THREAD_STOP_H
