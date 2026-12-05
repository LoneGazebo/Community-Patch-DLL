/*	-------------------------------------------------------------------------------------------------------
	© 1991-2012 Take-Two Interactive Software and its subsidiaries.  Developed by Firaxis Games.  
	Sid Meier's Civilization V, Civ, Civilization, 2K Games, Firaxis Games, Take-Two Interactive Software 
	and their respective logos are all trademarks of Take-Two interactive Software, Inc.  
	All other marks and trademarks are the property of their respective owners.  
	All rights reserved. 
	------------------------------------------------------------------------------------------------------- */
//+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
//!	 \file		CvLuaSupport.cpp
//!  \brief     Private implementation of the Gamecore Lua framework.
//!
//!		This file includes methods for registering game data w/ Lua.
//!
//+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
#include "CvGameCoreDLLPCH.h"
#include "../CvGameCoreDLLPCH.h"
#include "../CustomMods.h"
#include "ICvDLLScriptSystem.h"
#include "CvLuaSupport.h"
#include "!CvLuaApi.h"
//#include "CvLuaGameInfo.h"
//#include "!CvLuaApiExec.h"
#include "!CvScriptingUID.h"
#include "!VpScriptingSupport.h"

#pragma warning(disable:4800 ) //forcing value to bool 'true' or 'false'

namespace ScriptingSupport {
	
	ScriptingRegistryEntryCookie* gNext;
	
	ScriptingRegistryEntryCookie::ScriptingRegistryEntryCookie(const char* name,RegisterFunction func) : name(name), func(func), next(gNext) {
		gNext = this;
	}
	void registerApi(ScriptingApiCollection* coll) {
		for(ScriptingRegistryEntryCookie* it = gNext; it; it=it->next)
			it->func(coll);
	}
}


namespace UIDSystem {

	namespace {
		static const size_t PAGE_BITS = 16;
		static const size_t PAGE_NUM_RECORDS = 1 << PAGE_BITS;
		static const size_t INDEX_IN_PAGE_BITMASK = PAGE_NUM_RECORDS-1;
		static const size_t MAX_PAGES = 1 << (INDEX_BITS - PAGE_BITS);
		static const index_t MAX_INDEX = (index_t)INDEX_BITMASK;
		
		struct RecordPage { UID_RECORD data[PAGE_NUM_RECORDS]; };
		
		// Pages are allocated once and never move, so reading a record needs no lock:
		// a page pointer is always written before high_index is raised past it.
		// No constructor on purpose: the members are zero-initialized before any dynamic
		// initialization, so objects with static storage in other TUs can acquire UIDs safely.
		static struct PageTable {
			RecordPage* pages[MAX_PAGES];
			volatile index_t high_index;
			bool deleted;
			~PageTable() {
				deleted = true;
				for (size_t i = 0; i < MAX_PAGES; ++i) { delete pages[i]; pages[i] = NULL; }
			}
		} page_table;
		
		static serial_t serial_number = 0;
		static index_t unused_chain_start_index = 0;
		
		static ttag_t tag_counter = 0;
		
		UID_RECORD& idxToRecUnsafe(index_t index) { --index; return page_table.pages[index>>PAGE_BITS]->data[index&INDEX_IN_PAGE_BITMASK]; }
	}

	bool isShutdown() { return page_table.deleted; }
	
	const UID_RECORD* getRecordFromIndex(index_t index) {
		return (index && index <= page_table.high_index && !page_table.deleted) ? &idxToRecUnsafe(index) : NULL;
	}
	
	void* validObject(uid_t uid) {
		const UID_RECORD* rec = getRecordFromIndex((index_t)(uid&INDEX_BITMASK));
		return (rec && (*rec)==uid) ? rec->obj : NULL ;
	}
	
	void UIDObjectBase::syncRegisterType(ttag_t* tag, const char* name)
	{
		DLLLOCK_BEGIN();
		if(tag && !(*tag))
		{
			ASSERT(tag_counter != (ttag_t)-1, "UIDSystem: out of type tags");
			*tag = ++tag_counter;
		}
		DLLLOCK_END();
	}

	void UIDObjectBase::syncAcquireUID(UID_RECORD** rec, void* obj, ttag_t type_tag)
	{
		if (page_table.deleted) {*rec = NULL; return;}
		
		DLLLOCK_BEGIN();
		
		index_t index = 0;
		if (unused_chain_start_index)
		{
			index = unused_chain_start_index;
			*rec = &idxToRecUnsafe(index);
			unused_chain_start_index = (**rec).index();
		}
		else
		{
			index = page_table.high_index + 1;
			if (index > MAX_INDEX)
			{
				ASSERT(false, "UIDSystem: out of UID records");
				*rec = NULL;
				return;
			}
			RecordPage*& page = page_table.pages[(index-1) >> PAGE_BITS];
			if (!page) { page = new RecordPage; }
			*rec = &idxToRecUnsafe(index);
			// Make sure the page pointer is visible before readers can see the new high_index.
			MemoryBarrier();
			page_table.high_index = index;
		}
		UID_RECORD& record = **rec;
		record.obj = obj;
		record.setIndex(index);
		record.setTypeTag(type_tag);
		record.setSerial(++serial_number);
		
		DLLLOCK_END();
	}

	void UIDObjectBase::syncReleaseUID(UID_RECORD** rec)
	{
		if (!rec || !(*rec)) return;
		if (page_table.deleted) {*rec = NULL; return;}
		
		DLLLOCK_BEGIN();
		
		UID_RECORD& record = **rec;
		*rec = NULL;
		index_t index = unused_chain_start_index;
		unused_chain_start_index = record.index();
		record.invalidate(index);
		
		DLLLOCK_END();
		
		
		ICvEngineScriptSystem1* pkScriptSystem = gDLL->GetScriptSystem();
		if(pkScriptSystem)
		{
			CvLuaArgsHandle args;
			bool bResult = false;
			LuaSupport::CallHook(pkScriptSystem, "INVALIDATE_OBJECT_SYNC", args.get(), bResult);
		}
		
	}
}

//---------------------------//
// Implement luaVp functions //
//---------------------------//

namespace LuaSupport { namespace LuaVp {

	static int protectedWrapperAux( lua_State* L ) {
		try {
			const int args = lua_gettop(L);
			
			lua_pushvalue(L, lua_upvalueindex(1));
			for( int i = 1 ; i <= args ; ++i ) lua_pushvalue(L,i);
			const int errcode = lua_pcall(L,args,LUA_MULTRET,0);
			if( errcode == 0 ) return lua_gettop(L)-args;
			//TODO: Generate helpfull info on what went wrong using saved args and dbg_help/hint upvals
			lua_error(L); // Re-Throw 
		} catch (...) {}
		luaL_error(L,"A c++ exception was raised while executing lua!"); //This really shouldn't happen!
	}

	void luaVp_pushcclosure(lua_State* L, lua_CFunction func, int orig_upvals, lua_CVoidFunc dbg_help, const char* hint) {
		lua_pushcclosure_unsafe(L,func,orig_upvals);
		int upvals = 1 ;
		if( dbg_help ) { 
			lua_pushlightuserdata(L,(void*)dbg_help); ++upvals;
			if( hint ) { lua_pushstring(L,hint); ++upvals; }
		}
		lua_pushcclosure_unsafe(L,&protectedWrapperAux,upvals);
	}



	namespace {
		
		void pushInternalsTable(lua_State* L) { 
			lua_pushvalue(L, LUA_REGISTRYINDEX);
			lua_getfield(L,-1,"vpdllinternals");
			if( !lua_istable(L,-1) ) {
				lua_pop(L,1);
				lua_createtable(L,0,0);
				lua_pushvalue(L,-1);
				lua_setfield(L,-3,"vpdllinternals");
				lua_createtable(L,1000,0); // uidtable = newtable(1000,0)
				lua_rawseti(L,-2,1); // vpdllinternals[1] = uidtable
			}
			lua_replace(L,-2);
			return;
		}
		
		void pushCreateInternalTypeTable(lua_State* L,uid_ttag_t typeTag,const char* hint) {
			pushInternalsTable(L);
			lua_newtable(L);
			luaEx_pushtag(L,typeTag);
			lua_pushvalue(L,-2);
			lua_settable(L,-4);
			lua_replace(L,-2);
			if(hint) { luaEx_quickset(L,-1,"__hint",hint); }
		}
		
		void pushInternalTypeTable(lua_State* L,uid_ttag_t typeTag) {
			pushInternalsTable(L);
			luaEx_pushtag(L,typeTag);
			lua_rawget(L,-2);
			lua_replace(L,-2);
		}
		
		void pushUIDTable(lua_State* L) {
			pushInternalsTable(L);
			lua_rawgeti(L,-1,1);
			lua_replace(L,-2);
		}
		
		int fCFunctionExec(lua_State* L) {
			lua_CFunction f = (lua_CFunction)lua_touserdata(L,1);
			if(f) { lua_pop(L,1); f(L); return 0; }
			luaL_error(L,"??? - LuaSupport::LuaPCall");
		}
		
		int fCVoidFuncExec(lua_State* L) {
			lua_CVoidFunc f = (lua_CVoidFunc)lua_touserdata(L,1);
			if(f) { lua_pop(L,1); f(L); return 0; }
			luaL_error(L,"??? - LuaSupport::LuaPCall");
		}
		
		void handleCPCallError(lua_State*) { //TODO: ???
			ASSERT(true,"lua function failed!");
		}
	}

	int luaVp_pcall(lua_State* L, lua_CFunction f) {
		int code = lua_cpcall(L,fCFunctionExec,(void*)f) ;
		if( code!=0 ) handleCPCallError(L);
		return code ;
	}

	int luaVp_pcall(lua_State* L,lua_CVoidFunc f) {
		int code = lua_cpcall(L,fCVoidFuncExec,(void*)f) ;
		if( code!=0 ) handleCPCallError(L);
		return code ;
	}

	void luaVp_registerMetatable(lua_State* L, uid_ttag_t typeTag, const char* hint) {
		// [functable]
		pushCreateInternalTypeTable(L,typeTag,hint);
		lua_createtable(L,0,2);
		lua_pushvalue(L,-3);
		lua_setfield(L,-2,"__index");
		lua_pushboolean(L,false);
		lua_setfield(L,-2,"__metatable");
		lua_setfield(L,-2,"__meta");
		lua_pop(L,2);
	}

	void luaVp_applyMetatable(lua_State* L, int idx, uid_ttag_t typeTag) {
		lua_pushvalue(L,idx);
		pushInternalTypeTable(L,typeTag);
		lua_getfield(L,-1,"__meta");
		lua_setmetatable(L,-3);
		lua_pop(L,2);
	}

	void* luaVp_pushCreateUIDObject(lua_State* L, size_t size, uid_index_t index, uid_ttag_t opt_metatable_hint) {
		pushUIDTable(L);
		void* ret = lua_newuserdata(L,size);
		luaVp_applyMetatable(L,-1,opt_metatable_hint);
		lua_pushvalue(L,-1);
		lua_rawseti(L,-3,index);
		lua_replace(L,-2);
		return ret;
	}

	void* luaVp_tryPushUIDObject(lua_State* L, uid_index_t index) {
		pushUIDTable(L);
		lua_rawgeti(L,-1,index);
		if( void* ret = lua_touserdata(L,-1) ) { lua_replace(L,-2); return ret; }
		lua_pop(L,2);
		return NULL;
	}

}}


//----------------------------------//
// Implement Lua::Support functions //
//----------------------------------//
namespace LuaSupport {

	// Anyonymous namespace for helper functions 
	namespace {
		struct LuaScriptingContext : ScriptingContext {
				virtual void notifyDatabaseCached() {
					LuaSupport::NotifyDatabaseCached();
				}
				virtual void notifyGamecoreDllUnload(bool processExit) {
					LuaSupport::NotifyDllUnload(processExit);
				}
		};
		LuaScriptingContext LUACONTEXT;
		//ScriptingContextHandle* LUACONTEXT_HANDLE = ScriptingSupport::registerContext(&LUACONTEXT);
		
		
		struct BasicScriptingApiCollection : ScriptingApiCollection {
			struct BasicObject;
			
			struct chainedString {
				chainedString( chainedString* n, const char* s ) : next(n), val(s?s:"") {}
				const char* c_str() const { return val.c_str(); }
				chainedString* next; 
				std::string val; 
			};
			
			struct functionEntry {
				functionEntry* next;
				BasicObject* owner;
				chainedString* name;
				functionType func;
				functionType aux;
			};
			
			template<class T>
			struct valueEntry { valueEntry<T>* next; BasicObject* owner; chainedString* name; T val; size_t arrpos; };
			
			chainedString* nameStringChain;
			functionEntry* functions;
			valueEntry<std::string>* strings;
			valueEntry<bool>* bools;
			valueEntry<int>* ints;
			BasicObject* objects;
			
			BasicScriptingApiCollection() :
				nameStringChain(NULL),
				functions(NULL),
				strings(NULL),
				bools(NULL),
				ints(NULL),
				objects(NULL) 
				{}
				
			
			chainedString* addName(const char* in) { return nameStringChain = new chainedString( nameStringChain, in); }
			
			struct BasicObject : ScriptingApiCollection::Object, ScriptingApiCollection::Array {
				BasicObject* next;
				BasicScriptingApiCollection* parent;
				chainedString* name;
				int type_or_rows; // -1=Utility -2=GamecoreUtility -3=GamcoreType, 0<=Array
				uid_ttag_t type_tag; // GamecoreType only
				
				BasicObject(BasicObject* n, BasicScriptingApiCollection* p, chainedString* s, int t, uid_ttag_t tag = 0)
					: next(n), parent(p), name(s), type_or_rows(t), type_tag(tag) {}
				
				virtual void registerFunction( const char* name, functionType func ) {
					registerFunctionWithAux(name,func,NULL);
				}
				virtual void registerFunctionWithAux( const char* name, functionType func, functionType aux ) {
					functionEntry tmp = { parent->functions, this, parent->addName(name), func, aux };
					parent->functions = new functionEntry(tmp);
				}
				virtual void namedValue( const char* name, const char* val ) {
					if(!val) return;
					valueEntry<std::string> tmp = { parent->strings, this, parent->addName(name), val, -1 };
					parent->strings = new valueEntry<std::string>(tmp);
				}
				virtual void namedValue( const char* name, int val ) {
					valueEntry<int> tmp = { parent->ints, this, parent->addName(name), val, -1 };
					parent->ints = new valueEntry<int>(tmp);
				}
				virtual void namedValue( const char* name, bool val ) {
					valueEntry<bool> tmp = { parent->bools, this, parent->addName(name), val, -1 };
					parent->bools = new valueEntry<bool>(tmp);
				}
				virtual void setVal( size_t row, const char* col, const char* val ) {
					if(!val) return;
					valueEntry<std::string> tmp = { parent->strings, this, parent->addName(col), val, row };
					parent->strings = new valueEntry<std::string>(tmp);
				}
				virtual void setVal( size_t row, const char* col, int val ) {
					valueEntry<int> tmp = { parent->ints, this, parent->addName(col), val, row };
					parent->ints = new valueEntry<int>(tmp);
				}
				virtual void setVal( size_t row, const char* col, bool val ) {
					valueEntry<bool> tmp = { parent->bools, this, parent->addName(col), val, row };
					parent->bools = new valueEntry<bool>(tmp);
				}
				
			};
			
			
			virtual Object& addUtility( const char* name ) { return *(objects = new BasicObject(objects,this,addName(name),-1) ); }
			virtual Object& addGamecoreUtility( const char* name ) { return *(objects = new BasicObject(objects,this,addName(name),-2) ); }
			virtual Object& addGamecoreType( const char* name, uid_ttag_t type_tag ) { return *(objects = new BasicObject(objects,this,addName(name),-3,type_tag) ); }
			
			//negative rows are UB
			virtual Array& addGamecoreArray( const char* name, int rows ) {
				return *(objects = new BasicObject(objects,this,addName(name),rows));
			}
			
			template<class T> void chainDelete( T ll ) { while(ll) { T tmp = ll ; ll = ll->next; delete tmp; } }
			
			~BasicScriptingApiCollection() {
				chainDelete(nameStringChain);
				chainDelete(functions);
				chainDelete(strings);
				chainDelete(ints);
				chainDelete(bools);
				chainDelete(objects);
			}
			
			void pushT(lua_State* L, int v) { lua_pushinteger(L,v); }
			void pushT(lua_State* L, bool v) { lua_pushboolean(L,v); }
			void pushT(lua_State* L, const std::string& v) { lua_pushstring(L,v.c_str()); }
			
			template<class T>
			void scanPushList(lua_State* L,BasicObject* owner,T* chain) {
				for(T* it = chain; it; it=it->next)
				{
					if(owner!=it->owner) continue;
					if(it->arrpos!=((size_t)-1))
					{
						//put the array entry into stack pos 2...
						lua_rawgeti(L,-1,it->arrpos);
						if(!lua_istable(L,-1))
						{
							lua_pop(L,1);
							lua_createtable(L,0,0);
							lua_pushvalue(L,-1);
							lua_rawseti(L,-3,it->arrpos);
						}
						pushT(L,it->val);
						lua_setfield(L,-2,it->name->c_str());
						lua_pop(L,1);
						//...pop it
					}
					else
					{
						pushT(L,it->val);
						lua_setfield(L,-2,it->name->c_str());
					}
				}
			}
			
			// Fills these globals of L, recreated on every push:
			//  vputils            - utilities
			//  gamecore-statics   - gamecore utilities and arrays (only if includeGamecore)
			//  LuaTypes           - gamecore types' function tables (only if includeGamecore)
			// A gamecore type's function table is also the __index of its metatable (vpdllinternals[tag].__meta).
			void push(lua_State* L, bool includeGamecore)
			{
				const int base = lua_gettop(L);
				lua_createtable(L,0,0);
				const int utils = lua_gettop(L);
				lua_createtable(L,0,0);
				const int statics = lua_gettop(L);
				lua_createtable(L,0,0);
				const int types = lua_gettop(L);
				
				for( BasicObject* obj = objects ; obj ; obj=obj->next )
				{
					if((!includeGamecore)&&(obj->type_or_rows!=-1)) continue;
					lua_createtable(L,obj->type_or_rows>0?obj->type_or_rows:0,0);
					scanPushList(L,obj,strings);
					scanPushList(L,obj,ints);
					scanPushList(L,obj,bools);
					for(functionEntry* it = functions; it; it=it->next)
					{
						if(obj!=it->owner) continue;
						if(it->aux) lua_pushcclosure(L,it->aux,0);
						lua_pushcclosure(L,it->func,it->aux?1:0);
						lua_setfield(L,-2,it->name->c_str());
					}
					
					switch(obj->type_or_rows)
					{
					case -1: lua_setfield(L,utils,obj->name->c_str()); break;
					case -3:
						lua_pushvalue(L,-1);
						lua_setfield(L,types,obj->name->c_str());
						luaVp_registerMetatable(L,obj->type_tag,obj->name->c_str());
						break;
					default: lua_setfield(L,statics,obj->name->c_str()); break; // -2 and arrays
					}
				}
				
				lua_pushvalue(L,utils);
				lua_setglobal(L,"vputils");
				if(includeGamecore)
				{
					lua_pushvalue(L,statics);
					lua_setglobal(L,"gamecore-statics");
					lua_pushvalue(L,types);
					lua_setglobal(L,"LuaTypes");
				}
				lua_settop(L,base);
			}
			
		};
		
		void DoRegisterScriptDataNew(lua_State* L) {
			BasicScriptingApiCollection coll;
			ScriptingSupport::registerApi(&coll);
			coll.push(L,true);
		}
		
		//-------------------------------------------------------------------------------------------------//
		
		void RegisterSupportStuff(lua_State* L) {}
		
		bool skipGamecoreCreation = false ;
		lua_State* supportState = NULL ;

		void executeSupportEvent(const char* event) {
			lua_getglobal(supportState,"_eventfunc");
			lua_pushstring(supportState,event);
			lua_pcall(supportState,1,0,0);
		}
		

		void DoRegisterScriptData(lua_State* L)
		{
			DoRegisterScriptDataNew(L);
			executeSupportEvent("gc_post");
		}
	}

	void NotifyDatabaseCached() {
		if( supportState == NULL ) {
			ICvEngineScriptSystem1* sys = gDLL->GetScriptSystem();
			skipGamecoreCreation = true;
			supportState = sys->CreateLuaThread("!VPDLL");
			skipGamecoreCreation = false;
			RegisterSupportStuff(supportState); 
			RunScript(supportState,"GamecoreInit.lua");
		}
		executeSupportEvent("gc_reset");
	}

	void NotifyDllUnload(bool bProcessExit) {
		// At process exit the EXE has already closed Lua: supportState is freed memory by then.
		if( bProcessExit || supportState == NULL ) return;
		executeSupportEvent("shutdown"); // engine's FreeLuaThread seems to not work at this point. Tell our lua context to manually clean up!
	}

	void LuaPCall(lua_State* L,lua_CFunction f) { luaVp_pcall(L,f); }
	void LuaPCall(lua_State* L,lua_CVoidFunc f) { luaVp_pcall(L,f); }

	void RegisterScriptData( lua_State* L ) { if( !skipGamecoreCreation ) DoRegisterScriptData(L); }
	void RunScript(lua_State* L, const char* script) { gDLL->GetScriptSystem()->LoadFile(L,script); }


	//------------------------------------------------------------------------------
	bool CallHook(ICvEngineScriptSystem1* pkScriptSystem, const char* szName, ICvEngineScriptSystemArgs1* args, bool& value)
	{
		if (MOD_API_DISABLE_LUA_HOOKS)
			return false;

		// Must release our lock so that if the main thread has the Lua lock and is waiting for the Game Core lock, we don't freeze
		bool bHadLock = gDLL->HasGameCoreLock();
		if(bHadLock)
			gDLL->ReleaseGameCoreLock();
		bool bResult = pkScriptSystem->CallHook(szName, args, value);
		if(bHadLock)
			gDLL->GetGameCoreLock();
		return bResult;
	}

	//------------------------------------------------------------------------------
	bool CallTestAll(ICvEngineScriptSystem1* pkScriptSystem, const char* szName, ICvEngineScriptSystemArgs1* args, bool& value)
	{
		if (MOD_API_DISABLE_LUA_HOOKS)
			return false;

		// Must release our lock so that if the main thread has the Lua lock and is waiting for the Game Core lock, we don't freeze
		bool bHadLock = gDLL->HasGameCoreLock();
		if(bHadLock)
			gDLL->ReleaseGameCoreLock();
		bool bResult = pkScriptSystem->CallTestAll(szName, args, value);
		if(bHadLock)
			gDLL->GetGameCoreLock();
		return bResult;
	}

	//------------------------------------------------------------------------------
	bool CallTestAny(ICvEngineScriptSystem1* pkScriptSystem, const char* szName, ICvEngineScriptSystemArgs1* args, bool& value)
	{
		if (MOD_API_DISABLE_LUA_HOOKS)
			return false;

		// Must release our lock so that if the main thread has the Lua lock and is waiting for the Game Core lock, we don't freeze
		bool bHadLock = gDLL->HasGameCoreLock();
		if(bHadLock)
			gDLL->ReleaseGameCoreLock();
		bool bResult = pkScriptSystem->CallTestAny(szName, args, value);
		if(bHadLock)
			gDLL->GetGameCoreLock();
		return bResult;
	}

	//------------------------------------------------------------------------------
	bool CallAccumulator(_In_ ICvEngineScriptSystem1* pkScriptSystem, _In_z_ const char* szName, _In_opt_ ICvEngineScriptSystemArgs1* args, int& value)
	{
		if (MOD_API_DISABLE_LUA_HOOKS)
			return false;

		// Must release our lock so that if the main thread has the Lua lock and is waiting for the Game Core lock, we don't freeze
		bool bHadLock = gDLL->HasGameCoreLock();
		if(bHadLock)
			gDLL->ReleaseGameCoreLock();
		bool bResult = pkScriptSystem->CallAccumulator(szName, args, value);
		if(bHadLock)
			gDLL->GetGameCoreLock();
		return bResult;
	}

	//------------------------------------------------------------------------------
	bool CallAccumulator(_In_ ICvEngineScriptSystem1* pkScriptSystem, _In_z_ const char* szName, _In_opt_ ICvEngineScriptSystemArgs1* args, float& value)
	{
		if (MOD_API_DISABLE_LUA_HOOKS)
			return false;

		// Must release our lock so that if the main thread has the Lua lock and is waiting for the Game Core lock, we don't freeze
		bool bHadLock = gDLL->HasGameCoreLock();
		if(bHadLock)
			gDLL->ReleaseGameCoreLock();
		bool bResult = pkScriptSystem->CallAccumulator(szName, args, value);
		if(bHadLock)
			gDLL->GetGameCoreLock();
		return bResult;
	}

	//------------------------------------------------------------------------------
}