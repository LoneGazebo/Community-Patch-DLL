// srv_defer_ai_diplomacy.cpp - the server's side of deferred AI diplomacy (ticket 0787, D255): see srv_defer_ai_diplomacy.h.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "srv_defer_ai_diplomacy.h"
#include "srv_options.h"
#include "remote/srv_exe_crash.h"	// the D118 report for a DLL without the export while the extra is in effect
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace SrvDeferAIDiplomacy
{
namespace
{
const int kVersion = 1;  // the DLL's VP64_DEFER_AI_DIPLOMACY_VERSION this file is written for
ControlFn s_pfn = NULL;

std::string Fmt(const char* fmt, ...)
{
	char buf[1024];
	va_list ap;
	va_start(ap, fmt);
	_vsnprintf_s(buf, sizeof(buf), _TRUNCATE, fmt, ap);
	va_end(ap);
	return buf;
}

const char* SourceName(int s)
{
	switch(s)
	{
	case 1: return "the server";
	case 2: return "the environment";
	case 3: return "the DLL's default";
	}
	return "not read yet";
}
}  // namespace

Decision Decide(bool extraOn, const std::string& extraLine, bool hasExport, int exportVersion, bool remote)
{
	Decision d;
	d.call = false;
	d.value = extraOn ? 1 : 0;
	d.report = false;
	if(hasExport && exportVersion == kVersion)
	{
		d.call = true;
		d.line = Fmt("defer-ai-diplomacy: [Extras] %s; the DLL's feature version %d; told the DLL %s (ticket 0787)",
		             extraLine.c_str(), exportVersion, extraOn ? "on" : "off");
		return d;
	}
	const std::string what = hasExport ? Fmt("its export VP64DeferAIDiplomacyControl has version %d, this server wants %d",
	                                          exportVersion, kVersion)
	                                    : std::string("it has no export VP64DeferAIDiplomacyControl (built without "
	                                                  "VP64_DEFER_AI_DIPLOMACY)");
	if(extraOn)
	{
		d.report = remote;
		d.line = Fmt("defer-ai-diplomacy: LOUD: [Extras] %s but the DLL cannot do it: %s; the AI's leader screens open "
		             "during its turn as in the stock game%s (ticket 0787)", extraLine.c_str(), what.c_str(),
		             remote ? "; writing the D118 report" : "");
	}
	else
		d.line = Fmt("defer-ai-diplomacy: [Extras] %s; the DLL: %s; nothing to do (ticket 0787)", extraLine.c_str(),
		             what.c_str());
	return d;
}

std::string Apply(HMODULE hDll, bool remote)
{
	const Vp64Opt::ExtraState st = SrvOptions().Extra(Vp64Opt::kDeferAIDiplomacy);
	char line[512];
	Vp64Opt::DescribeExtra(SrvOptions(), Vp64Opt::kDeferAIDiplomacy, line, sizeof(line));
	ControlFn pfn = hDll ? reinterpret_cast<ControlFn>(GetProcAddress(hDll, "VP64DeferAIDiplomacyControl")) : NULL;
	int version = 0;
	if(pfn)
		version = pfn(-1, NULL);   // a query: the feature version only
	const Decision d = Decide(st.on, line, pfn != NULL, version, remote);
	if(d.call)
	{
		s_pfn = pfn;
		pfn(d.value, NULL);
	}
	if(d.report)
	{
		SrvExeCrash::ServerFailure f;
		f.stage = "defer-ai-diplomacy";
		f.title = "the option DeferAIDiplomacy is on but the game's DLL does not have the feature, ticket 0787";
		f.code = 0;
		f.codeName = "none (not a crash: the game goes on)";
		f.summary = "The option DeferAIDiplomacy is on, but the patch's game DLL does not have that feature. The game goes on, "
		            "and the AI's leader screens open during its turn as before. The 64-bit server wrote this report.";
		f.intro = "VP64Options.ini sets [Extras] DeferAIDiplomacy = 1 and EnableGameplayChanges = 1, but the game DLL the\n"
		          "64-bit server loaded does not have the feature (a DLL from another build of the patch?). Nothing else is\n"
		          "wrong: the game goes on, and the AI players' leader screens open during their turns as in the normal\n"
		          "game. Please send this folder in.\n";
		f.failure = d.line + "\n";
		bool on = false;
		const std::string folder = SrvExeCrash::ReportServerFailure(f, &on);
		return d.line + (on ? "; report: " + (folder.empty() ? std::string("(the folder could not be made)") : folder)
		                    : std::string("; the report is off"));
	}
	return d.line;
}

std::string SummaryLine(const Stats& st)
{
	return Fmt("defer-ai-diplomacy: %s (source: %s), in effect in this game %s; queued %lld, shown at turn start %lld, "
	           "withdrawn %lld, shown as stock %lld; AI turn holds skipped %lld, turn handover holds skipped %lld (ticket 0787)",
	           st.iEnabled ? "on" : "off", SourceName(st.iSource), st.iDeferredNow ? "yes" : "no", st.iQueued, st.iShown,
	           st.iWithdrawn, st.iShownAsStock, st.iBlocksSkipped, st.iHandoversSkipped);
}

std::string Summary()
{
	if(!s_pfn)
		return std::string();
	Stats st;
	memset(&st, 0, sizeof(st));
	st.iSize = (int)sizeof(st);
	s_pfn(-1, &st);
	if(st.iSize != (int)sizeof(st))
		return Fmt("defer-ai-diplomacy: LOUD: the DLL filled %d bytes of its counters, this server reads %d (ticket 0787)",
		           st.iSize, (int)sizeof(st));
	return SummaryLine(st);
}
}  // namespace SrvDeferAIDiplomacy
