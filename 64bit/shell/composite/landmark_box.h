// landmark_box.h - the EXE's landmark cull box under the patch (ticket 0792, D269 step F; the Architect's retained-world
// proposal research/07-architecture-decisions/architect-2026-11-25-retained-world.md 6.2). Written 2026-11-27 for this
// repository (GPL-3.0-or-later). What the EXE's objects are and why each byte pattern is checked:
// research/05-graphics-composition/landmark-renderer.md 7.7.1 and 7.7.2 (behaviour only, D83).
//
// The EXE submits a landmark (an instanced model of material 4: improvements, farm buildings, wonders' landmarks) only
// while its origin's world x, y lies strictly inside the ground box of view 0 or view 1 (the first min(count, 2) views)
// widened by the .rdata literal 64.0. The landmark vis system (lb_vis_obj) takes those boxes each frame from the views
// snapshot (0x84C bytes) that the views snapshot builder hands, synchronously at the end of UpdateViews, to the listeners
// of event type 34 of the A manager; its listener (lb_views_listener, thiscall, one argument, ret 4) copies the whole
// snapshot into its object + 0xFC, and "Render Landmarks" (lb_render) reads the boxes there (+0x82C min x, y, z of view v
// at + 0xC v; +0x85C max; +0x90C the count).
//
// The patch swaps that listener node's function word (a data write, compare-and-swap, under the A manager's registration
// lock: the base product's own tools, D228; no instruction byte) for LandmarkBox_Pass, which hands the EXE's listener a
// copy of the snapshot whose two boxes the patch chose:
//   - a margin while the camera moves: each box grows on the side the camera moved to since the last snapshot, by that
//     motion times `gain` plus `lead` world units (at most `cap`); not at all at rest or on a jump (a move above 2,048
//     units in one snapshot);
//   - a sweep after a load: once the server draws the landmark class (the model filter's latch holds VPMODE_LANDMARKS) for
//     LB_SWEEP_SETTLE Presents, `sweepStrips` snapshots in a row each also cover one strip of the world box (cam_aabb) cut
//     across x, so the EXE submits every landmark once and the server's model store starts complete;
//   - both only while the server draws the class: otherwise every box is the EXE's own (the pass-through copies nothing).
// On a wrapping map the two views are one world width apart, and the walk stores the index of the first view whose box
// holds an origin in the draw record (the camera it is drawn with), so the two boxes stay disjoint: each grows freely on
// its outer side and the two share the gap between them (LbWidenBoxes).
//
// Exact removal (R3 of the proposal): at every Present (before the model tap's publication) the system's own box is read
// from the vis object (+0x82C / +0x85C, +0x90C), i.e. the boxes the frame's walk tested whatever wrote them, and
// LandmarkBox_TapBox gives them for the tap's header (VPModelTapFrame::boxFlags, box, boxCalls; shell_model_tap.h) as
// the inner integer box of the open test region (min - L, max + L), L the literal read from the EXE.
//
// Nothing here runs unless the 9 byte patterns match (LandmarkBox_CheckPatterns) on a build the composite validated; a
// mismatch leaves the EXE's own boxes and publishes no box (one LOUD line). Keys ([composite] of shell_composite.ini, a
// test switch; D255: a parity fix, no VP64Options key): landmark_box = 1 (0: the node keeps the EXE's own listener, the box
// is still read and published), landmark_box_sweep = 16 (strips after a load; 0 = no sweep), landmark_box_lead = 64,
// landmark_box_gain = 1.5, landmark_box_cap = 2048 (world units).
#pragma once
#include <windows.h>
#include <stdint.h>

#define LB_SNAP_BYTES 0x84Cu        // the views snapshot (the listener copies 0x213 dwords)
#define LB_SNAP_MIN 0x730u          // min x, y, z of view v at + 0xC v
#define LB_SNAP_MAX 0x760u          // max x, y, z of view v at + 0xC v
#define LB_SNAP_VIEWS 0x810u        // the view count
#define LB_SYS_COPY 0xFCu           // the vis system's copy of the snapshot
#define LB_SLOT_OFF 0x118u          // mgr + 8 + 34 * 8: type 34's handler; +4 its listener list (A manager)
#define LB_LISTS_OFF 0x11Cu         // lb_views_lists - qg_channel_index (checked)
#define LB_STRIDE 0x600u
#define LB_JUMP 2048.0f             // a move of the view-0 box centre above this in one snapshot is a jump: no margin
#define LB_SWEEP_SETTLE 30          // Presents with the class drawn by the server before the sweep starts
#define LB_FACING_GAP 128.0f
#define LB_QUIET_PRESENTS 30        // with the pass-through installed the list is read every 30 Presents (a new registration)        // the raw boxes of two views stay this far apart (each test region widens by 64)

struct LandmarkBoxEnv
{
	uint32_t exeBase;            // the EXE's module base
	int32_t exeValidated;        // the composite's EXE validation: 1 ok, 0 not yet, -1 refused
	uint32_t gridValid, gridSeq; // the camera block's grid (a new seq = a new load)
	int mode;                    // landmark_box (1 on, 0 the EXE's own listener)
	int sweepStrips;             // landmark_box_sweep
	float lead, gain, cap;       // landmark_box_lead, _gain, _cap
	void (*log)(const char* fmt, ...);
};

// The EXE's main thread, every Present of the target chain, before the model filter's Present: the EXE check once, the
// node word, the system's box read for this frame's tap, the log lines.
void LandmarkBox_OnPresent(const LandmarkBoxEnv& env);
// The model filter, at its Present: whether its latch drops the landmark class from the next frame on.
void LandmarkBox_SetOwned(bool owned);
// The box of this frame for the tap's header (VPMTAP_BOX_* in *flags; 0 = none), read at this Present.
void LandmarkBox_TapBox(uint32_t* flags, int16_t box[2][4], uint32_t* calls);

// ---- the parts below are for the tests (shell/tests/landmark_box_test.cpp) ----------------------------------------------
struct LbBox { float x0, y0, x1, y1; };
struct LbParams { int sweepStrips; float lead, gain, cap; };
// One snapshot's widening: in = the EXE's raw boxes (count views), prev = the last snapshot's view-0 raw box (havePrev),
// world = the world box (haveWorld), strip = the sweep strip to cover (-1 none) of `strips`. out = the boxes handed on.
struct LbWiden
{
	int views;
	LbBox in[2], out[2];
	bool havePrev; LbBox prev;
	bool haveWorld; LbBox world;
	int strip, strips;
	float grow[4];               // the motion margin given: -x, +x, -y, +y
	bool jump, changed;
};
void LbWidenBoxes(const LbParams& p, LbWiden* w);
// The inner integer box of the open region (b.x0 - L, b.x1 + L) x (b.y0 - L, b.y1 + L) as int16 (clamped inward);
// false when a value was clamped or the box is not finite.
bool LbInnerBox(const LbBox& b, float L, int16_t out[4]);

struct LbWorld
{
	uintptr_t lockInit, lock;    // the A manager's registration lock (fg_a_lockinit, fg_a_lock)
	uintptr_t mgr;               // qg_channel_index (the A manager; its first word is the channel index)
	uintptr_t trampoline;        // fg_type_handler
	uintptr_t listener;          // lb_views_listener
	uintptr_t obj;               // lb_vis_obj
	uintptr_t aabb;              // cam_aabb: the world box, min x, y, z then max x, y, z
	float literal;               // the walk's widening (lb_literal_64's value)
};
struct LbStats
{
	int ready, dead;
	uint32_t swaps, restored, retired, lockBusy, scanBad;
	uint32_t calls, widened, copyFaults, jumps, sweeps, sweepStrips, facingCut;
	uint32_t reads, readFaults, notFinite, clamped, mismatch, multiCall;
	double growSum;              // world units of motion margin handed (the four sides summed)
};
typedef void(__fastcall* LbListenerFn)(void* obj, void* edx, void* ev);
LbListenerFn LandmarkBox_Pass();
LbListenerFn LandmarkBox_Inert();
void LandmarkBox_GetStats(LbStats* s);
int LandmarkBox_PatternCount();
bool LandmarkBox_CheckPatterns(uint32_t base, int build, char* why, size_t whyCap);
bool LandmarkBox_WorldFromBase(int build, uint32_t base, LbWorld* w);
uint32_t LandmarkBox_ImageBytes(int build);
bool LandmarkBox_WritePatterns(int build, uint32_t base, uint32_t imageBytes, int broken);
// Test: use this world (no pattern check) and start again from nothing.
void LandmarkBox_TestUse(const LbWorld* w);
