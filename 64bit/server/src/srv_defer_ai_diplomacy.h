// srv_defer_ai_diplomacy.h - the server's side of deferred AI diplomacy (ticket 0787, D255; the DLL part is ticket 0786;
// research/07-architecture-decisions/deferred-ai-deals-spec.md 3.2, 7.1).
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The DLL built with VP64_DEFER_AI_DIPLOMACY (fork branches vp64-defer-ai-diplomacy / x64-vp55-defer-ai-diplomacy) queues
// every contact an AI starts toward a human for that human's turn start instead of holding the AI's turn on a leader
// screen. It learns the switch through its export VP64DeferAIDiplomacyControl(set, stats); this file calls it once, right
// after DllGetGameContext and before any game starts or loads, with the state of VP64Options.ini [Extras]
// DeferAIDiplomacy (Vp64Opt::Extra: in effect only with EnableGameplayChanges = 1 as well). The DLL reads the switch
// whenever an AI turn runs, and the server's options are read once per process (srv_options.h), so the value holds for
// every game started or loaded in that process; it is not saved ("read at load", spec 1). The call is made with 0 too,
// so that the export (source 1) always wins over the DLL's environment variable.
// A DLL without the export (or of another feature version) and the extra in effect: one LOUD line and, in remote mode,
// the D118 report (vp64helper's popup, not blocking); the game goes on with the leader screens as in stock (the
// hidden-embark rule, srv_hidden_embark.h).
#pragma once
#include <windows.h>
#include <string>

namespace SrvDeferAIDiplomacy
{
// The DLL's counters (the layout of VP64DeferAIDiplomacyStats in the fork's VP64DeferAIDiplomacy.h, version 1; 72 bytes).
// iSize is the caller's size in, the size the DLL filled out.
struct Stats
{
	int iSize;
	int iVersion;
	int iEnabled;       // 1 = the switch is on
	int iSource;        // 1 = the export, 2 = the environment, 3 = the compiled default, 0 = not read yet
	int iDeferredNow;   // 1 = in effect in the current game (switch on, single player or hot seat)
	int iReserved;
	long long iQueued;            // contacts put in a queue in place of a leader screen
	long long iShown;             // queued contacts opened by the turn-start drain
	long long iWithdrawn;         // queued contacts the drain dropped (sender gone, or the deal no longer possible)
	long long iShownAsStock;      // requests without a stored deal, shown the way the stock queue shows them
	long long iBlocksSkipped;     // AI turns the stock code would have held on a leader screen
	long long iHandoversSkipped;  // turn handovers the stock code would have held on a leader screen
};

typedef int (*ControlFn)(int iSet, Stats* pOut);

// What the server decided from the option and the export; pure (unit-tested without a DLL, server/tests/defer_ai_diplomacy).
struct Decision
{
	bool call;         // call the export with set = value
	int value;         // 0 or 1: the extra's state (Vp64Opt::Extra(...).on)
	bool report;       // write the D118 report (remote mode only)
	std::string line;  // one line for server.log ("defer-ai-diplomacy: ..."), LOUD when the extra is on and the DLL cannot
};
// extraOn = Vp64Opt::Extra(o, kDeferAIDiplomacy).on; extraLine = Vp64Opt::DescribeExtra's line for it.
Decision Decide(bool extraOn, const std::string& extraLine, bool hasExport, int exportVersion, bool remote);

// Right after DllGetGameContext (srv_main.cpp direct mode, srv_remote_main.cpp kRt_Boot). Returns the log line.
std::string Apply(HMODULE hDll, bool remote);
// The counters as one line, for the shutdown report; "" without the export.
std::string Summary();
// The line of a Stats block (exposed for the tests).
std::string SummaryLine(const Stats& st);
}  // namespace SrvDeferAIDiplomacy
