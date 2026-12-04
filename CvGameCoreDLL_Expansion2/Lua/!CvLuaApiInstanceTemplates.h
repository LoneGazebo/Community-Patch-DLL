#pragma once
#ifndef CVLUAINSTANCETEMPLATES
#define CVLUAINSTANCETEMPLATES

#include "!CvLuaApiExec.h"
#include "!CvScriptingUID.h"
#include "!VpScriptingSupport.h"

namespace LuaUID {
	
	static void constructPush(lua_State* L, const ScriptingUID& uid, uid_ttag_t type_tag) {
		ScriptingUID* uduid = (ScriptingUID*)luaVp_pushCreateUIDObject(L,sizeof(ScriptingUID),uid.index(),type_tag);
		*uduid = uid;
	}
	static bool isValidUD(void* ud) { return ud && ((ScriptingUID*)ud)->validObject(); }
	
	static void* fromStack(lua_State* L, int idx, uid_ttag_t tag, const char** errmsg) {
		const char* ret = NULL; if(!errmsg) errmsg = &ret;
		
		if(lua_type(L,idx) != LUA_TUSERDATA ) { *errmsg = "Invalid type!(lua)"; return NULL; } 
		
		// Reject foreign userdata before reinterpreting it (Lua 5.1 returns the userdata size here)
		if(lua_objlen(L,idx) != sizeof(ScriptingUID) ) { *errmsg = "Invalid userdata!"; return NULL; } 
		
		ScriptingUID* ud = (ScriptingUID*)lua_touserdata(L,idx);
		
		if( void* ret = ud->validObject(tag) ) { return ret; }
		
		if( ud->isInvalidRecord() ) { *errmsg = "Invalid userdata!"; return NULL; }
		
		if( ud->isObjectDeleted() ) { *errmsg = "Object deleted!"; return NULL; }
		
		if( !ud->matchesExternalTag(tag) ) { *errmsg = "Wrong object type!(dll)"; return NULL; }
		
		if( ud->hasWrongTypeTag() ) { *errmsg = "Corrupted userdata!"; return NULL; }
		
		return NULL;
	}
};

template<class Impl, class T>
class CvLuaDynamicInstance {
public:
	//! Entry point for REGISTER_SCRIPTING_LIBRARY: adds T as a gamecore type and hands its object to
	//! Impl::Register(ScriptingApiCollection::Object&), which registers the instance (and legacy static) functions.
	static void RegisterType(ScriptingApiCollection* coll) {
		Impl::Register(coll->addGamecoreType(T::getTypeName(), T::getTypeTag()));
	}
	
	static void Push(lua_State* L, T* p) {
		const UIDSystem::UID uid(p);
		const uid_index_t index = uid.index();
		if( !index ) { lua_pushnil(L); return; }
		if( void* ud = luaVp_tryPushUIDObject(L,index) )
		{
			if( LuaUID::isValidUD(ud) ) { return; }
			lua_pop(L,1);
		}
		LuaUID::constructPush(L,uid,T::getTypeTag());
	}
	
	static T* TryGetInstance(lua_State* L, int idx, const char** errmsg=NULL) {
		return (T*)LuaUID::fromStack(L,idx,T::getTypeTag(),errmsg) ;
	}
	
	static T* GetInstance(lua_State* L, int idx=1,bool raise_error=true) {
		const char* errmsg = "Something went wrong in a completely unimaginable way. Sorry.";
		T* ptr = Impl::TryGetInstance(L,idx,&errmsg);
		if(!ptr) {
			ptr = Impl::HandleMissingInstance(L,idx);
			if( raise_error && !ptr ) { luaL_error(L,errmsg); }
		}
		return ptr;
	}
	
	//! Customization point: called when the argument at idx is not a valid instance of T.
	//! Return an instance to accept the argument anyway (e.g. future auto-conversion), or NULL to fail.
	static T* HandleMissingInstance(lua_State* L,int idx) { return NULL; }
};

template<class Impl,class T>
class CvLuaStaticInstance {
public:
	//! Entry point for REGISTER_SCRIPTING_LIBRARY: adds T as a gamecore utility (a plain function table,
	//! called with '.') and hands its object to Impl::Register(ScriptingApiCollection::Object&).
	static void RegisterType(ScriptingApiCollection* coll) {
		Impl::Register(coll->addGamecoreUtility(T::getTypeName()));
	}
	
	static T* GetInstance(lua_State* L=NULL,int=0,bool=true) { return Impl::GetStaticInstance(); }
};

#endif