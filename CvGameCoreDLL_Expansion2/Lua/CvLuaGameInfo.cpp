/*	-------------------------------------------------------------------------------------------------------
	© 1991-2012 Take-Two Interactive Software and its subsidiaries.  Developed by Firaxis Games.  
	Sid Meier's Civilization V, Civ, Civilization, 2K Games, Firaxis Games, Take-Two Interactive Software 
	and their respective logos are all trademarks of Take-Two interactive Software, Inc.  
	All other marks and trademarks are the property of their respective owners.  
	All rights reserved. 
	------------------------------------------------------------------------------------------------------- */
//+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
//!	 \file		CvLuaGameInfo.cpp
//!  \brief     Public interface to CvLuaGameInfo.
//!
//!		This file includes the implementation for exposing game infos to Lua.
//!
//+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
#include "CvGameCoreDLLPCH.h"
#include "../CvGameCoreDLLPCH.h"
#include "!VpScriptingSupport.h"

namespace CvLuaGameInfo {
	
	static void pRegisterActions(ScriptingApiCollection* coll)
	{	
		std::vector<CvActionInfo*>& infos = GC.getActionInfo();
		ScriptingApiCollection::Array& actions = coll->addGamecoreArray("GameInfoActions",infos.size());
		
		for(size_t row = 0; row<infos.size(); ++row)
		{
			CvActionInfo* pEntry = infos[row];

			actions.setVal( row, "MissionData", pEntry->getMissionData() );
			actions.setVal( row, "CommandData", pEntry->getCommandData() );

			actions.setVal( row, "AutomateType", pEntry->getAutomateType() );
			actions.setVal( row, "InterfaceModeType", pEntry->getInterfaceModeType() );
			actions.setVal( row, "MissionType", pEntry->getMissionType() );
			actions.setVal( row, "CommandType", pEntry->getCommandType() );
			actions.setVal( row, "ControlType", pEntry->getControlType() );
			actions.setVal( row, "OriginalIndex", pEntry->getOriginalIndex() );

			actions.setVal( row, "ConfirmCommand", pEntry->isConfirmCommand() );
			actions.setVal( row, "Visible", pEntry->isVisible() );
			actions.setVal( row, "SubType", (int)pEntry->getSubType() );

			actions.setVal( row, "Type", pEntry->GetType() );
			actions.setVal( row, "TextKey", pEntry->GetTextKey() );

			actions.setVal( row, "ActionInfoIndex", pEntry->getActionInfoIndex() );
			actions.setVal( row, "HotKeyVal", pEntry->getHotKeyVal() );
			actions.setVal( row, "HotKeyPriority", pEntry->getHotKeyPriority() );
			actions.setVal( row, "HotKeyValAlt", pEntry->getHotKeyValAlt() );
			actions.setVal( row, "HotKeyPriorityAlt", pEntry->getHotKeyPriorityAlt() );
			actions.setVal( row, "OrderPriority", pEntry->getOrderPriority() );

			actions.setVal( row, "AltDown", pEntry->isAltDown() );
			actions.setVal( row, "ShiftDown", pEntry->isShiftDown() );
			actions.setVal( row, "CtrlDown", pEntry->isCtrlDown() );
			actions.setVal( row, "AltDownAlt", pEntry->isAltDownAlt() );
			actions.setVal( row, "ShiftDownAlt", pEntry->isShiftDownAlt() );
			actions.setVal( row, "CtrlDownAlt", pEntry->isCtrlDownAlt() );

			actions.setVal( row, "HotKey", pEntry->getHotKeyString() );
			actions.setVal( row, "Help", pEntry->GetHelp() );
			actions.setVal( row, "DisabledHelp", pEntry->GetDisabledHelp() );
		}
	}
	
	static void pRegisterTypesInfo(ScriptingApiCollection* coll)
	{
		ScriptingApiCollection::Object& map = coll->addGamecoreUtility("GameInfoTypes");

		const CvGlobals::InfosMap& kInfosMap = GC.GetInfoTypes();
		for(CvGlobals::InfosMap::const_iterator it = kInfosMap.begin(); it != kInfosMap.end(); ++it)
		{
			map.namedValue(it->first.c_str(),(int)(it->second));
		}
	}
	
	REGISTER_SCRIPTING_LIBRARY(GameInfoTypes,pRegisterTypesInfo);
	REGISTER_SCRIPTING_LIBRARY(GameInfoActions,pRegisterActions);
}

