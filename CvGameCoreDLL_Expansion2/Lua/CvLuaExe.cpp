#include "CvGameCoreDLLPCH.h"
// Add every function registered here to LuaCATS/Exe.d.lua as well.
#include "!CvLuaApi.h"
#include "!VpScriptingSupport.h"
#include "../Exe/CvExe.h"

namespace
{
//! Pushes `ok` and, when refused, the reason name. Returns the number pushed.
int PushResult(lua_State* L, Exe::Reason eReason)
{
	lua_pushboolean(L, eReason == Exe::REASON_OK);

	if (eReason == Exe::REASON_OK)
	{
		return 1;
	}

	lua_pushstring(L, Exe::GetReasonName(eReason));

	return 2;
}

//! Exe is in every Lua state, but GameEvents hooks run on the game-core
//! thread and the EXE features are for the UI thread.
int PushResultFromUIThread(lua_State* L, Exe::Reason (*pfnCall)())
{
	if (gDLL->IsGameCoreThread())
	{
		return PushResult(L, Exe::REASON_NOT_UI_THREAD);
	}

	return PushResult(L, pfnCall());
}
} // namespace

namespace CvLuaExe {

//------------------------------------------------------------------------------
static int lGetBuildName(lua_State* L)
{
	lua_pushstring(L, Exe::GetBuildName());
	return 1;
}

static int lCanScheduleResync(lua_State* L)
{
	return PushResultFromUIThread(L, Exe::CanScheduleResync);
}

static int lTryScheduleResync(lua_State* L)
{
	return PushResultFromUIThread(L, Exe::TryScheduleResync);
}

static int lCanDisableEngineYieldIconManager(lua_State* L)
{
	return PushResultFromUIThread(L, Exe::CanDisableEngineYieldIconManager);
}

static int lTryDisableEngineYieldIconManager(lua_State* L)
{
	return PushResultFromUIThread(L, Exe::TryDisableEngineYieldIconManager);
}

static int lCanEnableTunerInMultiplayer(lua_State* L)
{
	return PushResultFromUIThread(L, Exe::CanEnableTunerInMultiplayer);
}

static int lTryEnableTunerInMultiplayer(lua_State* L)
{
	return PushResultFromUIThread(L, Exe::TryEnableTunerInMultiplayer);
}

static int lCanGrowUICommandStream(lua_State* L)
{
	return PushResultFromUIThread(L, Exe::CanGrowUICommandStream);
}

static int lTryGrowUICommandStream(lua_State* L)
{
	return PushResultFromUIThread(L, Exe::TryGrowUICommandStream);
}

static int lCanGetUICommandStreamUsage(lua_State* L)
{
	return PushResultFromUIThread(L, Exe::CanGetUICommandStreamUsage);
}

static int lTryGetUICommandStreamUsage(lua_State* L)
{
	if (gDLL->IsGameCoreThread())
	{
		return PushResult(L, Exe::REASON_NOT_UI_THREAD);
	}

	unsigned int uiUsed = 0;
	unsigned int uiCapacity = 0;
	const Exe::Reason eReason =
		Exe::TryGetUICommandStreamUsage(uiUsed, uiCapacity);

	if (eReason != Exe::REASON_OK)
	{
		return PushResult(L, eReason);
	}

	lua_pushboolean(L, true);
	lua_createtable(L, 0, 2);
	lua_pushinteger(L, uiUsed);
	lua_setfield(L, -2, "used");
	lua_pushinteger(L, uiCapacity);
	lua_setfield(L, -2, "capacity");

	return 2;
}

//------------------------------------------------------------------------------
static void RegisterExe(ScriptingApiCollection* coll)
{
	ScriptingApiCollection::Object& exe = coll->addGamecoreUtility("Exe");
	exe.registerFunction("GetBuildName", lGetBuildName);
	exe.registerFunction("CanScheduleResync", lCanScheduleResync);
	exe.registerFunction("TryScheduleResync", lTryScheduleResync);
	exe.registerFunction("CanDisableEngineYieldIconManager", lCanDisableEngineYieldIconManager);
	exe.registerFunction("TryDisableEngineYieldIconManager", lTryDisableEngineYieldIconManager);
	exe.registerFunction("CanEnableTunerInMultiplayer", lCanEnableTunerInMultiplayer);
	exe.registerFunction("TryEnableTunerInMultiplayer", lTryEnableTunerInMultiplayer);
	exe.registerFunction("CanGrowUICommandStream", lCanGrowUICommandStream);
	exe.registerFunction("TryGrowUICommandStream", lTryGrowUICommandStream);
	exe.registerFunction("CanGetUICommandStreamUsage", lCanGetUICommandStreamUsage);
	exe.registerFunction("TryGetUICommandStreamUsage", lTryGetUICommandStreamUsage);
}

REGISTER_SCRIPTING_LIBRARY(Exe, RegisterExe);

} // namespace CvLuaExe
