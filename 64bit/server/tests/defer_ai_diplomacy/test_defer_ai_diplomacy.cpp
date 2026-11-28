// test_defer_ai_diplomacy.cpp - host test of server/src/srv_defer_ai_diplomacy.cpp (ticket 0787): the decision from the
// extra's state ([Extras] DeferAIDiplomacy under EnableGameplayChanges) and the DLL's export, the report on a missing export
// (remote mode only), the export call itself and the counters' line. No DLL, no game: SrvOptions() and
// SrvExeCrash::ReportServerFailure are stubs here, and this EXE exports a fake VP64DeferAIDiplomacyControl, which Apply
// finds through GetModuleHandle(NULL) as it would in the DLL. Built and run by run_defer_ai_diplomacy_test.py.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "srv_defer_ai_diplomacy.h"
#include "srv_options.h"
#include "srv_exe_crash.h"
#include <stdio.h>
#include <string.h>
#include <string>

static Vp64Opt::Options g_opt;
const Vp64Opt::Options& SrvOptions() { return g_opt; }
void SrvOptionsLoad() {}

static int g_reports = 0;
static std::string g_stage, g_failure;
static bool g_reportOn = true;
namespace SrvExeCrash
{
std::string ReportServerFailure(const ServerFailure& f, bool* pOn)
{
	++g_reports;
	g_stage = f.stage;
	g_failure = f.failure;
	*pOn = g_reportOn;
	return g_reportOn ? std::string("X:\\reports\\da") : std::string();
}
std::string ScrubText(const std::string& text) { return text; }
}  // namespace SrvExeCrash

// The fake export: the contract of the fork's VP64DeferAIDiplomacy.h (iSet 0/1 sets, any other value only reads; returns
// the version; fills pOut up to its iSize and writes the size filled).
static int g_fakeVersion = 1, g_fakeSets = 0, g_fakeLastSet = -1, g_fakeEnabled = 0, g_fakeSource = 3;
static int g_fakeFill = -1;   // -1: fill as the contract says; else the size the fake claims to have filled
extern "C" __declspec(dllexport) int VP64DeferAIDiplomacyControl(int iSet, SrvDeferAIDiplomacy::Stats* pOut)
{
	if(iSet == 0 || iSet == 1)
	{
		++g_fakeSets;
		g_fakeLastSet = iSet;
		g_fakeEnabled = iSet;
		g_fakeSource = 1;
	}
	if(pOut)
	{
		SrvDeferAIDiplomacy::Stats st;
		memset(&st, 0, sizeof(st));
		st.iVersion = g_fakeVersion;
		st.iEnabled = g_fakeEnabled;
		st.iSource = g_fakeSource;
		st.iDeferredNow = g_fakeEnabled;
		st.iQueued = 12;
		st.iShown = 9;
		st.iWithdrawn = 3;
		st.iBlocksSkipped = 7;
		const int cap = pOut->iSize < (int)sizeof(st) ? pOut->iSize : (int)sizeof(st);
		st.iSize = g_fakeFill >= 0 ? g_fakeFill : cap;
		memcpy(pOut, &st, cap > 0 ? (size_t)cap : 0);
	}
	return g_fakeVersion;
}

static int g_pass = 0, g_fail = 0;
#define CHECK(c)                                                       \
	do                                                                 \
	{                                                                  \
		if(c)                                                          \
			++g_pass;                                                  \
		else                                                           \
		{                                                              \
			++g_fail;                                                  \
			printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);        \
		}                                                              \
	} while(0)

static bool Has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

// The switch and the member as the file would set them (value, from the file).
static void SetOptions(int sw, bool swFile, int member, bool memberFile)
{
	g_opt.SetDefaults();
	g_opt.value[Vp64Opt::kEnableGameplayChanges] = sw;
	g_opt.fromFile[Vp64Opt::kEnableGameplayChanges] = swFile ? 1 : 0;
	g_opt.value[Vp64Opt::kDeferAIDiplomacy] = member;
	g_opt.fromFile[Vp64Opt::kDeferAIDiplomacy] = memberFile ? 1 : 0;
}

int main()
{
	using namespace SrvDeferAIDiplomacy;
	// the export present at the right version: always called, with the extra's state; never a report
	for(int v = 0; v <= 1; ++v)
		for(int remote = 0; remote <= 1; ++remote)
		{
			const Decision d = Decide(v != 0, "DeferAIDiplomacy: x", true, 1, remote != 0);
			CHECK(d.call && !d.report && d.value == v);
			CHECK(Has(d.line, v ? "told the DLL on" : "told the DLL off") && !Has(d.line, "LOUD"));
			CHECK(Has(d.line, "defer-ai-diplomacy: [Extras] DeferAIDiplomacy: x; the DLL's feature version 1"));
		}
	// the export missing, extra on: LOUD; the report in remote mode only; never called
	{
		const Decision r = Decide(true, "DeferAIDiplomacy: in effect", false, 0, true);
		CHECK(!r.call && r.report && Has(r.line, "LOUD") && Has(r.line, "no export VP64DeferAIDiplomacyControl") &&
		      Has(r.line, "writing the D118 report") && Has(r.line, "as in the stock game"));
		const Decision d = Decide(true, "DeferAIDiplomacy: in effect", false, 0, false);
		CHECK(!d.call && !d.report && Has(d.line, "LOUD") && !Has(d.line, "D118"));
	}
	// the export at another version, extra on: as missing (the counters' layout may differ)
	{
		const Decision r = Decide(true, "x", true, 2, true);
		CHECK(!r.call && r.report && Has(r.line, "has version 2, this server wants 1"));
	}
	// extra off and no export: nothing to do, no LOUD, no report (the product until the DLL pin carries the export)
	{
		const Decision d = Decide(false, "x", false, 0, true);
		CHECK(!d.call && !d.report && !Has(d.line, "LOUD") && Has(d.line, "nothing to do"));
		const Decision w = Decide(false, "x", true, 7, true);
		CHECK(!w.call && !w.report && !Has(w.line, "LOUD"));
	}

	// Apply without a DLL (NULL module = no export)
	// - the member on but the switch at its default 0: the extra is off, so nothing is LOUD and no report
	SetOptions(0, false, 1, true);
	g_reports = 0;
	std::string line = Apply(NULL, true);
	CHECK(g_reports == 0 && !Has(line, "LOUD") &&
	      Has(line, "DeferAIDiplomacy: off: EnableGameplayChanges = 0 (default) switches off every gameplay change"));
	// - both on, remote mode: the report once, with the line
	SetOptions(1, true, 1, true);
	line = Apply(NULL, true);
	CHECK(g_reports == 1 && g_stage == "defer-ai-diplomacy" && Has(g_failure, "LOUD") && Has(line, "report: X:\\reports\\da") &&
	      Has(line, "DeferAIDiplomacy: in effect (DeferAIDiplomacy = 1 from the file; EnableGameplayChanges = 1 from the file)"));
	g_reportOn = false;
	line = Apply(NULL, true);
	CHECK(g_reports == 2 && Has(line, "the report is off"));
	g_reportOn = true;
	line = Apply(NULL, false);   // direct mode: LOUD, no report
	CHECK(g_reports == 2 && Has(line, "LOUD"));
	// no export called yet: no counters line
	CHECK(Summary().empty());

	// Apply with the export (this EXE's fake): called with 0 when the extra is off (the export wins over the DLL's
	// environment variable), with 1 when it is on; never a report
	HMODULE self = GetModuleHandleW(NULL);
	CHECK(self != NULL && GetProcAddress(self, "VP64DeferAIDiplomacyControl") != NULL);
	SetOptions(1, true, 0, false);
	g_fakeSets = 0;
	line = Apply(self, true);
	CHECK(g_fakeSets == 1 && g_fakeLastSet == 0 && g_reports == 2 && Has(line, "told the DLL off") &&
	      Has(line, "DeferAIDiplomacy: off: DeferAIDiplomacy = 0 (default)"));
	SetOptions(1, true, 1, true);
	line = Apply(self, true);
	CHECK(g_fakeSets == 2 && g_fakeLastSet == 1 && g_reports == 2 && Has(line, "told the DLL on") && !Has(line, "LOUD"));
	// the counters through the export
	std::string s = Summary();
	CHECK(Has(s, "defer-ai-diplomacy: on (source: the server), in effect in this game yes; queued 12, shown at turn start 9, "
	             "withdrawn 3, shown as stock 0; AI turn holds skipped 7, turn handover holds skipped 0") &&
	      !Has(s, "LOUD"));
	g_fakeFill = 64;   // a DLL with another layout
	s = Summary();
	CHECK(Has(s, "LOUD: the DLL filled 64 bytes of its counters, this server reads 72"));
	g_fakeFill = -1;
	// the export at another version: not called, LOUD with the extra on
	g_fakeVersion = 2;
	g_fakeSets = 0;
	line = Apply(self, false);
	CHECK(g_fakeSets == 0 && Has(line, "LOUD") && Has(line, "has version 2"));
	g_fakeVersion = 1;

	// the counters' line alone
	Stats st;
	memset(&st, 0, sizeof(st));
	st.iSize = (int)sizeof(st);
	st.iEnabled = 0;
	st.iSource = 3;
	CHECK(Has(SummaryLine(st), "defer-ai-diplomacy: off (source: the DLL's default), in effect in this game no"));
	st.iSource = 2;
	CHECK(Has(SummaryLine(st), "(source: the environment)"));
	st.iSource = 0;
	CHECK(Has(SummaryLine(st), "(source: not read yet)"));
	// the counters' layout: 72 bytes, as VP64DeferAIDiplomacyStats in the fork's VP64DeferAIDiplomacy.h (6 ints, 6 long longs)
	CHECK(sizeof(Stats) == 6 * 4 + 6 * 8);
	printf("defer-ai-diplomacy host test: %d passed, %d failed\n", g_pass, g_fail);
	return g_fail ? 1 : 0;
}
