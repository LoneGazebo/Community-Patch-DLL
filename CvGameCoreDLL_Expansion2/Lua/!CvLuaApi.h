#pragma once
#ifndef INCLUDED_CVLUAAPI
#define INCLUDED_CVLUAAPI

#include "lua.hpp"
#include "!CvScriptingUID.h"

typedef void(*lua_CVoidFunc)(lua_State*);
typedef unsigned long DWORD;

inline bool luaL_optbool(lua_State* L, int idx, bool bdefault) { return lua_isnone(L,idx) ? bdefault : (lua_toboolean(L,idx)==1) ; }
inline void lua_pushcclosure_unsafe( lua_State* L, lua_CFunction f, int n = 0 ) { lua_pushcclosure(L,f,n); }

//----------------------------------------------------------------------------//
// The following luaVp prefixed functions are implemented in CvLuaSupport.cpp //
//----------------------------------------------------------------------------//

namespace LuaSupport { namespace LuaVp {

int luaVp_pcall(lua_State* L,lua_CFunction f);
int luaVp_pcall(lua_State* L,lua_CVoidFunc f);
void luaVp_pushcclosure(lua_State* L, lua_CFunction f, int orig_upvals = 0, lua_CVoidFunc lPushDbgInfo = NULL , const char* hint = NULL);

void* luaVp_pushCreateUIDObject(lua_State* L, size_t size, uid_index_t index, uid_ttag_t type_tag = 0 );
void* luaVp_tryPushUIDObject(lua_State* L, uid_index_t index );

// Pops the function table on top of the stack and registers it as the __index of typeTag's metatable
void luaVp_registerMetatable(lua_State* L, uid_ttag_t typeTag, const char* hint = NULL);
void luaVp_applyMetatable(lua_State* L, int idx, uid_ttag_t typeTag);

}}

using namespace LuaSupport::LuaVp ; //Publish those functions!
#define lua_pushcclosure luaVp_pushcclosure //Redirect everything to use our version (protected wrapper)

//------------------------------//
// A few small helper functions //
//------------------------------//

inline void luaEx_quickset(lua_State* L,int table,const char* key,int v) { lua_pushvalue(L,table); lua_pushinteger(L,v); lua_setfield(L,-2,key); lua_pop(L,1); }
inline void luaEx_quickset(lua_State* L,int table,const char* key,bool v) { lua_pushvalue(L,table); lua_pushboolean(L,v); lua_setfield(L,-2,key); lua_pop(L,1); }
inline void luaEx_quickset(lua_State* L,int table,const char* key,const char* v) { lua_pushvalue(L,table); lua_pushstring(L,v); lua_setfield(L,-2,key); lua_pop(L,1); }
inline void luaEx_pushtag(lua_State* L,uid_ttag_t tag) { lua_pushlightuserdata(L,(void*)(size_t)tag); }
// Pushes the Aux function of a function registered with registerFunctionWithAux (stored as upvalue 1)
inline void luaEx_pushAux(lua_State* L) { lua_pushvalue(L,lua_upvalueindex(1)); }

inline void luaEx_putfunc(lua_State* L,int table,const char* name,lua_CFunction func,bool unsafe=false) {
	if(name==NULL||func==NULL) return;
	lua_pushvalue(L,table); 
	if(unsafe) { lua_pushcclosure_unsafe(L,func); } else { lua_pushcclosure(L,func); } 
	lua_setfield(L,-2,name); 
	lua_pop(L,1); 
}

//-------------------------------------------------------------------//
// luaEx_to and luaEx_push - overloaded templates for typed push/get //
//-------------------------------------------------------------------//

template<class T> T luaEx_to(lua_State* L, int idx) { return static_cast<T>(lua_tointeger(L,idx)); }

template<> inline int luaEx_to(lua_State* L, int idx) { return lua_tointeger(L,idx); }
template<> inline bool luaEx_to(lua_State* L, int idx) { return lua_toboolean(L,idx)!=0; }
template<> inline const char* luaEx_to(lua_State* L, int idx) { return lua_tostring(L,idx); }

template<class T> void luaEx_push(lua_State* L, T in) { lua_pushinteger(L,in); }

template<> inline void luaEx_push(lua_State* L,const int in) { lua_pushinteger(L,in); }
template<> inline void luaEx_push(lua_State* L,const bool in) { lua_pushboolean(L,in); }
template<> inline void luaEx_push(lua_State* L,const char* in) { lua_pushstring(L,in); }

//----------------------------//
// Type & Traits declarations //
//----------------------------//

// TypeHelper<CLASS> connects a gamecore class to its binding (Implementer) for the generic
// luaEx_to/luaEx_push/luaEx_exec templates. Declare here, define next to the binding.
namespace VpScripting { template<class T> struct TypeHelper; }

#define LuaTypes_DeclareStatic( CLASS ) class CLASS;\
namespace VpScripting { template<> struct TypeHelper<CLASS> {\
	static const bool IsStatic = true;\
	static CLASS* GetInstance(lua_State* L,int idx,bool err=true);\
};}

#define LuaTypes_DefineStatic( CLASS, Implementer ) \
CLASS* VpScripting::TypeHelper<CLASS>::GetInstance(lua_State*,int,bool) { return Implementer::GetInstance(); }

#define LuaTypes_DeclareInstanced( Name, CLASS ) class CLASS ;\
namespace VpScripting { template<> struct TypeHelper<CLASS> {\
	static const bool IsStatic = false;\
	static void PushInstance(lua_State* L,CLASS* inst);\
	static CLASS* GetInstance(lua_State* L,int idx,bool err=true);\
};}\
\
template<> inline CLASS* luaEx_to(lua_State* L,int idx) { return VpScripting::TypeHelper<CLASS>::GetInstance(L,idx); }\
template<> inline const CLASS* luaEx_to(lua_State* L,int idx) { return VpScripting::TypeHelper<CLASS>::GetInstance(L,idx); }\
template<> inline CLASS& luaEx_to(lua_State* L,int idx) { return *VpScripting::TypeHelper<CLASS>::GetInstance(L,idx); }\
template<> inline const CLASS& luaEx_to(lua_State* L,int idx) { return *VpScripting::TypeHelper<CLASS>::GetInstance(L,idx); }\
template<> inline void luaEx_push(lua_State* L,CLASS* inst) { VpScripting::TypeHelper<CLASS>::PushInstance(L,inst); }\
template<> inline void luaEx_push(lua_State* L,CLASS& inst) { VpScripting::TypeHelper<CLASS>::PushInstance(L,&inst); }\
template<> inline void luaEx_push(lua_State* L,const CLASS& inst) { VpScripting::TypeHelper<CLASS>::PushInstance(L,const_cast<CLASS*>(&inst)); }\
inline CLASS* luaEx_to##Name(lua_State* L,int idx,bool err=true) { return VpScripting::TypeHelper<CLASS>::GetInstance(L,idx,err); }\
inline void luaEx_push##Name(lua_State* L,CLASS* inst) { VpScripting::TypeHelper<CLASS>::PushInstance(L,inst); }

#define LuaTypes_DefineInstanced( CLASS, Implementer ) \
void VpScripting::TypeHelper<CLASS>::PushInstance(lua_State* L,CLASS* inst) { Implementer::Push(L,inst); }\
CLASS* VpScripting::TypeHelper<CLASS>::GetInstance(lua_State* L,int idx,bool err) { return Implementer::GetInstance(L,idx,err); }

LuaTypes_DeclareStatic( CvMap );
LuaTypes_DeclareStatic( CvGame );

LuaTypes_DeclareInstanced( Area, CvArea );
LuaTypes_DeclareInstanced( City, CvCity );
LuaTypes_DeclareInstanced( Deal, CvDeal );
LuaTypes_DeclareInstanced( League, CvLeague );

LuaTypes_DeclareInstanced( PlayerBase, CvPlayer );
LuaTypes_DeclareInstanced( Player, CvPlayerAI );

LuaTypes_DeclareInstanced( Plot, CvPlot );
LuaTypes_DeclareInstanced( Team, CvTeam );
LuaTypes_DeclareInstanced( TeamTechs, CvTeamTechs );
LuaTypes_DeclareInstanced( Unit, CvUnit );

#endif