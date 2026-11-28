// srv_bake_idle.h - ticket 0749: the idle bakes after a load (research/05-graphics-composition/pan-coherence.md 5.21).
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The window's decision and state, header-only and free of D3D, so that server/tests/render/bake_idle/ tests them
// without the renderer. Its one user is the residency source (srv_residency_source.h: ResidencySourceConfig::
// idleBakeAfterLoadMs says what it does and how it is switched; ResidencySource::idle calls cap(), onField calls
// onField(), and the source writes the log lines from the events these return).
//
// For windowMs from the first drawn frame of a new load's field (another load sequence than the last; a field of the
// same load again, a live edit applied whole, does not restart it), an idle() slice gets min(budget, capMs) while the
// camera moves (a moving frame within holdMs) and its whole budget at rest. windowMs 0: off, every budget unchanged.
// The offline players' settle() is never capped.
//
// Ticket 0822 (pan-coherence.md 5.24): the rest hold. For restHoldMs from the window's start an idle() slice gets
// min(budget, capMs) at rest too, so the bakes before the first drag after a load (the onset, which 0749's window did not
// help: those bakes run at rest) wait as well. The hold lies inside the window (its end closes the hold too); restHoldMs 0:
// off, the slices of 0749 (the same returns, events and counts).
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <math.h>

namespace srvrender {

const double kIdleAfterLoadDefaultMs = 60000;   // the window with no override (MC #18140; the laptop's series may change it)
const double kIdleAfterLoadMaxMs = 3600000;     // the longest window an override can ask for
const double kIdleAfterLoadHoldMs = 300;        // the camera counts as moving this long after a moving frame (as 0703's)
const double kIdleAfterLoadMaxCapMs = 100;      // the cap's range (0 = no background bake while moving)
const double kIdleAfterLoadMaxHoldMs = 600000;  // the moving hold's range (TEST ONLY)
const double kIdleAfterLoadRestHoldDefaultMs = 0;   // ticket 0822: the rest hold with no override (0 = off = 0749's slices)
const double kIdleAfterLoadMaxRestHoldMs = 3600000; // ticket 0822: the rest hold's range (as the window's)

// One idle() call's budget (pure). startMs: the window's start (< 0: none open); lastMovingMs: the last moving frame's
// time. Returns budgetMs (*why 0: no window, 2: the window is over, 3: the camera is still) or min(budgetMs, capMs) (*why
// 1: capped) when nowMs is in [startMs, startMs + windowMs) and nowMs - lastMovingMs < holdMs; ticket 0822: or
// min(budgetMs, capMs) (*why 4: held at rest) when the camera is still and nowMs - startMs < restHoldMs (default 0: never).
inline double IdleAfterLoadBudget(double budgetMs, double nowMs, double startMs, double windowMs, double lastMovingMs,
                                  double holdMs, double capMs, int* why, double restHoldMs = 0)
{
	int w = 0;
	double use = budgetMs;
	if(startMs >= 0 && windowMs > 0)
	{
		if(nowMs - startMs >= windowMs)
			w = 2;
		else if(nowMs - lastMovingMs < holdMs)
		{
			w = 1;
			use = budgetMs < capMs ? budgetMs : capMs;
		}
		else if(nowMs - startMs < restHoldMs)
		{
			w = 4;
			use = budgetMs < capMs ? budgetMs : capMs;
		}
		else
			w = 3;
	}
	if(why)
		*why = w;
	return use;
}

// A number of ms from lo to hi, the whole text (whole: no fraction); false otherwise (*out unchanged).
inline bool ParseIdleAfterLoadMs(const char* s, double lo, double hi, bool whole, double* out)
{
	if(!s || !s[0])
		return false;
	char* end = nullptr;
	const double v = strtod(s, &end);
	if(end == s || *end != 0 || !(v >= lo && v <= hi) || (whole && v != floor(v)))
		return false;
	*out = v;
	return true;
}

// The window's state. Not thread-safe: the render thread only, as the residency source.
struct IdleAfterLoadWindow
{
	enum Event
	{
		kNone = 0,
		kOpened = 1,       // the window opened (the first cap() call after the new load's first drawn frame)
		kClosedEnd = 2,    // it ran out (lastClosed* hold its numbers)
		kClosedLoad = 3,   // a new load's field closed it before its end (lastClosed* hold its numbers)
		kRestHoldEnd = 4   // ticket 0822: the rest hold ran out inside the window (lastHold* hold its numbers)
	};
	double windowMs = 0, capMs = 0, holdMs = kIdleAfterLoadHoldMs;   // the settings (windowMs 0 = off)
	double restHoldMs = kIdleAfterLoadRestHoldDefaultMs;            // ticket 0822: the rest hold (0 = off)
	int64_t held = 0, runHeld = 0;   // ticket 0822: cap() calls held at rest (all windows; the window now open)
	bool runHoldOpen = false;        // ticket 0822: the open window's rest hold has not run out yet
	double lastHoldAfterMs = 0;      // ticket 0822: the last rest hold that ran out: its length and held calls
	int64_t lastHoldHeld = 0, lastClosedHeld = 0;
	bool armed = false;      // a new load's field came; the window opens after its first drawn frame
	bool haveSeq = false;
	uint32_t seq = 0;        // the load sequence of the last field
	double startMs = -1;     // the open window's start (-1: none)
	int64_t windows = 0, calls = 0, capped = 0;   // windows opened; cap() calls inside a window, of them capped
	int64_t runCalls = 0, runCapped = 0;          // the same in the window now open
	double lastClosedAfterMs = 0;                 // the last closed window: its length, its calls and capped calls, its load
	int64_t lastClosedCalls = 0, lastClosedCapped = 0;
	uint32_t lastClosedSeq = 0;

	bool on() const { return windowMs > 0; }
	bool open() const { return startMs >= 0; }

	// A field was applied. A load sequence other than the last arms a new window (and closes an open one: kClosedLoad).
	Event onField(uint32_t loadSeq, double nowMs)
	{
		if(haveSeq && loadSeq == seq)
			return kNone;   // the same load's field again (a live edit applied whole): the window runs on
		const Event e = open() ? close(nowMs, kClosedLoad) : kNone;
		haveSeq = true;
		seq = loadSeq;
		armed = on();
		return e;
	}

	// The budget for one idle() slice; *event (may be NULL) gets what happened in this call.
	double cap(double budgetMs, double nowMs, bool drawnSinceField, bool settle, double lastMovingMs, Event* event)
	{
		if(event)
			*event = kNone;
		if(!on() || settle || (!armed && !open()))
			return budgetMs;   // off, the offline players, or no window: the slice as before 0749
		if(armed)
		{
			if(!drawnSinceField)
				return budgetMs;   // the window opens after the field's first drawn frame
			armed = false;
			startMs = nowMs;
			runCalls = runCapped = runHeld = 0;
			runHoldOpen = restHoldMs > 0;
			windows++;
			if(event)
				*event = kOpened;
		}
		int why = 0;
		const double use =
		    IdleAfterLoadBudget(budgetMs, nowMs, startMs, windowMs, lastMovingMs, holdMs, capMs, &why, restHoldMs);
		if(why == 2)
		{
			const Event e = close(nowMs, kClosedEnd);
			if(event)
				*event = e;
			return budgetMs;
		}
		calls++;
		runCalls++;
		if(why == 1)
		{
			capped++;
			runCapped++;
		}
		else if(why == 4)
		{
			held++;
			runHeld++;
		}
		// ticket 0822: the first call at or past the rest hold's end reports it (once a window; not in the opening call)
		if(runHoldOpen && nowMs - startMs >= restHoldMs)
		{
			runHoldOpen = false;
			lastHoldAfterMs = nowMs - startMs;
			lastHoldHeld = runHeld;
			if(event && *event == kNone)
				*event = kRestHoldEnd;
		}
		return use;
	}

private:
	Event close(double nowMs, Event why)
	{
		lastClosedAfterMs = nowMs - startMs;
		lastClosedCalls = runCalls;
		lastClosedCapped = runCapped;
		lastClosedHeld = runHeld;
		lastClosedSeq = seq;
		startMs = -1;
		runHoldOpen = false;
		return why;
	}
};

}  // namespace srvrender
