#pragma once
#ifndef VP_SCRIPTING_SUPPORT
#define VP_SCRIPTING_SUPPORT

#include "!CvScriptingUID.h"

namespace ScriptingSupport {
	struct ScriptingApiCollection {
		typedef int(*functionType)(lua_State*);
		struct Object {
			virtual void registerFunction( const char* name, functionType func ) = 0;
			virtual void registerFunctionWithAux( const char* name, functionType func, functionType aux ) = 0;
			virtual void namedValue( const char* name, const char* val ) = 0;
			virtual void namedValue( const char* name, int val ) = 0;
			virtual void namedValue( const char* name, bool val ) = 0;
		};
		struct Array {
			virtual void setVal( size_t row, const char* col, const char* val ) = 0;
			virtual void setVal( size_t row, const char* col, int val ) = 0;
			virtual void setVal( size_t row, const char* col, bool val ) = 0;
		};
		virtual Array& addGamecoreArray( const char* name, int rows_hint = 0 ) = 0;
		virtual Object& addGamecoreUtility( const char* name ) = 0;
		// type_tag: the runtime tag of the C++ class (UIDObject<T>::getTypeTag()); instances pushed with it get this type's functions
		virtual Object& addGamecoreType( const char* name, uid_ttag_t type_tag ) = 0;
		virtual Object& addUtility( const char* name ) = 0;
	};

	struct ScriptingRegistryEntryCookie {
		typedef void(*RegisterFunction)(ScriptingApiCollection*);
		ScriptingRegistryEntryCookie(const char* libname,RegisterFunction entrypoint);
		const char* name;
		RegisterFunction func;
		ScriptingRegistryEntryCookie* next;
	};
}
using namespace ScriptingSupport;

#define REGISTER_SCRIPTING_LIBRARY(NAME,ENTRYPOINT) static ScriptingRegistryEntryCookie SCRIPT_LIB_ENTRY_##NAME(#NAME,&ENTRYPOINT)

class ScriptingContextHandle;

class ScriptingContext {
public:
	virtual void notifyDatabaseCached() = 0; // Gamecore scripting api might have changed!
	virtual void notifyGamecoreDllUnload(bool processExit) = 0;
protected:
	~ScriptingContext() {} // contexts are never deleted through this interface
};

namespace ScriptingSupport {
	ScriptingContextHandle* registerContext( ScriptingContext* context );
	void unregisterContext( ScriptingContextHandle* handle );
	void registerApi( ScriptingApiCollection* collector );
}


/*
class VirtualLuaState {
	virtual bool runScript( const char* file ) ;
	virtual bool callGlobal( const char* obj ) ;
	
	void push
}

namespace Client {
	VirtualLuaState* newClientsideLuaState( const char* name ) ;
	void releaseClientsideLuaState( VirtualLuaState* state ) ;
	bool runScriptFromVFS( lua_State* L, const char* name ) ;
}




*/

#endif