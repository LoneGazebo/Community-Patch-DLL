// landmark_box_test.cpp - unit test of composite/landmark_box.cpp (ticket 0792). Written 2026-11-27 for this repository
// (GPL-3.0-or-later). A console program, never loaded into the game: the byte patterns on fake images of every known build,
// the widening rules (the motion margin, the sweep, two wrap views kept disjoint, the inner box), and the pass-through on a
// fake A manager's type-34 list with a fake vis system whose listener copies the snapshot as the EXE's does
// (research/05-graphics-composition/landmark-renderer.md 7.7.1, 7.7.2). Prints "landmark_box_test: OK <n> checks" and exits
// 0, or names every failed check and exits 1.
#include <windows.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include "landmark_box.h"
#include "shell_exe.h"
#include "shell_model_tap.h"

static int g_checks, g_fails;
#define CHECK(c) do { ++g_checks; if (!(c)) { ++g_fails; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static std::string g_logText;
static void Log(const char* fmt, ...)
{
	char b[2048];
	va_list ap; va_start(ap, fmt); _vsnprintf_s(b, _TRUNCATE, fmt, ap); va_end(ap);
	g_logText += b; g_logText += "\n";
}
static bool LogHas(const char* s) { return g_logText.find(s) != std::string::npos; }

// ---- the fake EXE objects ------------------------------------------------------------------------------------------------
#define NIL 0x0FFFFFFFu
struct Node { uint32_t next, prev, pad, obj, fn; };
struct List { uint32_t freeHead, live, data, size, cap, count, head, tail; };
static __declspec(align(16)) unsigned char g_mgr[0x200 + 0x600 * 2];
static unsigned char g_lockInit = 1;
static volatile LONG g_lock;
static List g_list;
static Node g_nodes[8];
static __declspec(align(16)) unsigned char g_vis[0x1000];     // the vis system: its snapshot copy at + 0xFC
static __declspec(align(16)) unsigned char g_other[0x1000];   // another object on the same list
static float g_aabb[6] = { 0.0f, 0.0f, 0.0f, 8192.0f, 4096.0f, 128.0f };
static int g_listenerCalls;
static void __fastcall FakeTrampoline(void*, void*, void*) {}
static void __fastcall FakeListener(void* obj, void*, void* snap)   // the EXE's: 0x213 dwords into obj + 0xFC
{
	++g_listenerCalls;
	memcpy((unsigned char*)obj + LB_SYS_COPY, snap, LB_SNAP_BYTES);
}
static uint32_t Register(uint32_t obj, uint32_t fn)
{
	const uint32_t i = g_list.size++;
	g_nodes[i].obj = obj; g_nodes[i].fn = fn; g_nodes[i].next = NIL; g_nodes[i].prev = g_list.tail;
	if (g_list.tail != NIL) g_nodes[g_list.tail].next = i;
	if (g_list.head == NIL) g_list.head = i;
	g_list.tail = i; g_list.count++; g_list.live++;
	return i;
}
static void Walk(void* snap)   // the EXE's listener walk
{
	uint32_t idx = g_list.head;
	for (uint32_t k = 0; k < g_list.count; ++k) { Node* n = &g_nodes[idx]; ((LbListenerFn)(uintptr_t)n->fn)((void*)(uintptr_t)n->obj, nullptr, snap); idx = n->next; }
}
static void ResetList()
{
	memset(g_mgr, 0, sizeof(g_mgr)); memset(&g_list, 0, sizeof(g_list)); memset(g_nodes, 0, sizeof(g_nodes));
	g_list.data = (uint32_t)(uintptr_t)g_nodes; g_list.cap = 8; g_list.head = g_list.tail = NIL; g_list.freeHead = NIL;
	*(uint32_t*)(g_mgr + LB_SLOT_OFF) = (uint32_t)(uintptr_t)FakeTrampoline; *(uint32_t*)(g_mgr + LB_SLOT_OFF + 4) = (uint32_t)(uintptr_t)&g_list;
	memset(g_vis, 0, sizeof(g_vis)); g_lock = 0; g_listenerCalls = 0;
}
static LbWorld World()
{
	LbWorld w = {};
	w.lockInit = (uintptr_t)&g_lockInit; w.lock = (uintptr_t)&g_lock; w.mgr = (uintptr_t)g_mgr;
	w.trampoline = (uintptr_t)FakeTrampoline; w.listener = (uintptr_t)FakeListener; w.obj = (uintptr_t)g_vis;
	w.aabb = (uintptr_t)g_aabb; w.literal = 64.0f;
	return w;
}
// a views snapshot with `views` views and their raw boxes
static void Snap(unsigned char* s, int views, const LbBox* b)
{
	memset(s, 0, LB_SNAP_BYTES);
	*(uint32_t*)(s + LB_SNAP_VIEWS) = (uint32_t)views;
	for (int v = 0; v < views && v < 2; ++v)
	{
		float* mn = (float*)(s + LB_SNAP_MIN + 0xC * v); float* mx = (float*)(s + LB_SNAP_MAX + 0xC * v);
		mn[0] = b[v].x0; mn[1] = b[v].y0; mn[2] = 0.0f; mx[0] = b[v].x1; mx[1] = b[v].y1; mx[2] = 127.5f;
	}
	memset(s + 0x10, 0x5A, 0x100);   // other snapshot content that must reach the listener unchanged
}
static LbBox SysBox(int v)   // the vis system's copy (what Render Landmarks reads)
{
	const float* mn = (const float*)(g_vis + LB_SYS_COPY + LB_SNAP_MIN + 0xC * v);
	const float* mx = (const float*)(g_vis + LB_SYS_COPY + LB_SNAP_MAX + 0xC * v);
	LbBox b = { mn[0], mn[1], mx[0], mx[1] };
	return b;
}
static bool Same(const LbBox& a, const LbBox& b) { return a.x0 == b.x0 && a.y0 == b.y0 && a.x1 == b.x1 && a.y1 == b.y1; }
static LbStats St() { LbStats s; LandmarkBox_GetStats(&s); return s; }
static LandmarkBoxEnv Env(int mode)
{
	LandmarkBoxEnv e = {};
	e.exeBase = 0x00400000u; e.exeValidated = 1; e.gridValid = 1; e.gridSeq = 1; e.mode = mode; e.sweepStrips = 4;
	e.lead = 64.0f; e.gain = 1.5f; e.cap = 2048.0f; e.log = Log;
	return e;
}
// the open test region of Render Landmarks: strictly inside box +- L
static bool InRegion(const LbBox& b, float L, float x, float y) { return x > b.x0 - L && y > b.y0 - L && b.x1 + L > x && b.y1 + L > y; }

int main()
{
	// ---- 1. the byte patterns on fake images of every known build ------------------------------------------------------
	{
		CHECK(LandmarkBox_PatternCount() == 10);
		for (int b = 0; b < kVpExeBuildCount; ++b)
		{
			uint32_t bytes = LandmarkBox_ImageBytes(b);
			if (!bytes) { printf("landmark_box_test: build %s does not carry every pattern (skipped as a fake image)\n", VpExeBuildLabel(b)); continue; }
			const uint32_t litEnd = ShellExeVa(b, VPX_lb_literal_64) - VPEXE_IMAGE_BASE + 16u;   // the walk's literal inside the image too
			if (litEnd > bytes) bytes = (litEnd + 0xFFFu) & ~0xFFFu;
			unsigned char* img = (unsigned char*)VirtualAlloc(nullptr, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
			CHECK(img != nullptr);
			if (!img) continue;
			const uint32_t base = (uint32_t)(uintptr_t)img;
			char why[300] = "";
			CHECK(!LandmarkBox_CheckPatterns(base, b, why, sizeof(why)));   // zeros
			CHECK(LandmarkBox_WritePatterns(b, base, bytes, -1));
			why[0] = 0;
			CHECK(LandmarkBox_CheckPatterns(base, b, why, sizeof(why)) && why[0] == 0);
			for (int k = 0; k < LandmarkBox_PatternCount(); ++k)
			{
				CHECK(LandmarkBox_WritePatterns(b, base, bytes, k));
				CHECK(!LandmarkBox_CheckPatterns(base, b, why, sizeof(why)) && strstr(why, " does not match on ") != nullptr);
			}
			CHECK(LandmarkBox_WritePatterns(b, base, bytes, -1));
			CHECK(ShellExeTestDrop("lb_vis_obj"));
			CHECK(!LandmarkBox_CheckPatterns(base, b, why, sizeof(why)) && strstr(why, "symbol lb_vis_obj is not carried to ") != nullptr);
			ShellExeTestDrop("");
			// the walk's literal is read from the image: 0 (not laid) is refused, 64.0 taken
			LbWorld w0 = {};
			const uintptr_t lit = ShellExeAddr(b, VPX_lb_literal_64, base);
			CHECK(lit >= base && lit + 4 <= base + bytes);
			if (lit >= base && lit + 4 <= base + bytes)
			{
				*(float*)lit = 0.0f;
				CHECK(!LandmarkBox_WorldFromBase(b, base, &w0));
				*(float*)lit = 64.0f;
				CHECK(LandmarkBox_WorldFromBase(b, base, &w0) && w0.literal == 64.0f);
				CHECK(w0.listener == ShellExeAddr(b, VPX_lb_views_listener, base) && w0.obj == ShellExeAddr(b, VPX_lb_vis_obj, base));
			}
			VirtualFree(img, 0, MEM_RELEASE);
			printf("landmark_box_test: patterns on %s: done\n", VpExeBuildLabel(b));
		}
		printf("landmark_box_test: patterns: done\n");
	}

	// ---- 2. the widening rules (pure) -----------------------------------------------------------------------------------
	{
		LbParams p = { 4, 64.0f, 1.5f, 2048.0f };
		LbWiden w; memset(&w, 0, sizeof(w));
		const LbBox b0 = { 1000.0f, 500.0f, 3000.0f, 2000.0f };
		// A. at rest, no previous box, no sweep: unchanged
		w.views = 1; w.in[0] = b0; w.strip = -1;
		LbWidenBoxes(p, &w);
		CHECK(!w.changed && Same(w.out[0], b0));
		w.havePrev = true; w.prev = b0;
		LbWidenBoxes(p, &w);
		CHECK(!w.changed && Same(w.out[0], b0));
		// B. a move of +100 in x and -40 in y: +x grows 100 x 1.5 + 64 = 214, -y grows 40 x 1.5 + 64 = 124, nothing else
		w.prev.x0 -= 100.0f; w.prev.x1 -= 100.0f; w.prev.y0 += 40.0f; w.prev.y1 += 40.0f;
		LbWidenBoxes(p, &w);
		CHECK(w.changed && !w.jump && w.grow[0] == 0.0f && w.grow[1] == 214.0f && w.grow[2] == 124.0f && w.grow[3] == 0.0f);
		CHECK(w.out[0].x0 == b0.x0 && w.out[0].x1 == b0.x1 + 214.0f && w.out[0].y0 == b0.y0 - 124.0f && w.out[0].y1 == b0.y1);
		// C. the cap; a jump (no margin)
		w.prev = b0; w.prev.x0 -= 1500.0f; w.prev.x1 -= 1500.0f;
		LbWidenBoxes(p, &w);
		CHECK(w.grow[1] == 2048.0f && !w.jump);
		w.prev = b0; w.prev.x0 -= 3000.0f; w.prev.x1 -= 3000.0f;
		LbWidenBoxes(p, &w);
		CHECK(w.jump && !w.changed && Same(w.out[0], b0));
		// D. not finite: unchanged
		w.prev = b0; w.in[0].x1 = NAN;
		LbWidenBoxes(p, &w);
		CHECK(!w.changed);
		w.in[0] = b0;
		// E. the sweep on one view: strip k of 4 joins the box (bounding box)
		w.havePrev = false; w.haveWorld = true; w.world.x0 = 0; w.world.y0 = 0; w.world.x1 = 8000; w.world.y1 = 4000; w.strips = 4;
		w.strip = 3;
		LbWidenBoxes(p, &w);
		CHECK(w.changed && w.out[0].x0 == 1000.0f && w.out[0].x1 == 8000.0f && w.out[0].y0 == 0.0f && w.out[0].y1 == 4000.0f);
		w.strip = 0;
		LbWidenBoxes(p, &w);
		CHECK(w.out[0].x0 == 0.0f && w.out[0].x1 == 3000.0f && w.out[0].y0 == 0.0f && w.out[0].y1 == 4000.0f);
		// F. two wrap views (one world width apart): random boxes, moves and strips. The two test regions never overlap, every
		// region holds the EXE's own, and the strips of a sweep together cover every point of the world
		srand(792);
		int cases = 0, overlap = 0, lost = 0, uncovered = 0;
		for (int t = 0; t < 400; ++t)
		{
			const float W = 8191.0f, wd = 600.0f + (float)(rand() % 4000), ht = 400.0f + (float)(rand() % 2000);
			const float x0 = -2000.0f + (float)(rand() % 10000), y0 = (float)(rand() % 3000);
			LbWiden u; memset(&u, 0, sizeof(u));
			u.views = 2;
			const int left = rand() % 2;   // which view is the left one
			u.in[left ? 0 : 1] = LbBox{ x0 - W, y0, x0 - W + wd, y0 + ht };
			u.in[left ? 1 : 0] = LbBox{ x0, y0, x0 + wd, y0 + ht };
			u.havePrev = true; u.prev = u.in[0];
			const float dx = (float)(rand() % 1200) - 600.0f, dy = (float)(rand() % 600) - 300.0f;
			u.prev.x0 -= dx; u.prev.x1 -= dx; u.prev.y0 -= dy; u.prev.y1 -= dy;
			u.haveWorld = true; u.world = LbBox{ 0.0f, 0.0f, W, 4000.0f }; u.strips = 8;
			// one sweep: every strip, the coverage sampled
			static bool cov[64][16];
			memset(cov, 0, sizeof(cov));
			for (int k = 0; k < 8; ++k)
			{
				u.strip = k;
				LbWidenBoxes(p, &u);
				++cases;
				const float L = 64.0f;
				const LbBox& a = u.out[0]; const LbBox& c = u.out[1];
				const bool xo = a.x0 - L < c.x1 + L && c.x0 - L < a.x1 + L, yo = a.y0 - L < c.y1 + L && c.y0 - L < a.y1 + L;
				if (xo && yo) ++overlap;
				for (int v = 0; v < 2; ++v)
					if (u.out[v].x0 > u.in[v].x0 || u.out[v].x1 < u.in[v].x1 || u.out[v].y0 > u.in[v].y0 || u.out[v].y1 < u.in[v].y1) ++lost;
				for (int i = 0; i < 64; ++i)
					for (int j = 0; j < 16; ++j)
					{
						const float px = (i + 0.37f) * W / 64.0f, py = (j + 0.41f) * 4000.0f / 16.0f;
						if (InRegion(u.out[0], L, px, py) || InRegion(u.out[1], L, px, py)) cov[i][j] = true;
					}
			}
			for (int i = 0; i < 64; ++i) for (int j = 0; j < 16; ++j)
				if (!cov[i][j])
				{
					if (!uncovered++)
						printf("uncovered: views L %.0f..%.0f R %.0f..%.0f (y %.0f..%.0f), move %.0f %.0f, sample %.0f %.0f\n",
							u.in[left ? 0 : 1].x0, u.in[left ? 0 : 1].x1, u.in[left ? 1 : 0].x0, u.in[left ? 1 : 0].x1, y0, y0 + ht, dx, dy,
							(i + 0.37f) * W / 64.0f, (j + 0.41f) * 4000.0f / 16.0f);
				}
		}
		CHECK(cases == 3200 && overlap == 0 && lost == 0 && uncovered == 0);
		if (overlap || lost || uncovered) printf("two views: %d cases, %d overlap, %d lost, %d uncovered samples\n", cases, overlap, lost, uncovered);
		// G. two views whose own boxes already meet: left as they are
		LbWiden m; memset(&m, 0, sizeof(m));
		m.views = 2; m.in[0] = LbBox{ 0, 0, 5000, 1000 }; m.in[1] = LbBox{ 5050, 0, 9000, 1000 }; m.strip = -1;
		m.havePrev = true; m.prev = m.in[0]; m.prev.x0 -= 100; m.prev.x1 -= 100;
		LbWidenBoxes(p, &m);
		CHECK(!m.changed && Same(m.out[0], m.in[0]) && Same(m.out[1], m.in[1]));
		// H. the inner box: strictly inside the open region, at most 1 unit short of it; clamping
		int16_t ib[4];
		CHECK(LbInnerBox(LbBox{ 100.0f, 200.0f, 300.0f, 400.0f }, 64.0f, ib) && ib[0] == 37 && ib[1] == 137 && ib[2] == 363 && ib[3] == 463);
		CHECK(LbInnerBox(LbBox{ 100.5f, -200.25f, 300.75f, 400.0f }, 64.0f, ib) && ib[0] == 37 && ib[1] == -264 && ib[2] == 364 && ib[3] == 463);
		CHECK(!LbInnerBox(LbBox{ -40000.0f, 0.0f, 100.0f, 50000.0f }, 64.0f, ib) && ib[0] == -32767 && ib[3] == 32767 && ib[2] == 163);
		CHECK(!LbInnerBox(LbBox{ 40000.0f, 0.0f, 50000.0f, 10.0f }, 64.0f, ib) && ib[0] > ib[2]);   // beyond int16: empty
		printf("landmark_box_test: widening: done\n");
	}

	// ---- 3. the pass-through on a fake type-34 list ---------------------------------------------------------------------
	{
		ResetList();
		LbWorld w = World();
		LandmarkBox_TestUse(&w);
		const uint32_t other = Register((uint32_t)(uintptr_t)g_other, (uint32_t)(uintptr_t)FakeListener);
		const uint32_t vn = Register((uint32_t)(uintptr_t)g_vis, (uint32_t)(uintptr_t)FakeListener);
		const uint32_t LST = (uint32_t)(uintptr_t)FakeListener, PASS = (uint32_t)(uintptr_t)LandmarkBox_Pass(), INERT = (uint32_t)(uintptr_t)LandmarkBox_Inert();
		static unsigned char snap[LB_SNAP_BYTES];
		LbBox b[2] = { { 1000.0f, 500.0f, 3000.0f, 2000.0f }, { 0, 0, 0, 0 } };
		// A. the key off: nothing touched; the box is still read for the tap
		LandmarkBoxEnv e = Env(0);
		Snap(snap, 1, b); Walk(snap);
		LandmarkBox_OnPresent(e);
		CHECK(g_nodes[vn].fn == LST && g_nodes[other].fn == LST && St().swaps == 0);
		uint32_t flags = 0, calls = 0; int16_t box[2][4];
		LandmarkBox_TapBox(&flags, box, &calls);
		CHECK(flags == VPMTAP_BOX_VALID && calls == 0 && box[0][0] == 937 && box[0][1] == 437 && box[0][2] == 3063 && box[0][3] == 2063);
		CHECK(LogHas("landmark_box: landmark_box=0: the vis system's node keeps the EXE's own listener"));
		// B. the key on: only the vis object's node is swapped, under the lock
		e = Env(1);
		LandmarkBox_OnPresent(e);
		CHECK(g_nodes[vn].fn == PASS && g_nodes[other].fn == LST && St().swaps == 1 && g_lock == 0);
		CHECK(LogHas("landmark_box: the vis system's views listener node 1 (type 34, list of 2, channel 0) now calls the pass-through (swap 1)"));
		// C. not owned (the server does not draw the class): the snapshot passes as it is
		Snap(snap, 1, b); Walk(snap);
		CHECK(Same(SysBox(0), b[0]) && St().widened == 0 && memcmp(g_vis + LB_SYS_COPY, snap, LB_SNAP_BYTES) == 0);
		LandmarkBox_OnPresent(e);
		LandmarkBox_TapBox(&flags, box, &calls);
		CHECK(flags == VPMTAP_BOX_VALID && calls == 1);
		// D. owned, the camera moves +100 in x: the vis system gets the box grown 214 to the right; the other object the EXE's
		LandmarkBox_SetOwned(true);
		Snap(snap, 1, b); Walk(snap);                                   // the first owned snapshot: no previous box yet
		CHECK(Same(SysBox(0), b[0]));
		LbBox m = b[0]; m.x0 += 100.0f; m.x1 += 100.0f;
		Snap(snap, 1, &m); Walk(snap);
		LbBox got = SysBox(0);
		CHECK(got.x0 == m.x0 && got.x1 == m.x1 + 214.0f && got.y0 == m.y0 && got.y1 == m.y1 && St().widened == 1);
		CHECK(memcmp(g_vis + LB_SYS_COPY + 0x10, snap + 0x10, 0x100) == 0);      // the rest of the snapshot unchanged
		const float* om = (const float*)(g_other + LB_SYS_COPY + LB_SNAP_MAX);
		CHECK(om[0] == m.x1);                                           // the other listener saw the EXE's own snapshot
		LandmarkBox_OnPresent(e);
		LandmarkBox_TapBox(&flags, box, &calls);
		CHECK(flags == (VPMTAP_BOX_VALID | VPMTAP_BOX_PATCHED) && (calls & 0xFFFFu) == 2 && box[0][2] == (int16_t)(m.x1 + 214.0f + 64.0f - 1.0f));
		// E. a new load: the sweep waits for LB_SWEEP_SETTLE owned Presents, then one strip per snapshot (4 strips)
		e.gridSeq = 2;
		for (int i = 0; i < LB_SWEEP_SETTLE + 1; ++i) { LandmarkBox_SetOwned(true); LandmarkBox_OnPresent(e); }
		CHECK(LogHas("landmark_box: load (grid seq 2): the sweep of the world in 4 strips starts"));
		for (int k = 0; k < 4; ++k)
		{
			Snap(snap, 1, &m); Walk(snap);
			got = SysBox(0);
			const float sx0 = 2048.0f * k, sx1 = 2048.0f * (k + 1);
			CHECK(got.x0 == (sx0 < m.x0 ? sx0 : m.x0) && got.x1 == (sx1 > m.x1 ? sx1 : m.x1) && got.y0 == 0.0f && got.y1 == 4096.0f);
			LandmarkBox_OnPresent(e);
			LandmarkBox_TapBox(&flags, box, &calls);
			CHECK((flags & VPMTAP_BOX_SWEEP) && (calls >> 16) == (uint32_t)k + 1);
		}
		Snap(snap, 1, &m); Walk(snap);
		CHECK(Same(SysBox(0), m) && St().sweeps == 1 && St().sweepStrips == 4);
		// F. a new registration of the vis object (its earlier node beside it): the old one retires, the new one gets the
		// pass-through; the listener is called once per snapshot
		const uint32_t vn2 = Register((uint32_t)(uintptr_t)g_vis, LST);
		// installed, the list is read every LB_QUIET_PRESENTS Presents: the new node is found within that many
		int seen = -1;
		for (int i = 0; i <= LB_QUIET_PRESENTS && seen < 0; ++i) { LandmarkBox_OnPresent(e); if (g_nodes[vn2].fn == PASS) seen = i; }
		CHECK(seen >= 0 && seen <= LB_QUIET_PRESENTS);
		CHECK(g_nodes[vn].fn == INERT && g_nodes[vn2].fn == PASS && St().retired == 1 && St().swaps == 2);
		g_listenerCalls = 0;
		Snap(snap, 1, &m); Walk(snap);
		CHECK(g_listenerCalls == 2);                                    // the other object and the vis system once
		// G. a held lock: nothing written; then the key off: the listener's own word back
		e.mode = 0; g_lock = 1;
		LandmarkBox_OnPresent(e);
		CHECK(g_nodes[vn2].fn == PASS && St().lockBusy >= 1);
		g_lock = 0;
		LandmarkBox_OnPresent(e);
		CHECK(g_nodes[vn2].fn == LST && St().restored == 1 && LogHas("landmark_box: off: node 2 holds the EXE's views listener again"));
		// H. two views: both boxes into the tap
		LandmarkBox_TestUse(&w);
		ResetList();
		Register((uint32_t)(uintptr_t)g_vis, (uint32_t)(uintptr_t)FakeListener);
		LbBox two[2] = { { 7000.0f, 100.0f, 9500.0f, 900.0f }, { 7000.0f - 8191.0f, 100.0f, 9500.0f - 8191.0f, 900.0f } };
		Snap(snap, 2, two); Walk(snap);
		LandmarkBox_OnPresent(Env(1));
		LandmarkBox_TapBox(&flags, box, &calls);
		CHECK(flags == (VPMTAP_BOX_VALID | VPMTAP_BOX_TWO_VIEWS) && box[1][0] == (int16_t)(7000 - 8191 - 64 + 1) && box[1][2] == (int16_t)(9500 - 8191 + 64 - 1));
		// I. an unreadable vis object: no box
		LbWorld bad = w; bad.obj = 0x10;
		LandmarkBox_TestUse(&bad);
		LandmarkBox_OnPresent(Env(0));
		LandmarkBox_TapBox(&flags, box, &calls);
		CHECK(flags == 0 && St().readFaults == 1);
		LandmarkBox_TestUse(nullptr);
		printf("landmark_box_test: pass-through: done\n");
	}

	if (g_fails) { printf("landmark_box_test: FAILED %d of %d checks\n--- log ---\n%s", g_fails, g_checks, g_logText.c_str()); return 1; }
	printf("landmark_box_test: OK %d checks\n", g_checks);
	return 0;
}
