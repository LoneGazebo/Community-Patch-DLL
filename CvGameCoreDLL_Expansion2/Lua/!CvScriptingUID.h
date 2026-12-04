#pragma once
#ifndef INCLUDED_SCRIPTING_UID
#define INCLUDED_SCRIPTING_UID


namespace UIDSystem {

	typedef unsigned long long QWORD;
	
	typedef QWORD uid_t;
	
	static const size_t INDEX_BITS = 24;
	static const size_t TYPEID_BITS = 8;
	
	static const size_t UID_TOTAL_BITS = 8*sizeof(uid_t);
	
	static const uid_t INDEX_BITMASK = (((uid_t)1)<<INDEX_BITS)-1;
	static const uid_t INDEX_BITMASK_INV = ~INDEX_BITMASK;
	
	static const size_t TYPEID_OFFSET = INDEX_BITS;
	static const uid_t TYPEID_BITMASK = ((((uid_t)1)<<TYPEID_BITS)-1)<<TYPEID_OFFSET;
	static const uid_t TYPEID_BITMASK_INV = ~TYPEID_BITMASK;
	
	static const size_t SERIAL_OFFSET = TYPEID_OFFSET+TYPEID_BITS;
	static const size_t SERIAL_BITS = UID_TOTAL_BITS - (SERIAL_OFFSET);
	static const uid_t SERIAL_BITMASK = ((((uid_t)1)<<SERIAL_BITS)-1)<<(SERIAL_OFFSET);
	static const uid_t SERIAL_BITMASK_INV = ~SERIAL_BITMASK;

	typedef uid_t serial_t;
	typedef size_t index_t;
	typedef unsigned char ttag_t;
	
	template<class T> struct TYPES;

	struct UID_RECORD {
		UID_RECORD() : obj(NULL), uid(0) {}
		bool operator==(const uid_t& uid_cmp) const { return uid_cmp==uid; }
		
		void setIndex(uid_t index) { (uid&=INDEX_BITMASK_INV)|=(index&INDEX_BITMASK); }
		index_t index() const { return ((index_t)uid)&((index_t)INDEX_BITMASK); }
		bool matchesIndex(uid_t other) const { return !((uid^other)&INDEX_BITMASK); }
		
		void setTypeTag(ttag_t tt) { (uid&=TYPEID_BITMASK_INV)|=(((uid_t)tt)<<TYPEID_OFFSET); }
		ttag_t typeTag() const { return (uid&TYPEID_BITMASK)>>TYPEID_OFFSET; }
		bool matchesType(uid_t other) const { return !((uid^other)&TYPEID_BITMASK); }
		
		void setSerial(uid_t serial) { (uid&=SERIAL_BITMASK_INV)|=((serial<<SERIAL_OFFSET)&SERIAL_BITMASK); }
		uid_t serial() const { return (uid&SERIAL_BITMASK)>>SERIAL_OFFSET; }
		bool matchesSerial(uid_t other) const { return !((uid^other)&SERIAL_BITMASK); }
		
		uid_t raw() const { return uid; }
		
		void invalidate(index_t index) { uid = 0; setIndex(index); }
		
		void* obj;
	private:
		uid_t uid;
	};

	bool isShutdown();
	void* validObject(uid_t);
	const UID_RECORD* getRecordFromIndex(index_t);

	struct UIDObjectBase {
		void releaseScriptingUID() { syncReleaseUID(&uid_record_ptr); }
	protected:
		friend struct UID;
		UIDObjectBase() : uid_record_ptr(NULL) {}
		void acquireScriptingUID(void* obj, ttag_t type_tag) { syncAcquireUID(&uid_record_ptr, obj, type_tag); }
		~UIDObjectBase() { releaseScriptingUID(); }
		UIDObjectBase(const UIDObjectBase&);
		UIDObjectBase& operator=(const UIDObjectBase&);
		UID_RECORD* uid_record_ptr;
		static void syncAcquireUID(UID_RECORD**,void*,ttag_t);
		static void syncReleaseUID(UID_RECORD**);
		static void syncRegisterType(ttag_t*,const char*);
	};

	template<class T>
	struct UIDObject : UIDObjectBase {
		// Acquired in the body (not the base initializer) so 'this' isn't used before the base exists.
		// Stores the most-derived pointer; also works for UIDObject<CvPlayerAI> as a base of CvPlayer.
		UIDObject() { acquireScriptingUID(static_cast<T*>(this), getTypeTag()); }
		UIDObject(const UIDObject&) : UIDObjectBase() { acquireScriptingUID(static_cast<T*>(this), getTypeTag()); }
		UIDObject& operator=(const UIDObject&) { return *this; }
		static ttag_t getTypeTag() {
			static ttag_t ret = 0;
			if(!ret) { syncRegisterType(&ret,T::getTypeName()); }
			return ret;
		}
	};	
	
	// Design: Always check if getValidObject returned NULL (normal path, fast) and if so you can check why afterwards (error path, slow)
	struct UID {
		
		void* validObject() const { return UIDSystem::validObject(uid); }
		void* validObject(ttag_t tag) const { return (((uid&TYPEID_BITMASK)>>TYPEID_OFFSET)==tag) ? UIDSystem::validObject(uid) : NULL; }
		
		//const UID_RECORD* record
		bool isInvalidRecord() const { return !record(); }
		bool isObjectDeleted() const { const UID_RECORD* rec = record(); return rec && !rec->matchesSerial(uid); }
		bool hasWrongTypeTag() const { const UID_RECORD* rec = record(); return rec && !rec->matchesType(uid); }
		bool matchesExternalTag(ttag_t tag) const { const UID_RECORD* rec = record(); return rec && (rec->typeTag()==tag); }
		
		index_t index() const { return uid&INDEX_BITMASK; }
		
		UID(const UIDObjectBase* obj) : uid((!obj || !obj->uid_record_ptr || isShutdown()) ? 0 : obj->uid_record_ptr->raw()) {}
		UID& operator=(const UIDObjectBase* obj) { uid = (!obj || !obj->uid_record_ptr || isShutdown()) ? 0 : obj->uid_record_ptr->raw(); return *this; }
	protected:
		uid_t uid;
		const UID_RECORD* record() const { return getRecordFromIndex(index()); }
	};
}

typedef UIDSystem::UID ScriptingUID;
typedef UIDSystem::ttag_t uid_ttag_t;
typedef UIDSystem::index_t uid_index_t;
typedef UIDSystem::uid_t uid_uid_t;

#define SCRIPTING_UID_INVALIDATE_NOW() releaseScriptingUID()

//#define SCRIPTING_UID_MEMBER(CLASS) friend GlobalUIDSystem::UID_MEMBER<CLASS>; friend GlobalUIDSystem::UID; GlobalUIDSystem::UID_MEMBER<CLASS> m_GlobalUID

// #define DeclareType(TAG,NAME,CLASS) class CLASS; template<> struct GlobalUIDSystem::TYPES<CLASS> { static const ttag_t ID = TAG; };

// DeclareType(0x41524541 /*AREA*/, Area, CvArea);
// DeclareType(0x43495459 /*CITY*/, City, CvCity);
// DeclareType(0x4445414C /*DEAL*/, Deal, CvDeal);
// DeclareType(0x4C454147 /*LEAG*/, League, CvLeague);

// DeclareType(0x504C5952 /*PLYR*/, PlayerBase, CvPlayer);
// DeclareType(0x504C5952 /*PLYR*/, Player, CvPlayerAI);

// DeclareType(0x504C4F54 /*PLOT*/, Plot, CvPlot);
// DeclareType(0x5445414D /*TEAM*/, Team, CvTeam);
// DeclareType(0x54455445 /*TETE*/, TeamTechs, CvTeamTechs);
// DeclareType(0x554E4954 /*UNIT*/, Unit, CvUnit);

// #undef DeclareType

#endif