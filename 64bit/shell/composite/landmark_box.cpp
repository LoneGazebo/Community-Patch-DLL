// landmark_box.cpp - the EXE's landmark cull box under the patch (ticket 0792; contract and behaviour: landmark_box.h).
// Written 2026-11-27 for this repository (GPL-3.0-or-later). What the EXE's objects are and why each byte pattern below is
// checked: research/05-graphics-composition/landmark-renderer.md 7.7.1 and 7.7.2 (behaviour, D83; nothing of the EXE is
// in this file but the patterns' few bytes, as in farm_guard.cpp).
//
// Threads: the pass-through runs on the EXE's main thread (the views snapshot builder calls the type-34 walk at the end
// of UpdateViews), and so does LandmarkBox_OnPresent (the Present hook); the counters are plain. The listener list is
// changed by the EXE only under the A manager's registration lock; the Present takes that lock (one try: a held lock
// means this Present writes nothing) before it writes a node. The EXE's listener is never called inside a __try: a fault
// in the EXE's own code stays the EXE's (the proxy's crash filter, D118/D119).
#include "landmark_box.h"
#include <math.h>
#include <float.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "shell_exe.h"   // the EXE build table (epic 0590)
#include "shell_model_tap.h"   // VPMTAP_BOX_* (the tap header's box)

// ---- the byte patterns (R(name) = 4 bytes holding the symbol's address in the running build; C(name) = a call's target;
// gen_table.py checks every row on both builds through exebuild/patterns.txt) ------------------------------------------
#define X(sym, name, text) { sym, name, text },
static const ShellExePat kLbSigs[] = {
	X(VPX_lb_views_listener, "the views listener: the 0x84C-byte snapshot into its object + 0xFC, ret 4", "56 8B 74 24 08 57 8D B9 FC 00 00 00 B9 13 02 00 00 F3 A5 5F 5E C2 04 00")
	X(VPX_lb_views_reg_group, "the vis system's listener group: {object, views listener} to the type-34 register", "83 EC 0C 56 8D 44 24 04 8B F1 50 C7 44 24 10 R(lb_views_listener) 89 74 24 0C E8 C(lb_views_register)")
	X(VPX_lb_views_register, "the type-34 register of the A manager: lock, list [lists + [index] * 0x600], add, unlock", "F6 05 R(fg_a_lockinit) 01 75 11 83 0D R(fg_a_lockinit) 01 C7 05 R(fg_a_lock) 00 00 00 00 56 8B 35 R(fg_iat_interlockedcompareexchange) 6A 00 6A 01 68 R(fg_a_lock) FF D6 85 C0 75 F1 8B 0D R(qg_channel_index) 8B 44 24 08 69 C9 00 06 00 00 8B 89 R(lb_views_lists) 50 E8 ?? ?? ?? ?? C7 05 R(fg_a_lock) 00 00 00 00 5E C3")
	X(VPX_lb_vis_init, "the vis system's init: the listener group on its object first", "83 EC 1C 53 55 56 57 8B D9 E8 C(lb_views_reg_group)")
	X(VPX_lb_vis_site, "the engine's start-up: the vis system's reset and init on the vis object", "B9 R(lb_vis_obj) E8 ?? ?? ?? ?? B9 R(lb_vis_obj) E8 C(lb_vis_init)")
	X(VPX_lb_render, "Render Landmarks: the literal, view 0's and view 1's box at +0x82C / +0x85C widened by it", "83 EC 30 F3 0F 10 05 R(lb_literal_64) 53 55 56 8B F1 F3 0F 10 8E 2C 08 00 00 F3 0F 5C C8 F3 0F 11 4C 24 1C F3 0F 10 8E 30 08 00 00 F3 0F 5C C8 F3 0F 11 4C 24 20 F3 0F 10 8E 5C 08 00 00 F3 0F 58 C8 F3 0F 11 4C 24 24 F3 0F 10 8E 60 08 00 00 F3 0F 58 C8 F3 0F 11 4C 24 28 F3 0F 10 8E 38 08 00 00 F3 0F 5C C8 F3 0F 11 4C 24 2C F3 0F 10 8E 3C 08 00 00 F3 0F 5C C8 F3 0F 11 4C 24 30 F3 0F 10 8E 68 08 00 00")
	X(VPX_lb_render_count, "Render Landmarks: the view count +0x90C, at most 2", "8B 86 0C 09 00 00 F3 0F 58 C8 F3 0F 11 4C 24 3C 89 7C 24 1C 89 44 24 10 83 F8 02 72 08 C7 44 24 10 02 00 00 00")
	X(VPX_lb_render_origin, "Render Landmarks: the origin +0x470 of entry + 8 strictly inside view 0's or view 1's box", "F3 0F 10 82 70 04 00 00 F3 0F 10 8A 74 04 00 00 33 C0 8D 4C 24 24 0F 2F 41 FC 76 19 0F 2F 09 76 14 F3 0F 10 59 04 0F 2F D8 76 0A F3 0F 10 59 08 0F 2F D9 77 0C 40 83 C1 10 83 F8 02 72 D8")
	X(VPX_lb_snap_post, "the views snapshot builder: the type-34 handler called with the snapshot", "A1 R(qg_channel_index) 69 C0 00 06 00 00 05 ?? ?? ?? ?? 8B 50 04 89 8C 24 64 08 00 00 52 8B 10 8D 4C 24 54 51 FF D2")
	X(VPX_lb_snap_box, "the views snapshot builder: the unclamped box globals into the snapshot's +0x730 / +0x760", "B9 0C 00 00 00 BE ?? ?? ?? ?? 8D BC 24 80 07 00 00 F3 A5 B9 0C 00 00 00 BE ?? ?? ?? ?? 8D BC 24 B0 07 00 00 F3 A5")
};
#undef X
#define LB_NSIGS ((int)(sizeof(kLbSigs) / sizeof(kLbSigs[0])))
static const int kLbNeed[] = { VPX_lb_views_listener, VPX_lb_views_reg_group, VPX_lb_views_register, VPX_lb_views_lists,
	VPX_lb_vis_obj, VPX_lb_vis_init, VPX_lb_vis_site, VPX_lb_render, VPX_lb_render_count, VPX_lb_render_origin, VPX_lb_snap_post,
	VPX_lb_snap_box, VPX_lb_literal_64, VPX_fg_a_lockinit, VPX_fg_a_lock, VPX_qg_channel_index, VPX_fg_type_handler,
	VPX_fg_iat_interlockedcompareexchange, VPX_cam_aabb };
#define LB_NNEED ((int)(sizeof(kLbNeed) / sizeof(kLbNeed[0])))

// ---- state (the EXE's main thread) -----------------------------------------------------------------------------------
static LbWorld g_w;
static bool g_ready, g_dead, g_test, g_refusedLogged, g_validLogged;
static LbListenerFn g_fn;                     // the EXE's views listener as a function
static void (*g_log)(const char* fmt, ...);
static LbStats g_st;
static LbParams g_p = { 16, 64.0f, 1.5f, 2048.0f };
static volatile bool g_want;                  // the node should hold the pass-through (landmark_box = 1, sites matched)
static volatile bool g_owned;                 // the model filter's latch drops the landmark class
static int g_wantLogged = -1;
static uint32_t g_ownedRun;                   // Presents in a row with the class owned
static uint32_t g_gridSeq;                    // the load the sweep was made for
static bool g_sweepPending;
static volatile LONG g_sweepNext = -1;        // the next strip to hand (-1 none)
static int g_sweepTotal;
static bool g_havePrev;
static LbBox g_prev;
static uint32_t g_callsFrame, g_sweepFrame;   // since the last Present: pass-through calls, the last strip + 1
static bool g_patchedLast;                    // the last box handed was the patch's
static LbBox g_handed[2];                     // the last boxes handed (raw), for the mismatch count
static int g_handedViews;
// the box of this Present for the tap
static uint32_t g_tapFlags, g_tapCalls;
static int16_t g_tapBox[2][4];
static DWORD g_lineTick;
static uint32_t g_lineCalls;
static unsigned char g_copy[LB_SNAP_BYTES];
static int g_quiet;                           // Presents before the list is read again (the node held the pass-through)
static bool g_lastWant;   // the snapshot handed on (main thread only; the listener copies it at once)

static void L(const char* fmt, ...)
{
	if (!g_log) return;
	char b[1600];
	va_list ap; va_start(ap, fmt); _vsnprintf_s(b, _TRUNCATE, fmt, ap); va_end(ap);
	g_log("%s", b);
}

static bool SafeCopy(uintptr_t src, void* dst, size_t n)
{
	__try { memcpy(dst, (const void*)src, n); return true; }
	__except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

// ---- addresses and patterns ------------------------------------------------------------------------------------------
int LandmarkBox_PatternCount() { return LB_NSIGS; }

bool LandmarkBox_CheckPatterns(uint32_t base, int build, char* why, size_t whyCap)
{
	for (int i = 0; i < LB_NNEED; ++i)
		if (!ShellExeVa(build, kLbNeed[i]))
		{
			_snprintf_s(why, whyCap, _TRUNCATE, "symbol %s is not carried to %s", VpExeSymName(kLbNeed[i]), VpExeBuildLabel(build));
			return false;
		}
	if (ShellExeVa(build, VPX_lb_views_lists) != ShellExeVa(build, VPX_qg_channel_index) + LB_LISTS_OFF)
	{
		_snprintf_s(why, whyCap, _TRUNCATE, "type 34's list slot is not the A manager's index + 0x%X on %s", LB_LISTS_OFF, VpExeBuildLabel(build));
		return false;
	}
	return ShellExeCheck(build, base, kLbSigs, LB_NSIGS, why, whyCap);
}

bool LandmarkBox_WorldFromBase(int build, uint32_t base, LbWorld* w)
{
	for (int i = 0; i < LB_NNEED; ++i)
		if (!ShellExeVa(build, kLbNeed[i])) return false;
	memset(w, 0, sizeof(*w));
	w->lockInit = ShellExeAddr(build, VPX_fg_a_lockinit, base);
	w->lock = ShellExeAddr(build, VPX_fg_a_lock, base);
	w->mgr = ShellExeAddr(build, VPX_qg_channel_index, base);
	w->trampoline = ShellExeAddr(build, VPX_fg_type_handler, base);
	w->listener = ShellExeAddr(build, VPX_lb_views_listener, base);
	w->obj = ShellExeAddr(build, VPX_lb_vis_obj, base);
	w->aabb = ShellExeAddr(build, VPX_cam_aabb, base);
	float lit = 0.0f;
	if (!SafeCopy(ShellExeAddr(build, VPX_lb_literal_64, base), &lit, sizeof(lit)) || !(lit > 0.0f && lit < 4096.0f)) return false;
	w->literal = lit;
	return true;
}

uint32_t LandmarkBox_ImageBytes(int build) { return ShellExeSpan(build, kLbSigs, LB_NSIGS); }

bool LandmarkBox_WritePatterns(int build, uint32_t base, uint32_t imageBytes, int broken)
{
	return ShellExeLay(build, base, imageBytes, kLbSigs, LB_NSIGS, broken);
}

// ---- the widening (pure) ---------------------------------------------------------------------------------------------
static bool Finite(const LbBox& b)
{
	return _finite(b.x0) && _finite(b.y0) && _finite(b.x1) && _finite(b.y1) && b.x0 <= b.x1 && b.y0 <= b.y1 &&
	       fabsf(b.x0) < 1e6f && fabsf(b.x1) < 1e6f && fabsf(b.y0) < 1e6f && fabsf(b.y1) < 1e6f;
}
static float Minf(float a, float b) { return a < b ? a : b; }
static float Maxf(float a, float b) { return a > b ? a : b; }

void LbWidenBoxes(const LbParams& p, LbWiden* w)
{
	const int n = w->views < 1 ? 0 : w->views > 2 ? 2 : w->views;
	w->jump = w->changed = false;
	w->grow[0] = w->grow[1] = w->grow[2] = w->grow[3] = 0.0f;
	for (int v = 0; v < 2; ++v) w->out[v] = w->in[v];
	if (!n) return;
	for (int v = 0; v < n; ++v) if (!Finite(w->in[v])) return;
	// the motion margin: the side the view-0 box's centre moved to since the last snapshot, motion x gain + lead (at most cap)
	if (w->havePrev && Finite(w->prev))
	{
		const float dx = 0.5f * ((w->in[0].x0 + w->in[0].x1) - (w->prev.x0 + w->prev.x1));
		const float dy = 0.5f * ((w->in[0].y0 + w->in[0].y1) - (w->prev.y0 + w->prev.y1));
		if (fabsf(dx) > LB_JUMP || fabsf(dy) > LB_JUMP) w->jump = true;
		else
		{
			const float cap = Maxf(0.0f, p.cap), lead = Maxf(0.0f, p.lead), gain = Maxf(0.0f, p.gain);
			if (dx < -0.5f) w->grow[0] = Minf(cap, -dx * gain + lead);
			if (dx > 0.5f) w->grow[1] = Minf(cap, dx * gain + lead);
			if (dy < -0.5f) w->grow[2] = Minf(cap, -dy * gain + lead);
			if (dy > 0.5f) w->grow[3] = Minf(cap, dy * gain + lead);
		}
	}
	// the wanted boxes: the motion margin, then the sweep strip (each view takes the part of the strip on its side)
	LbBox want[2];
	for (int v = 0; v < n; ++v)
	{
		want[v] = w->in[v];
		want[v].x0 -= w->grow[0]; want[v].x1 += w->grow[1];
		want[v].y0 -= w->grow[2]; want[v].y1 += w->grow[3];
	}
	const bool sweep = w->haveWorld && Finite(w->world) && w->strips > 0 && w->strip >= 0 && w->strip < w->strips;
	LbBox strip = { 0, 0, 0, 0 };
	if (sweep)
	{
		const float s = (w->world.x1 - w->world.x0) / (float)w->strips;
		strip.x0 = w->world.x0 + s * (float)w->strip; strip.x1 = w->strip == w->strips - 1 ? w->world.x1 : strip.x0 + s;
		strip.y0 = w->world.y0; strip.y1 = w->world.y1;
	}
	if (n == 1)
	{
		if (sweep)
		{
			want[0].x0 = Minf(want[0].x0, strip.x0); want[0].x1 = Maxf(want[0].x1, strip.x1);
			want[0].y0 = Minf(want[0].y0, strip.y0); want[0].y1 = Maxf(want[0].y1, strip.y1);
		}
		w->out[0] = want[0];
	}
	else
	{
		// two views (a wrapping map): L the one further left, R the other; each grows freely on its outer side, and the gap
		// between them is shared so that the raw boxes stay LB_FACING_GAP apart (the walk's test regions then only touch)
		const int Li = w->in[0].x0 <= w->in[1].x0 ? 0 : 1, Ri = 1 - Li;
		const LbBox& iL = w->in[Li]; const LbBox& iR = w->in[Ri];
		const float room = iR.x0 - iL.x1 - LB_FACING_GAP;
		if (room < 0.0f) return;   // the EXE's own boxes already meet: leave them as they are
		LbBox oL = want[Li], oR = want[Ri];
		if (sweep)
		{
			const float split = iL.x1 + 0.5f * LB_FACING_GAP;   // strip parts left of it are L's, right of it R's
			if (strip.x0 < split)
			{
				oL.x0 = Minf(oL.x0, strip.x0); oL.x1 = Maxf(oL.x1, Minf(strip.x1, iR.x0 - LB_FACING_GAP));
				oL.y0 = Minf(oL.y0, strip.y0); oL.y1 = Maxf(oL.y1, strip.y1);
			}
			if (strip.x1 > split)
			{
				oR.x1 = Maxf(oR.x1, strip.x1); oR.x0 = Minf(oR.x0, Maxf(strip.x0, iL.x1 + LB_FACING_GAP));
				oR.y0 = Minf(oR.y0, strip.y0); oR.y1 = Maxf(oR.y1, strip.y1);
			}
		}
		// the facing sides: L's growth to the right and R's to the left share `room`
		float gL = Maxf(0.0f, oL.x1 - iL.x1), gR = Maxf(0.0f, iR.x0 - oR.x0);
		if (gL + gR > room)
		{
			const float aL = Minf(gL, Maxf(0.5f * room, room - gR));
			gR = Minf(gR, room - aL); gL = aL;
			oL.x1 = iL.x1 + gL; oR.x0 = iR.x0 - gR;
		}
		// the strip's rows for every view whose final x range meets it: a facing side cut by the share above may leave part
		// of the strip to the other view, which then needs the strip's y range too
		if (sweep)
		{
			LbBox* o[2] = { &oL, &oR };
			for (int k = 0; k < 2; ++k)
				if (o[k]->x1 + 0.5f * LB_FACING_GAP >= strip.x0 && o[k]->x0 - 0.5f * LB_FACING_GAP <= strip.x1)
				{
					o[k]->y0 = Minf(o[k]->y0, strip.y0); o[k]->y1 = Maxf(o[k]->y1, strip.y1);
				}
		}
		w->out[Li] = oL; w->out[Ri] = oR;
	}
	for (int v = 0; v < n; ++v)
		if (memcmp(&w->out[v], &w->in[v], sizeof(LbBox)) != 0) w->changed = true;
}

bool LbInnerBox(const LbBox& b, float Lw, int16_t out[4])
{
	const float v[4] = { b.x0 - Lw, b.y0 - Lw, b.x1 + Lw, b.y1 + Lw };
	bool ok = true;
	for (int i = 0; i < 4; ++i)
		if (!_finite(v[i])) { out[0] = out[1] = 1; out[2] = out[3] = 0; return false; }
	// strictly inside the open region: the smallest integer above a minimum, the largest below a maximum
	double r[4] = { floor((double)v[0]) + 1.0, floor((double)v[1]) + 1.0, ceil((double)v[2]) - 1.0, ceil((double)v[3]) - 1.0 };
	bool empty = false;
	for (int i = 0; i < 4; ++i)
	{
		// a minimum may only rise and a maximum only fall (inward); the other way the box is empty in int16
		if (r[i] < -32767.0) { if (i >= 2) empty = true; r[i] = -32767.0; ok = false; }
		if (r[i] > 32767.0) { if (i < 2) empty = true; r[i] = 32767.0; ok = false; }
		out[i] = (int16_t)r[i];
	}
	if (empty) { out[0] = out[1] = 1; out[2] = out[3] = 0; }
	return ok;
}

// ---- the pass-through (main thread, inside the EXE's UpdateViews) -----------------------------------------------------
static void ReadBoxes(const unsigned char* s, int* views, LbBox b[2])
{
	uint32_t n; memcpy(&n, s + LB_SNAP_VIEWS, 4);
	*views = n > 2 ? 2 : (int)n;
	for (int v = 0; v < 2; ++v)
	{
		const float* mn = (const float*)(s + LB_SNAP_MIN + 0xC * v);
		const float* mx = (const float*)(s + LB_SNAP_MAX + 0xC * v);
		b[v].x0 = mn[0]; b[v].y0 = mn[1]; b[v].x1 = mx[0]; b[v].y1 = mx[1];
	}
}
static void WriteBoxes(unsigned char* s, const LbBox b[2], int views)
{
	for (int v = 0; v < views; ++v)
	{
		float* mn = (float*)(s + LB_SNAP_MIN + 0xC * v);
		float* mx = (float*)(s + LB_SNAP_MAX + 0xC * v);
		mn[0] = b[v].x0; mn[1] = b[v].y0; mx[0] = b[v].x1; mx[1] = b[v].y1;
	}
}

// The copy and the widening under SEH (no EXE code is called here). Returns the snapshot to hand on.
static const void* Prepare(const void* snap)
{
	if (!SafeCopy((uintptr_t)snap, g_copy, LB_SNAP_BYTES)) { g_st.copyFaults++; return snap; }
	LbWiden w;
	memset(&w, 0, sizeof(w));
	ReadBoxes(g_copy, &w.views, w.in);
	w.havePrev = g_havePrev; w.prev = g_prev;
	const LONG k = g_sweepNext;
	if (k >= 0 && k < g_sweepTotal)
	{
		float a[6];
		if (SafeCopy(g_w.aabb, a, sizeof(a))) { w.haveWorld = true; w.world.x0 = a[0]; w.world.y0 = a[1]; w.world.x1 = a[3]; w.world.y1 = a[4]; }
		w.strip = (int)k; w.strips = g_sweepTotal;
	}
	else w.strip = -1;
	LbWidenBoxes(g_p, &w);
	if (w.views >= 1 && Finite(w.in[0])) { g_havePrev = true; g_prev = w.in[0]; }
	if (w.jump) g_st.jumps++;
	if (w.strip >= 0)
	{
		g_sweepFrame = (uint32_t)w.strip + 1;
		g_st.sweepStrips++;
		InterlockedExchange(&g_sweepNext, k + 1 >= g_sweepTotal ? -1 : k + 1);
		if (k + 1 >= g_sweepTotal) g_st.sweeps++;
	}
	g_st.growSum += (double)(w.grow[0] + w.grow[1] + w.grow[2] + w.grow[3]);
	g_handedViews = w.views;
	g_handed[0] = w.out[0]; g_handed[1] = w.out[1];
	g_patchedLast = w.changed;
	if (!w.changed) return snap;
	WriteBoxes(g_copy, w.out, w.views);
	g_st.widened++;
	return g_copy;
}

static void __fastcall LbPass(void* obj, void* edx, void* snap)
{
	g_st.calls++;
	g_callsFrame++;
	const void* s = snap;
	if (g_want && g_owned) s = Prepare(snap);
	else { g_patchedLast = false; g_havePrev = false; g_handedViews = 0; }
	g_fn(obj, edx, (void*)s);   // the EXE's listener, same object, outside any __try
}
static void __fastcall LbInert(void*, void*, void*) {}
LbListenerFn LandmarkBox_Pass() { return LbPass; }
LbListenerFn LandmarkBox_Inert() { return LbInert; }

// ---- the node word -------------------------------------------------------------------------------------------------------
enum { LB_MAX_NODES = 8 };
struct LbScan
{
	int ok;
	uint32_t channel, count, n;
	uintptr_t fnWord[LB_MAX_NODES], fn[LB_MAX_NODES];
	uint32_t idx[LB_MAX_NODES];
	char why[128];
};
static void Scan(LbScan* s)
{
	memset(s, 0, sizeof(*s));
	s->channel = *(const uint32_t*)g_w.mgr;
	if (s->channel >= 16) { _snprintf_s(s->why, _TRUNCATE, "channel index %u", s->channel); return; }
	const uintptr_t slot = g_w.mgr + LB_SLOT_OFF + (uintptr_t)s->channel * LB_STRIDE;
	const uintptr_t handler = *(const uint32_t*)slot, list = *(const uint32_t*)(slot + 4);
	if (!list) { s->ok = 1; return; }
	if (handler != g_w.trampoline) { _snprintf_s(s->why, _TRUNCATE, "type 34's handler is not the listener walk"); return; }
	const uint32_t* L4 = (const uint32_t*)list;
	const uintptr_t data = L4[2];
	const uint32_t size = L4[3], cap = L4[4], head = L4[6];
	s->count = L4[5];
	if (s->count > size || size > cap || cap > 65536u || (s->count && !data))
	{ _snprintf_s(s->why, _TRUNCATE, "list not plausible (count %u, size %u, capacity %u)", s->count, size, cap); return; }
	uint32_t idx = head;
	const uintptr_t pass = (uintptr_t)LbPass, inert = (uintptr_t)LbInert;
	for (uint32_t i = 0; i < s->count; ++i)
	{
		if (idx >= size) { _snprintf_s(s->why, _TRUNCATE, "node index past the list (step %u)", i); return; }
		const uintptr_t node = data + (uintptr_t)idx * 20u;
		const uintptr_t o = *(const uint32_t*)(node + 0x0C), f = *(const uint32_t*)(node + 0x10);
		if (o == g_w.obj && (f == g_w.listener || f == pass || f == inert))
		{
			if (s->n >= LB_MAX_NODES) { _snprintf_s(s->why, _TRUNCATE, "more than %u nodes of the vis object", LB_MAX_NODES); return; }
			s->idx[s->n] = idx; s->fnWord[s->n] = node + 0x10; s->fn[s->n] = f; s->n++;
		}
		idx = *(const uint32_t*)node;
	}
	s->ok = 1;
}
static bool ScanSafe(LbScan* s)
{
	__try { Scan(s); return true; }
	__except (EXCEPTION_EXECUTE_HANDLER) { s->ok = 0; _snprintf_s(s->why, _TRUNCATE, "the list's read faulted"); return false; }
}
static int TakeLock()
{
	__try
	{
		if (!(*(volatile const uint8_t*)g_w.lockInit & 1)) return -1;
		return InterlockedCompareExchange((volatile LONG*)g_w.lock, 1, 0) == 0 ? 1 : 0;
	}
	__except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
static void DropLock() { __try { InterlockedExchange((volatile LONG*)g_w.lock, 0); } __except (EXCEPTION_EXECUTE_HANDLER) {} }
static bool Cas(uintptr_t word, uintptr_t from, uintptr_t to)
{
	__try { return (uintptr_t)InterlockedCompareExchange((volatile LONG*)word, (LONG)to, (LONG)from) == from; }
	__except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

// want: every node of the vis object holding the listener gets the pass-through (one of an earlier registration beside a
// new one retires to the inert word); not want: the pass-through back to the listener (more go inert).
static void Maintain(bool want)
{
	LbScan s;
	if (!ScanSafe(&s) || !s.ok) return;
	const uintptr_t pass = (uintptr_t)LbPass, inert = (uintptr_t)LbInert;
	uint32_t nO = 0, nP = 0;
	for (uint32_t i = 0; i < s.n; ++i) { if (s.fn[i] == g_w.listener) nO++; else if (s.fn[i] == pass) nP++; }
	if (want ? nO == 0 : nP == 0)
	{
		if (want) g_quiet = LB_QUIET_PRESENTS;   // installed: the list is read again in LB_QUIET_PRESENTS Presents (it has ~1,800 nodes)
		return;
	}
	const int lk = TakeLock();
	if (lk <= 0) { if (lk == 0) g_st.lockBusy++; return; }
	const bool read = ScanSafe(&s);
	if (!read || !s.ok)
	{
		DropLock();
		if (g_st.scanBad++ == 0) L("landmark_box: LOUD: type 34's listener list is not as expected (%s): no node written", s.why);
		return;
	}
	nO = nP = 0;
	for (uint32_t i = 0; i < s.n; ++i) { if (s.fn[i] == g_w.listener) nO++; else if (s.fn[i] == pass) nP++; }
	char msg[3][240]; int nm = 0;
	if (want)
	{
		if (nO && nP)
			for (uint32_t i = 0; i < s.n; ++i)
				if (s.fn[i] == pass && Cas(s.fnWord[i], pass, inert))
				{
					g_st.retired++;
					if (nm < 3) _snprintf_s(msg[nm++], _TRUNCATE, "landmark_box: node %u of an earlier registration retired (the EXE's unregister could not find it)", s.idx[i]);
				}
		for (uint32_t i = 0; i < s.n; ++i)
			if (s.fn[i] == g_w.listener && Cas(s.fnWord[i], g_w.listener, pass))
			{
				g_st.swaps++;
				if (nm < 3) _snprintf_s(msg[nm++], _TRUNCATE, "landmark_box: the vis system's views listener node %u (type 34, list of %u, channel %u) now calls "
					"the pass-through (swap %u)", s.idx[i], s.count, s.channel, g_st.swaps);
			}
	}
	else
	{
		bool first = true;
		for (uint32_t i = 0; i < s.n; ++i)
			if (s.fn[i] == pass && Cas(s.fnWord[i], pass, (first && !nO) ? g_w.listener : inert))
			{
				if (first && !nO) { g_st.restored++; if (nm < 3) _snprintf_s(msg[nm++], _TRUNCATE, "landmark_box: off: node %u holds the EXE's views listener again", s.idx[i]); }
				else g_st.retired++;
				first = false;
			}
	}
	DropLock();
	for (int i = 0; i < nm; ++i) L("%s", msg[i]);
}

// ---- the Present ---------------------------------------------------------------------------------------------------------
static bool ReadyCheck(const LandmarkBoxEnv& env)
{
	if (g_dead) return false;
	if (g_ready) return true;
	if (g_test) return false;
	if (env.exeValidated == 0 || !env.exeBase) return false;
	if (env.exeValidated < 0)
	{
		if (!g_validLogged) { g_validLogged = true; L("landmark_box: off: the composite did not validate the EXE (another build): the EXE's own landmark boxes, no box in the tap"); }
		return false;
	}
	char why[256] = "";
	static const int kBuildNeed[] = { VPX_lb_views_listener };
	const int build = ShellExeResolve(env.exeBase, kBuildNeed, 1, why, sizeof(why));
	if (build < 0 || !LandmarkBox_CheckPatterns(env.exeBase, build, why, sizeof(why)) || !LandmarkBox_WorldFromBase(build, env.exeBase, &g_w))
	{
		g_dead = true; g_st.dead = 1;
		L("landmark_box: LOUD: REFUSED: %s - the EXE's own landmark boxes stay, and the model tap carries no box (nothing read or written)",
		  why[0] ? why : "the walk's literal could not be read");
		return false;
	}
	g_fn = (LbListenerFn)g_w.listener;
	g_ready = true; g_st.ready = 1;
	L("landmark_box: %d byte patterns match (%s): the vis system 0x%08X, its views listener 0x%08X on type 34 of the A manager; the "
	  "walk's widening %.1f; the box of every frame goes into the model tap's header", LB_NSIGS, VpExeBuildLabel(build), (unsigned)g_w.obj,
	  (unsigned)g_w.listener, g_w.literal);
	return true;
}

// The system's own copy of the boxes the frame's walk tested, as the tap's inner boxes.
static void ReadTapBox()
{
	g_tapFlags = 0; g_tapCalls = 0; memset(g_tapBox, 0, sizeof(g_tapBox));
	unsigned char s[LB_SNAP_BYTES];
	g_st.reads++;
	if (!SafeCopy(g_w.obj + LB_SYS_COPY, s, sizeof(s))) { g_st.readFaults++; return; }
	int views = 0; LbBox b[2];
	ReadBoxes(s, &views, b);
	if (views < 1 || !Finite(b[0]) || (views > 1 && !Finite(b[1]))) { g_st.notFinite++; return; }
	bool ok = LbInnerBox(b[0], g_w.literal, g_tapBox[0]);
	if (views > 1) ok = LbInnerBox(b[1], g_w.literal, g_tapBox[1]) && ok;
	g_tapFlags = VPMTAP_BOX_VALID | (views > 1 ? VPMTAP_BOX_TWO_VIEWS : 0u) | (ok ? 0u : VPMTAP_BOX_CLAMPED) |
	             (g_patchedLast ? VPMTAP_BOX_PATCHED : 0u) | (g_sweepFrame ? VPMTAP_BOX_SWEEP : 0u);
	if (!ok) g_st.clamped++;
	g_tapCalls = (g_callsFrame > 0xFFFFu ? 0xFFFFu : g_callsFrame) | (g_sweepFrame << 16);
	if (g_callsFrame > 1) g_st.multiCall++;
	if (g_callsFrame && g_handedViews == views)   // the walk's box is the last one handed (else something wrote it after)
		for (int v = 0; v < views; ++v)
			if (memcmp(&g_handed[v], &b[v], sizeof(LbBox)) != 0) { g_st.mismatch++; break; }
}

void LandmarkBox_SetOwned(bool owned)
{
	if (owned != g_owned) { g_owned = owned; g_havePrev = false; }
	g_ownedRun = owned ? g_ownedRun + 1 : 0;
}

void LandmarkBox_TapBox(uint32_t* flags, int16_t box[2][4], uint32_t* calls)
{
	*flags = g_tapFlags; *calls = g_tapCalls;
	memcpy(box, g_tapBox, sizeof(g_tapBox));
}

void LandmarkBox_OnPresent(const LandmarkBoxEnv& env)
{
	if (env.log) g_log = env.log;
	if (!ReadyCheck(env)) { g_tapFlags = 0; g_tapCalls = 0; return; }
	g_p.sweepStrips = env.sweepStrips < 0 ? 0 : env.sweepStrips > 256 ? 256 : env.sweepStrips;
	g_p.lead = env.lead; g_p.gain = env.gain; g_p.cap = env.cap;
	ReadTapBox();
	g_callsFrame = 0; g_sweepFrame = 0;
	// a new load: a sweep once the server draws the class for LB_SWEEP_SETTLE Presents
	if (env.gridValid && env.gridSeq != g_gridSeq) { g_gridSeq = env.gridSeq; g_sweepPending = g_p.sweepStrips > 0; InterlockedExchange(&g_sweepNext, -1); }
	if (g_sweepPending && g_want && g_owned && g_ownedRun >= LB_SWEEP_SETTLE)
	{
		g_sweepPending = false;
		g_sweepTotal = g_p.sweepStrips;
		InterlockedExchange(&g_sweepNext, 0);
		L("landmark_box: load (grid seq %u): the sweep of the world in %d strips starts (one per views snapshot)", g_gridSeq, g_sweepTotal);
	}
	const bool want = env.mode != 0;
	g_want = want;
	if ((int)want != g_wantLogged)
	{
		g_wantLogged = want ? 1 : 0;
		L("landmark_box: landmark_box=%d: %s (sweep %d strips, lead %.0f, gain %.2f, cap %.0f)", want ? 1 : 0,
		  want ? "while the server draws the landmark class, the vis system gets a box that follows the camera's motion and sweeps the world after a load"
		       : "the vis system's node keeps the EXE's own listener (the box is still read for the tap)", g_p.sweepStrips, g_p.lead, g_p.gain, g_p.cap);
	}
	if (want != g_lastWant) { g_lastWant = want; g_quiet = 0; }
	if (g_quiet > 0) g_quiet--;
	else if (want || g_st.swaps > g_st.restored) Maintain(want);
	// one line at most every 30 s while the pass-through runs
	const DWORD now = GetTickCount();
	if (g_st.calls != g_lineCalls && (!g_lineTick || now - g_lineTick >= 30000u))
	{
		g_lineTick = now ? now : 1; g_lineCalls = g_st.calls;
		L("landmark_box: %u snapshots through the pass-through (owned %s): widened %u, motion margin %.0f units in all, jumps %u, sweeps %u (%u strips), "
		  "copy faults %u; box reads %u (faults %u, not finite %u, clamped %u, frames with more than one snapshot %u, walk's box not the last handed %u); "
		  "node: swaps %u, restored %u, retired %u, lock busy %u", g_st.calls, g_owned ? "yes" : "no", g_st.widened, g_st.growSum, g_st.jumps, g_st.sweeps,
		  g_st.sweepStrips, g_st.copyFaults, g_st.reads, g_st.readFaults, g_st.notFinite, g_st.clamped, g_st.multiCall, g_st.mismatch, g_st.swaps,
		  g_st.restored, g_st.retired, g_st.lockBusy);
	}
}

void LandmarkBox_GetStats(LbStats* s) { *s = g_st; }

void LandmarkBox_TestUse(const LbWorld* w)
{
	memset(&g_st, 0, sizeof(g_st));
	g_ready = g_dead = g_test = false; g_refusedLogged = g_validLogged = false;
	g_want = g_owned = false; g_wantLogged = -1; g_ownedRun = 0; g_gridSeq = 0; g_sweepPending = false; g_sweepNext = -1; g_sweepTotal = 0;
	g_havePrev = false; g_callsFrame = g_sweepFrame = 0; g_patchedLast = false; g_handedViews = 0;
	g_tapFlags = g_tapCalls = 0; memset(g_tapBox, 0, sizeof(g_tapBox)); g_lineTick = 0; g_lineCalls = 0;
	g_quiet = 0; g_lastWant = false;
	if (!w) { memset(&g_w, 0, sizeof(g_w)); g_fn = nullptr; return; }
	g_w = *w; g_fn = (LbListenerFn)w->listener;
	g_ready = true; g_test = true; g_st.ready = 1;
}
