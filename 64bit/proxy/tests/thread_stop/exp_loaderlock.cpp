// Ticket 0812: what the Windows loader does with a worker thread of a DLL while that DLL's DLL_PROCESS_DETACH runs
// under FreeLibrary (the loader lock held). One source, two programs: built with EXP_DLL it is the DLL, without it the
// host. The host loads the DLL, starts its worker, frees it, and prints what the DLL measured in its detach (through a
// named shared page, which survives the unload).
//   mode 1: the worker returns when its stop event is set; detach waits on the thread handle (1.5 s).
//   mode 2: the worker sets a flag and calls ExitThread; detach waits for the flag, then on the handle (0.3 s).
//   mode 3: detach pins its own image (GetModuleHandleExW PIN) and returns; is the image still mapped after?
//   mode 4: as 2, then the detach checks (SuspendThread + GetThreadContext) that the worker's EIP is outside the image.
// Usage: exp_loaderlock_host.exe <mode> <dll path>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

struct Shared
{
	LONG r[8];
};

static Shared* OpenShared()
{
	HANDLE m = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(Shared), L"Local\\vp64_0812_exp");
	return m ? static_cast<Shared*>(MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared))) : NULL;
}

#ifdef EXP_DLL
static HANDLE g_stop, g_thread;
static volatile LONG g_leaving;
static int g_mode;
static Shared* g_sh;

static DWORD WINAPI Worker(LPVOID)
{
	while (WaitForSingleObject(g_stop, 5) == WAIT_TIMEOUT) {}
	if (g_mode == 2 || g_mode == 4)
	{
		InterlockedExchange(&g_leaving, 1);
		ExitThread(0);
	}
	return 0;
}

extern "C" __declspec(dllexport) void Start(int mode)
{
	g_mode = mode;
	g_sh = OpenShared();
	g_stop = CreateEventW(NULL, TRUE, FALSE, NULL);
	g_thread = CreateThread(NULL, 0, Worker, NULL, 0, NULL);
}

static bool EipInImage(HANDLE t, LONG* eipOut)
{
	MEMORY_BASIC_INFORMATION mbi;
	VirtualQuery(reinterpret_cast<void*>(&Worker), &mbi, sizeof(mbi));
	const DWORD base = reinterpret_cast<DWORD>(mbi.AllocationBase);
	const IMAGE_NT_HEADERS* nt =
	    reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
	const DWORD size = nt->OptionalHeader.SizeOfImage;
	SuspendThread(t);
	CONTEXT c;
	c.ContextFlags = CONTEXT_CONTROL;
	const BOOL ok = GetThreadContext(t, &c);
	ResumeThread(t);
	*eipOut = static_cast<LONG>(c.Eip);
	return !ok || (c.Eip >= base && c.Eip < base + size);
}

BOOL WINAPI DllMain(HMODULE, DWORD why, LPVOID reserved)
{
	if (why == DLL_PROCESS_DETACH && reserved == NULL && g_thread && g_sh)
	{
		LONG* r = g_sh->r;
		SetEvent(g_stop);
		const DWORD t0 = GetTickCount();
		if (g_mode == 1)
		{
			r[0] = (LONG)WaitForSingleObject(g_thread, 1500);
			r[1] = (LONG)(GetTickCount() - t0);
		}
		if (g_mode == 2 || g_mode == 4)
		{
			while (!g_leaving && GetTickCount() - t0 < 1500) Sleep(1);
			r[0] = g_leaving;
			r[1] = (LONG)(GetTickCount() - t0);
			if (g_mode == 4)
			{
				int tries = 0;
				LONG eip = 0;
				while (EipInImage(g_thread, &eip) && tries < 1000) ++tries, Sleep(1);
				r[3] = tries;
				r[4] = eip;
			}
			r[2] = (LONG)WaitForSingleObject(g_thread, 300);
		}
		if (g_mode == 3)
		{
			HMODULE m = NULL;
			r[0] = GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
			                          reinterpret_cast<LPCWSTR>(&DllMain), &m);
			r[1] = (LONG)GetLastError();
		}
	}
	if (why == DLL_PROCESS_ATTACH)
	{
		Shared* s = OpenShared();
		if (s) InterlockedIncrement(&s->r[7]);
	}
	return TRUE;
}
#else
int main(int argc, char** argv)
{
	if (argc < 3) return 2;
	const int mode = atoi(argv[1]);
	Shared* sh = OpenShared();
	for (int i = 0; i < 3; ++i)
	{
		for (int k = 0; k < 7; ++k) sh->r[k] = -1;
		HMODULE h = LoadLibraryA(argv[2]);
		if (!h) return 3;
		typedef void (*StartFn)(int);
		reinterpret_cast<StartFn>(GetProcAddress(h, "Start"))(mode);
		Sleep(50);
		const DWORD t0 = GetTickCount();
		const BOOL ok = FreeLibrary(h);
		const DWORD took = GetTickCount() - t0;
		Sleep(100);
		MEMORY_BASIC_INFORMATION mbi;
		VirtualQuery(h, &mbi, sizeof(mbi));
		printf("mode %d load %d: base %p attaches %ld; FreeLibrary %d in %lu ms; after: mapped=%s; r0=%ld r1=%ld r2=%ld "
		       "r3=%ld r4=0x%08lX\n",
		       mode, i, h, sh->r[7], ok, took, mbi.State == MEM_COMMIT ? "yes" : "no", sh->r[0], sh->r[1], sh->r[2],
		       sh->r[3], sh->r[4]);
		fflush(stdout);
	}
	Sleep(300);
	printf("mode %d: host alive\n", mode);
	return 0;
}
#endif
