/*	-------------------------------------------------------------------------------------------------------
	© 1991-2012 Take-Two Interactive Software and its subsidiaries.  Developed by Firaxis Games.  
	Sid Meier's Civilization V, Civ, Civilization, 2K Games, Firaxis Games, Take-Two Interactive Software 
	and their respective logos are all trademarks of Take-Two interactive Software, Inc.  
	All other marks and trademarks are the property of their respective owners.  
	All rights reserved. 
	------------------------------------------------------------------------------------------------------- */

#include "CvGameCoreDLLPCH.h"
#include "CvEconomicAI.h"
#include "ICvDLLUserInterface.h"
#include "CvGameCoreUtils.h"
#include "CvMinorCivAI.h"
#include "CvGrandStrategyAI.h"
#include "CvMilitaryAI.h"
#include "CvImprovementClasses.h"
#include "CvGreatPersonInfo.h"
#include "CvAStar.h"
#include "CvCitySpecializationAI.h"
#include "CvTypes.h"
#include "cvStopWatch.h"
#include "CvSpanSerialization.h"
#include "CvGameCoreEnumSerialization.h"
#include "CvInternalGameCoreUtils.h"
#include "SqliteLoggerRegistrations.h"

// must be included after all other headers
#include "LintFree.h"

FDataStream& operator>>(FDataStream& loadFrom, PurchaseType& writeTo)
{
	return ReadBasicEnum<int>(loadFrom, writeTo);
}
FDataStream& operator<<(FDataStream& saveTo, const PurchaseType& readFrom)
{
	return WriteBasicEnum<int>(saveTo, readFrom);
}

FDataStream& operator>>(FDataStream& loadFrom, ReconState& writeTo)
{
	return ReadBasicEnum<int>(loadFrom, writeTo);
}
FDataStream& operator<<(FDataStream& saveTo, const ReconState& readFrom)
{
	return WriteBasicEnum<int>(saveTo, readFrom);
}

//=====================================
// CvEconomicAIStrategyXMLEntry
//=====================================
CvEconomicAIStrategyXMLEntry::CvEconomicAIStrategyXMLEntry(void):
	m_piPlayerFlavorValue(NULL),
	m_piCityFlavorValue(NULL),
	m_iWeightThreshold(0),
	m_piPersonalityFlavorThresholdMod(NULL),
	m_bNoMinorCivs(false),
	m_iTechPrereq(NO_TECH),
	m_iTechObsolete(NO_TECH),
	m_iMinimumNumTurnsExecuted(0),
	m_iCheckTriggerTurnCount(0),
	m_iFirstTurnExecuted(0),
	m_eAdvisor(NO_ADVISOR_TYPE),
	m_iAdvisorCounselImportance(1)
{
}
//------------------------------------------------------------------------------
CvEconomicAIStrategyXMLEntry::~CvEconomicAIStrategyXMLEntry(void)
{
	SAFE_DELETE_ARRAY(m_piPlayerFlavorValue);
	SAFE_DELETE_ARRAY(m_piCityFlavorValue);
	SAFE_DELETE_ARRAY(m_piPersonalityFlavorThresholdMod);
}
//------------------------------------------------------------------------------
bool CvEconomicAIStrategyXMLEntry::CacheResults(Database::Results& kResults, CvDatabaseUtility& kUtility)
{
	if(!CvBaseInfo::CacheResults(kResults, kUtility))
		return false;

	//Basic Properties
	m_bNoMinorCivs					= kResults.GetBool("NoMinorCivs");
	m_iCheckTriggerTurnCount		= kResults.GetInt("CheckTriggerTurnCount");
	m_iMinimumNumTurnsExecuted		= kResults.GetInt("MinimumNumTurnsExecuted");
	m_iWeightThreshold				= kResults.GetInt("WeightThreshold");
	m_iFirstTurnExecuted            = kResults.GetInt("FirstTurnExecuted");

	const char* strAdvisor = kResults.GetText("Advisor");
	m_eAdvisor = NO_ADVISOR_TYPE;
	if(strAdvisor)
	{
		if(strcmp(strAdvisor, "MILITARY") == 0)
		{
			m_eAdvisor = ADVISOR_MILITARY;
		}
		else if(strcmp(strAdvisor, "ECONOMIC") == 0)
		{
			m_eAdvisor = ADVISOR_ECONOMIC;
		}
		else if(strcmp(strAdvisor, "FOREIGN") == 0)
		{
			m_eAdvisor = ADVISOR_FOREIGN;
		}
		else if(strcmp(strAdvisor, "SCIENCE") == 0)
		{
			m_eAdvisor = ADVISOR_SCIENCE;
		}
	}

	m_strAdvisorCounselText = kResults.GetText("AdvisorCounsel");
	m_iAdvisorCounselImportance = kResults.GetInt("AdvisorCounselImportance");

	//References
	const char* szTextVal = NULL;
	szTextVal = kResults.GetText("TechPrereq");
	m_iTechPrereq = GC.getInfoTypeForString(szTextVal, true);

	szTextVal = kResults.GetText("TechObsolete");
	m_iTechObsolete = GC.getInfoTypeForString(szTextVal, true);

	//Arrays
	//Arrays
	const char* szType = GetType();
	kUtility.SetFlavors(m_piPlayerFlavorValue, "AIEconomicStrategy_Player_Flavors",
	                    "AIEconomicStrategyType", szType);
	kUtility.SetFlavors(m_piCityFlavorValue, "AIEconomicStrategy_City_Flavors",
		"AIEconomicStrategyType", szType);


	kUtility.SetFlavors(m_piPersonalityFlavorThresholdMod,
	                    "AIEconomicStrategy_PersonalityFlavorThresholdMods",
	                    "AIEconomicStrategyType", szType);

	return true;
}

/// What player flavors will be added by adopting this Strategy?
int CvEconomicAIStrategyXMLEntry::GetPlayerFlavorValue(int i) const
{
	PRECONDITION(i < GC.getNumFlavorTypes(), "Index out of bounds");
	PRECONDITION(i > -1, "Index out of bounds");
	return m_piPlayerFlavorValue ? m_piPlayerFlavorValue[i] : -1;
}

/// What city flavors will be added by adopting this Strategy?
int CvEconomicAIStrategyXMLEntry::GetCityFlavorValue(int i) const
{
	PRECONDITION(i < GC.getNumFlavorTypes(), "Index out of bounds");
	PRECONDITION(i > -1, "Index out of bounds");
	return m_piCityFlavorValue ? m_piCityFlavorValue[i] : -1;
}

/// The amount of weight a Strategy must accumulate to be adopted (if applicable)
int CvEconomicAIStrategyXMLEntry::GetWeightThreshold() const
{
	return m_iWeightThreshold;
}

/// How do a player's Personality Flavors affect the Threshold for adopting a Strategy? (if applicable)
int CvEconomicAIStrategyXMLEntry::GetPersonalityFlavorThresholdMod(int i) const
{
	PRECONDITION(i < GC.getNumFlavorTypes(), "Index out of bounds");
	PRECONDITION(i > -1, "Index out of bounds");
	return m_piPersonalityFlavorThresholdMod ? m_piPersonalityFlavorThresholdMod[i] : -1;
}

/// Is this a valid strategy for Minor Civs to use?
bool CvEconomicAIStrategyXMLEntry::IsNoMinorCivs() const
{
	return m_bNoMinorCivs;
}

/// Technology prerequisite an AI Player must have to enable this Strategy
int CvEconomicAIStrategyXMLEntry::GetTechPrereq() const
{
	return m_iTechPrereq;
}

/// Technology that obsoletes this Strategy for an AI Player
int CvEconomicAIStrategyXMLEntry::GetTechObsolete() const
{
	return m_iTechObsolete;
}

/// Minimum # of turns this AI Strategy must be executed for - don't want the AI starting then stopping Strategies every turn
int CvEconomicAIStrategyXMLEntry::GetMinimumNumTurnsExecuted() const
{
	return m_iMinimumNumTurnsExecuted;
}

/// Once this Strategy has been adopted, check the Trigger conditions every X turns to see if it's maintained
int CvEconomicAIStrategyXMLEntry::GetCheckTriggerTurnCount() const
{
	return m_iCheckTriggerTurnCount;
}

/// First turn to check for adoption
int CvEconomicAIStrategyXMLEntry::GetFirstTurnExecuted() const
{
	return m_iFirstTurnExecuted;
}

AdvisorTypes CvEconomicAIStrategyXMLEntry::GetAdvisor() const
{
	return m_eAdvisor;
}

const char* CvEconomicAIStrategyXMLEntry::GetAdvisorCounselText() const
{
	return m_strAdvisorCounselText.c_str();
}

int CvEconomicAIStrategyXMLEntry::GetAdvisorCounselImportance() const
{
	return m_iAdvisorCounselImportance;
}

//=====================================
// CvEconomicAIStrategyXMLEntries
//=====================================
/// Constructor
CvEconomicAIStrategyXMLEntries::CvEconomicAIStrategyXMLEntries(void)
{

}

/// Destructor
CvEconomicAIStrategyXMLEntries::~CvEconomicAIStrategyXMLEntries(void)
{
	DeleteArray();
}

/// Returns vector of AIStrategy entries
std::vector<CvEconomicAIStrategyXMLEntry*>& CvEconomicAIStrategyXMLEntries::GetEconomicAIStrategyEntries()
{
	return m_paAIStrategyEntries;
}

/// Number of defined AIStrategies
int CvEconomicAIStrategyXMLEntries::GetNumEconomicAIStrategies()
{
	return m_paAIStrategyEntries.size();
}

/// Clear AIStrategy entries
void CvEconomicAIStrategyXMLEntries::DeleteArray()
{
	for(std::vector<CvEconomicAIStrategyXMLEntry*>::iterator it = m_paAIStrategyEntries.begin(); it != m_paAIStrategyEntries.end(); ++it)
	{
		SAFE_DELETE(*it);
	}

	m_paAIStrategyEntries.clear();
}

/// Get a specific entry
CvEconomicAIStrategyXMLEntry* CvEconomicAIStrategyXMLEntries::GetEntry(int index)
{
	return (index != NO_ECONOMICAISTRATEGY) ? m_paAIStrategyEntries[index] : NULL;
}

//=====================================
// CvEconomicAI
//=====================================

/// Constructor
CvEconomicAI::CvEconomicAI():
	m_pabUsingStrategy(NULL),
	m_paiTurnStrategyAdopted(NULL)
{
}

/// Destructor
CvEconomicAI::~CvEconomicAI(void)
{
	Uninit();
}

/// Initialize
void CvEconomicAI::Init(CvEconomicAIStrategyXMLEntries* pAIStrategies, CvPlayer* pPlayer)
{
	// Store off the pointer to the AIStrategies active for this game
	m_pAIStrategies = pAIStrategies;

	m_pPlayer = pPlayer;

	// Initialize arrays
	ASSERT(m_pabUsingStrategy==NULL, "about to leak memory, CvStrategyAI::m_pabUsingStrategy");
	m_pabUsingStrategy = FNEW(bool[m_pAIStrategies->GetNumEconomicAIStrategies()], c_eCiv5GameplayDLL, 0);

	ASSERT(m_paiTurnStrategyAdopted==NULL, "about to leak memory, CvStrategyAI::m_paiTurnStrategyAdopted");
	m_paiTurnStrategyAdopted = FNEW(int[m_pAIStrategies->GetNumEconomicAIStrategies()], c_eCiv5GameplayDLL, 0);

	m_aiTempFlavors.init();

	m_RequestedSavings.clear();

	Reset();
}

/// Deallocate memory created in initialize
void CvEconomicAI::Uninit()
{
	SAFE_DELETE_ARRAY(m_pabUsingStrategy);
	SAFE_DELETE_ARRAY(m_paiTurnStrategyAdopted);
	m_aiTempFlavors.uninit();
}

/// Reset AIStrategy status array to all false
void CvEconomicAI::Reset()
{
	int iI = 0;

	for(iI = 0; iI < m_pAIStrategies->GetNumEconomicAIStrategies(); iI++)
	{
		m_pabUsingStrategy[iI] = false;
		m_paiTurnStrategyAdopted[iI] = -1;
	}

	m_vPlotsToExploreLand.clear();
	m_vPlotsToExploreCoast.clear();
	m_vPlotsToExploreOcean.clear();

	for(uint ui = 0; ui < NUM_PURCHASE_TYPES; ui++)
	{
		CvPurchaseRequest request;
		request.m_eType = (PurchaseType)ui;
		request.m_iAmount = 0;
		request.m_iPriority = 0;
		m_RequestedSavings.push_back(request);
	}

	m_iExplorersDisbanded = 0;
	m_eReconState = NO_RECON_STATE;
	m_eNavalReconState = NO_RECON_STATE;
	m_iLastTurnWorkerDisbanded = -1;
	m_iVisibleAntiquitySites = 0;
	m_iVisibleAntiquitySitesOwn = 0;
	m_iVisibleHiddenAntiquitySitesOwn = 0;
	m_iVisibleAntiquitySitesNeutral = 0;
	m_iExplorersNeeded = 0;
	m_iNavalExplorersNeeded = 0;
}

///
template<typename EconomicAI, typename Visitor>
void CvEconomicAI::Serialize(EconomicAI& economicAI, Visitor& visitor)
{
	ASSERT(economicAI.m_pAIStrategies != NULL);
	const int iNumStrategies = economicAI.m_pAIStrategies->GetNumEconomicAIStrategies();
	ASSERT(iNumStrategies > 0, "Number of AIStrategies to serialize is expected to greater than 0");
	visitor(MakeConstSpan(economicAI.m_pabUsingStrategy, iNumStrategies));
	visitor(MakeConstSpan(economicAI.m_paiTurnStrategyAdopted, iNumStrategies));

	visitor(economicAI.m_vPlotsToExploreLand);
	visitor(economicAI.m_vPlotsToExploreCoast);
	visitor(economicAI.m_vPlotsToExploreOcean);

	visitor(economicAI.m_eReconState);
	visitor(economicAI.m_eNavalReconState);
	visitor(economicAI.m_iExplorersDisbanded);
	visitor(economicAI.m_iLastTurnWorkerDisbanded);
	visitor(economicAI.m_iVisibleAntiquitySites);
	visitor(economicAI.m_iVisibleAntiquitySitesOwn);
	visitor(economicAI.m_iVisibleHiddenAntiquitySitesOwn);
	visitor(economicAI.m_iVisibleAntiquitySitesNeutral);
	visitor(economicAI.m_iExplorersNeeded);
	visitor(economicAI.m_iNavalExplorersNeeded);

	visitor(economicAI.m_RequestedSavings);
}

/// Serialization read
void CvEconomicAI::Read(FDataStream& kStream)
{
	CvStreamLoadVisitor serialVisitor(kStream);
	CvEconomicAI::Serialize(*this, serialVisitor);
}

/// Serialization write
void CvEconomicAI::Write(FDataStream& kStream) const
{
	CvStreamSaveVisitor serialVisitor(kStream);
	CvEconomicAI::Serialize(*this, serialVisitor);
}

FDataStream& operator>>(FDataStream& stream, CvEconomicAI& economicAI)
{
	economicAI.Read(stream);
	return stream;
}
FDataStream& operator<<(FDataStream& stream, const CvEconomicAI& economicAI)
{
	economicAI.Write(stream);
	return stream;
}

/// Returns the Player object the Strategies are associated with
CvPlayer* CvEconomicAI::GetPlayer()
{
	return m_pPlayer;
}

/// Returns AIStrategies object stored in this class
CvEconomicAIStrategyXMLEntries* CvEconomicAI::GetEconomicAIStrategies()
{
	return m_pAIStrategies;
}

/// Returns whether or not a player has adopted this Strategy
bool CvEconomicAI::IsUsingStrategy(EconomicAIStrategyTypes eStrategy)
{
	if (eStrategy == NO_ECONOMICAISTRATEGY)
		return false;

	return m_pabUsingStrategy[(int) eStrategy];
}

/// Signifies that eStrategy is now being utilized by this AI Player
void CvEconomicAI::SetUsingStrategy(EconomicAIStrategyTypes eStrategy, bool bValue)
{
	if(m_pabUsingStrategy[eStrategy] != bValue)
	{
		m_pabUsingStrategy[eStrategy] = bValue;

		if(bValue)
		{
			SetTurnStrategyAdopted(eStrategy, GC.getGame().getGameTurn());
		}
		else
		{
			SetTurnStrategyAdopted(eStrategy, -1);
		}

		LogStrategy(eStrategy, bValue);
	}
}

/// Returns the turn on which a Strategy was adopted (-1 if it hasn't been)
int CvEconomicAI::GetTurnStrategyAdopted(EconomicAIStrategyTypes eStrategy)
{
	return m_paiTurnStrategyAdopted[(int) eStrategy];
}

/// Sets the turn number eStrategy was most recently adopted
void CvEconomicAI::SetTurnStrategyAdopted(EconomicAIStrategyTypes eStrategy, int iValue)
{
	m_paiTurnStrategyAdopted[(int) eStrategy] = iValue;
}

/// Build log filename
CvString CvEconomicAI::GetLogFileName(CvString& playerName) const
{
	CvString strLogName;

	// Open the log file
	if(GC.getPlayerAndCityAILogSplit())
	{
		strLogName = "PlayerEconomyAILog_" + playerName + ".csv";
	}
	else
	{
		strLogName = "PlayerEconomyAILog.csv";
	}

	return strLogName;
}

void CvEconomicAI::LogEconomyMessage(const CvString& strMsg)
{
	if(GC.getLogging() && GC.getAILogging())
	{
		CvString strOutBuf;
		CvString strBaseString;
		CvString strTemp;
		CvString szTemp2;
		CvString strPlayerName;
		FILogFile* pLog = NULL;

		strPlayerName = m_pPlayer->getCivilizationShortDescription();
		pLog = LOGFILEMGR.GetLog(GetLogFileName(strPlayerName), FILogFile::kDontTimeStamp);

		// Get the leading info for this line
		strBaseString.Format("%03d, ", GC.getGame().getElapsedGameTurns());
		strBaseString += strPlayerName + ", ";
		strOutBuf = strBaseString + strMsg;
		pLog->Msg(strOutBuf);
	}
}

// Do Turn & Strategy Trigger Functions beneath this line

/// Called every turn to see what Strategies this player should using (or not)
void CvEconomicAI::DoTurn()
{
	LogMonitor();
	LogCityMonitor();
	LogBuildingYields();
	LogReligionBeliefYields();

	// Functions that need to run before we look at strategies
	DoReconState();
	DoAntiquitySites();

	int iStrategiesLoop = 0;

	// Loop through all strategies
	for(iStrategiesLoop = 0; iStrategiesLoop < GetEconomicAIStrategies()->GetNumEconomicAIStrategies(); iStrategiesLoop++)
	{
		EconomicAIStrategyTypes eStrategy = (EconomicAIStrategyTypes) iStrategiesLoop;
		CvEconomicAIStrategyXMLEntry* pStrategy = GetEconomicAIStrategies()->GetEntry(iStrategiesLoop);
		CvString strStrategyName = (CvString) pStrategy->GetType();

		// Minor Civs can't run some Strategies
		if(m_pPlayer->isMinorCiv() && pStrategy->IsNoMinorCivs())
		{
			continue;
		}

		bool bTestStrategyStart = true;

		// Do we already have this Strategy adopted?
		if(IsUsingStrategy(eStrategy))
		{
			bTestStrategyStart = false;
		}
		else
		{
			// Has the prereq Tech necessary?
			if(pStrategy->GetTechPrereq() != NO_TECH && !GET_TEAM(GetPlayer()->getTeam()).GetTeamTechs()->HasTech((TechTypes) pStrategy->GetTechPrereq()))
			{
				bTestStrategyStart = false;
			}

			// Has the Tech which obsoletes this Strategy?
			if(bTestStrategyStart && pStrategy->GetTechObsolete() != NO_TECH && GET_TEAM(GetPlayer()->getTeam()).GetTeamTechs()->HasTech((TechTypes) pStrategy->GetTechObsolete()))
			{
				bTestStrategyStart = false;
			}

			// Not time to check this yet?
			if(GC.getGame().getGameTurn() < pStrategy->GetFirstTurnExecuted())
			{
				bTestStrategyStart = false;
			}
		}

		bool bTestStrategyEnd = false;

		// Strategy is active, check to see if we should even try to disable it
		if(IsUsingStrategy(eStrategy))
		{
			if(pStrategy->GetCheckTriggerTurnCount() > 0)
			{
				// Is it a turn where we want to check to see if this Strategy is maintained?
				if((GC.getGame().getGameTurn() - GetTurnStrategyAdopted(eStrategy)) % pStrategy->GetCheckTriggerTurnCount() == 0)
				{
					bTestStrategyEnd = true;
				}
			}

			if(bTestStrategyEnd && pStrategy->GetMinimumNumTurnsExecuted() > 0)
			{
				// Has the minimum # of turns passed for this Strategy?
				if(GC.getGame().getGameTurn() < GetTurnStrategyAdopted(eStrategy) + pStrategy->GetMinimumNumTurnsExecuted())
				{
					bTestStrategyEnd = false;
				}
			}
		}

		// Check Strategy Triggers
		// Functionality and existence of specific Strategies is hardcoded here, but data is stored in XML so it's easier to modify

		if(bTestStrategyStart || bTestStrategyEnd)
		{
			bool bStrategyShouldBeActive = false;

			// Has the Tech which obsoletes this Strategy? If so, Strategy should be deactivated regardless of other factors
			if(pStrategy->GetTechObsolete() != NO_TECH && GET_TEAM(GetPlayer()->getTeam()).GetTeamTechs()->HasTech((TechTypes) pStrategy->GetTechObsolete()))
			{
				bStrategyShouldBeActive = false;
			}
			// Strategy isn't obsolete, so test triggers as normal
			else
			{
				// Check all of the Strategy Triggers
				if (strStrategyName == "ECONOMICAISTRATEGY_NEED_RECON")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_NeedRecon(eStrategy, m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_ENOUGH_RECON")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_EnoughRecon(m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_REALLY_NEED_RECON_SEA")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_ReallyNeedReconSea(m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_NEED_RECON_SEA")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_NeedReconSea(eStrategy, m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_ENOUGH_RECON_SEA")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_EnoughReconSea(m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_EARLY_EXPANSION")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_EarlyExpansion(eStrategy, m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_ENOUGH_EXPANSION")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_EnoughExpansion(eStrategy, m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_NEED_HAPPINESS")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_NeedHappiness(eStrategy, m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_NEED_HAPPINESS_CRITICAL")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_NeedHappinessCritical(eStrategy, m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_CITIES_NEED_NAVAL_GROWTH")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_CitiesNeedNavalGrowth(eStrategy, m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_CITIES_NEED_NAVAL_TILE_IMPROVEMENT")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_CitiesNeedNavalTileImprovement(eStrategy, m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_FOUND_CITY")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_FoundCity(eStrategy, m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_TRADE_WITH_CITY_STATE")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_TradeWithCityState(eStrategy, m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_INFLUENCE_CITY_STATE")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_InfluenceCityState(eStrategy, m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_NEED_IMPROVEMENT_FOOD")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_NeedImprovement(m_pPlayer, YIELD_FOOD);
				else if (strStrategyName == "ECONOMICAISTRATEGY_NEED_IMPROVEMENT_PRODUCTION")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_NeedImprovement(m_pPlayer, YIELD_PRODUCTION);
				else if (strStrategyName == "ECONOMICAISTRATEGY_ONE_OR_FEWER_COASTAL_CITIES")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_OneOrFewerCoastalCities(m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_LOSING_MONEY")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_LosingMoney(eStrategy, m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_TOO_MANY_UNITS")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_TooManyUnits(m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_ISLAND_START")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_IslandStart(eStrategy, m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_EXPAND_TO_OTHER_CONTINENTS")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_ExpandToOtherContinents(eStrategy, m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_MOSTLY_ON_THE_COAST")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_MostlyOnTheCoast(m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_GS_CULTURE")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_GS_Culture(m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_GS_CONQUEST")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_GS_Conquest(m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_GS_DIPLOMACY")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_GS_Diplomacy(m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_GS_SPACESHIP")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_GS_Spaceship(m_pPlayer);
				else if (strStrategyName == "ECONOMICAISTRATEGY_GS_SPACESHIP_HOMESTRETCH")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_GS_SpaceshipHomestretch(m_pPlayer);
				else if(strStrategyName == "ECONOMICAISTRATEGY_DEVELOPING_RELIGION")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_DevelopingReligion(m_pPlayer);
				else if(strStrategyName == "ECONOMICAISTRATEGY_TECH_LEADER")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_TechLeader(m_pPlayer);
				else if(strStrategyName == "ECONOMICAISTRATEGY_NEED_ARCHAEOLOGISTS")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_NeedArchaeologists(m_pPlayer);
				else if(strStrategyName == "ECONOMICAISTRATEGY_ENOUGH_ARCHAEOLOGISTS")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_EnoughArchaeologists(m_pPlayer);
				else if(strStrategyName == "ECONOMICAISTRATEGY_NEED_DIPLOMATS")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_NeedDiplomats(m_pPlayer);
				else if(strStrategyName == "ECONOMICAISTRATEGY_NEED_DIPLOMATS_CRITICAL")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_NeedDiplomatsCritical(m_pPlayer);
				else if(strStrategyName == "ECONOMICAISTRATEGY_NEED_MUSEUMS")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_NeedMuseums(m_pPlayer);
				else if(strStrategyName == "ECONOMICAISTRATEGY_NEED_GUILDS")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_NeedGuilds(m_pPlayer);
				else if(strStrategyName == "ECONOMICAISTRATEGY_CONCERT_TOUR")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_ConcertTour(eStrategy, m_pPlayer);
				else if(strStrategyName == "ECONOMICAISTRATEGY_STARTED_PIETY")
					bStrategyShouldBeActive = EconomicAIHelpers::IsTestStrategy_StartedPiety(m_pPlayer);

				// Never found it?  Assume it is scenario-specific and should be on unless disabled by Lua hook
				else
				{
					bStrategyShouldBeActive = true;
				}

				// Check Lua hook
				ICvEngineScriptSystem1* pkScriptSystem = gDLL->GetScriptSystem();
				if(pkScriptSystem && bStrategyShouldBeActive)
				{
					CvLuaArgsHandle args;
					args->Push(iStrategiesLoop);
					args->Push(m_pPlayer->GetID());

					// Attempt to execute the game events.
					// Will return false if there are no registered listeners.
					bool bResult = false;
					if(LuaSupport::CallTestAll(pkScriptSystem, "EconomicStrategyCanActivate", args.get(), bResult))
					{
						// Check the result.
						if(!bResult)
						{
							bStrategyShouldBeActive = false;
						}
					}
				}
			}

			CvString shortName = strStrategyName.substr(19);
			if (IsUsingStrategy(eStrategy))
				LogEconomyMessage(CvString::format("%s active, check for %s, result is %s", shortName.c_str(), bTestStrategyEnd ? "end":"nothing", bStrategyShouldBeActive ? "true":"false" ));
			else
				LogEconomyMessage(CvString::format("%s inactive, check for %s, result is %s", shortName.c_str(), bTestStrategyStart ? "start":"nothing", bStrategyShouldBeActive ? "true":"false" ));

			// This variable keeps track of whether or not we should be doing something (i.e. Strategy is active now but should be turned off, OR Strategy is inactive and should be enabled)
			bool bAdoptOrEndStrategy = false;

			// Strategy should be on, and if it's not, turn it on
			if(bStrategyShouldBeActive)
			{
				if(bTestStrategyStart)
				{
					bAdoptOrEndStrategy = true;
				}
				else if(bTestStrategyEnd)
				{
					bAdoptOrEndStrategy = false;
				}
			}
			// Strategy should be off, and if it's not, turn it off
			else
			{
				if(bTestStrategyStart)
				{
					bAdoptOrEndStrategy = false;
				}
				else if(bTestStrategyEnd)
				{
					bAdoptOrEndStrategy = true;
				}
			}

			// Flavor propagation
			if(bAdoptOrEndStrategy)
			{
				int iFlavorLoop = 0;

				// We should adopt this Strategy
				if(bTestStrategyStart)
				{
					SetUsingStrategy(eStrategy, true);

					for(iFlavorLoop = 0; iFlavorLoop < GC.getNumFlavorTypes(); iFlavorLoop++)
					{
						m_aiTempFlavors[iFlavorLoop] = pStrategy->GetPlayerFlavorValue(iFlavorLoop);
					}

					GetPlayer()->GetFlavorManager()->ChangeActivePersonalityFlavors(m_aiTempFlavors, pStrategy->GetType(), true);

					for(iFlavorLoop = 0; iFlavorLoop < GC.getNumFlavorTypes(); iFlavorLoop++)
					{
						m_aiTempFlavors[iFlavorLoop] = pStrategy->GetCityFlavorValue(iFlavorLoop);
					}

					GetPlayer()->GetFlavorManager()->ChangeCityFlavors(m_aiTempFlavors, pStrategy->GetType(), true);
				}
				// End the Strategy
				else if(bTestStrategyEnd)
				{
					SetUsingStrategy(eStrategy, false);

					for(iFlavorLoop = 0; iFlavorLoop < GC.getNumFlavorTypes(); iFlavorLoop++)
					{
						m_aiTempFlavors[iFlavorLoop] = -pStrategy->GetPlayerFlavorValue(iFlavorLoop);
					}

					GetPlayer()->GetFlavorManager()->ChangeActivePersonalityFlavors(m_aiTempFlavors, pStrategy->GetType(), false);

					for(iFlavorLoop = 0; iFlavorLoop < GC.getNumFlavorTypes(); iFlavorLoop++)
					{
						m_aiTempFlavors[iFlavorLoop] = -pStrategy->GetCityFlavorValue(iFlavorLoop);
					}

					GetPlayer()->GetFlavorManager()->ChangeCityFlavors(m_aiTempFlavors, pStrategy->GetType(), false);
				}
			}
		}
	}

	if (!m_pPlayer->isHuman(ISHUMAN_AI_CITY_PRODUCTION))
	{
		// This needs to be called first
		m_pPlayer->DoUpdateCoreCitiesForSpaceshipProduction();

		DoHurry();
	}

	if (!m_pPlayer->isHuman(ISHUMAN_AI_CITY_MANAGEMENT))
	{
		DoPlotPurchases();
	}

	if (!m_pPlayer->isHuman(ISHUMAN_AI_ECONOMY))
	{
		DisbandExtraWorkers();
		DisbandExtraArchaeologists();
		DisbandLongObsoleteUnits();
		DisbandUselessSettlers();
		DisbandUselessDiplomats();
		DisbandExtraWorkboats();
		DisbandMiscUnits();
		DisbandUnitsToFreeSpaceshipResources();
		
		if (!m_pPlayer->isHuman(ISHUMAN_AI_TOURISM))
		{
			m_pPlayer->GetCulture()->DoSwapGreatWorks(GetFocusYield());
		}
	}
}

YieldTypes CvEconomicAI::GetFocusYield() const
{
	if (EconomicAIHelpers::IsTestStrategy_GS_Spaceship(m_pPlayer))
		return YIELD_SCIENCE;
	else if (EconomicAIHelpers::IsTestStrategy_DevelopingReligion(m_pPlayer))
		return YIELD_FAITH;
	else if (EconomicAIHelpers::IsTestStrategy_LosingMoney((EconomicAIStrategyTypes)GC.getInfoTypeForString("ECONOMICAISTRATEGY_LOSING_MONEY", true), m_pPlayer))
		return YIELD_GOLD;

	return YIELD_CULTURE;
}

/// Find the best city to create a Great Work in
CvCity* CvEconomicAI::GetBestGreatWorkCity(CvPlot *pStartPlot, GreatWorkType eGreatWork) const
{
	CvCity* pBestCity = NULL;
	int iBestDistance = MAX_INT;

	// Make sure there is an undamaged city with a Great Work slot
	GreatWorkSlotType eGreatWorkSlot = CultureHelpers::GetGreatWorkSlot(eGreatWork);
	if (m_pPlayer->GetCulture()->HasAvailableGreatWorkSlot(eGreatWorkSlot))
	{
		int iLoop = 0;
		for(CvCity* pLoopCity = m_pPlayer->firstCity(&iLoop); pLoopCity != NULL; pLoopCity = m_pPlayer->nextCity(&iLoop))
		{
			if (pLoopCity->getDamage() <= (pLoopCity->GetMaxHitPoints() / 2) && m_pPlayer->GetPlotDanger(pLoopCity)==0 )
			{
				int iDistance = plotDistance(pStartPlot->getX(), pStartPlot->getY(), pLoopCity->getX(), pLoopCity->getY());
				if(iDistance < iBestDistance)
				{
					iBestDistance = iDistance;
					pBestCity = pLoopCity;
				}
			}
		}
	}

	return pBestCity;
}

void AppendToLog(CvString& strHeader, CvString& strLog, const CvString& strHeaderValue, const CvString& strValue)
{
	strHeader += strHeaderValue;
	strHeader += ",";
	strLog += strValue;
	strLog += ",";
}

void AppendToLog(CvString& strHeader, CvString& strLog, const CvString& strHeaderValue, int iValue)
{
	strHeader += strHeaderValue;
	strHeader += ",";
	CvString str;
	str.Format("%d,", iValue);
	strLog += str;
}

void AppendToLog(CvString& strHeader, CvString& strLog, const CvString& strHeaderValue, float fValue)
{
	strHeader += strHeaderValue;
	strHeader += ",";
	CvString str;
	str.Format("%.2f,", fValue);
	strLog += str;
}

const CvExplorationPlotSet& CvEconomicAI::GetExplorationPlots(ExplorationDomainTypes ePlotType)
{
	switch (ePlotType)
	{
		case EXPLORATION_LAND:
			return m_vPlotsToExploreLand;
		case EXPLORATION_COAST:
			return m_vPlotsToExploreCoast;
		case EXPLORATION_OCEAN:
			return m_vPlotsToExploreOcean;
		default:
			ASSERT(false);
			return m_vPlotsToExploreLand;
	}
}

// Reports whether the unit includes this domain in its exploration set.
bool EconomicAIHelpers::CanExploreDomain(const CvUnit* pUnit, ExplorationDomainTypes ePlotType)
{
	switch (ePlotType)
	{
	case EXPLORATION_LAND:
		return pUnit->getDomainType() == DOMAIN_LAND;
	case EXPLORATION_COAST:
		return pUnit->getDomainType() != DOMAIN_LAND || pUnit->IsHasEmbarkAbility();
	case EXPLORATION_OCEAN:
		return pUnit->CanStayInOcean();
	default:
		return false;
	}
}

// Combines eligible domains with land-first insertion precedence.
const CvExplorationPlotSet CvEconomicAI::GetExplorationPlots(const CvUnit* pUnit)
{
	CvExplorationPlotSet ret;

	if (EconomicAIHelpers::CanExploreDomain(pUnit, EXPLORATION_LAND))
		ret.append(m_vPlotsToExploreLand);

	if (EconomicAIHelpers::CanExploreDomain(pUnit, EXPLORATION_COAST))
		ret.append(m_vPlotsToExploreCoast);

	if (EconomicAIHelpers::CanExploreDomain(pUnit, EXPLORATION_OCEAN))
	{
		ret.append(m_vPlotsToExploreOcean);
	}

	return ret;
}

// Checks the same eligible domains without allocating merged map entries.
bool CvEconomicAI::HasExplorationPlots(const CvUnit* pUnit)
{
	return (EconomicAIHelpers::CanExploreDomain(pUnit, EXPLORATION_LAND) && !m_vPlotsToExploreLand.empty()) ||
		(EconomicAIHelpers::CanExploreDomain(pUnit, EXPLORATION_COAST) && !m_vPlotsToExploreCoast.empty()) ||
		(EconomicAIHelpers::CanExploreDomain(pUnit, EXPLORATION_OCEAN) && !m_vPlotsToExploreOcean.empty());
}

void CvEconomicAI::SetExplorersNeeded(int iValue)
{
	if(iValue != m_iExplorersNeeded)
	{
		m_iExplorersNeeded = iValue;
	}
}

int CvEconomicAI::GetExplorersNeeded() const
{
	return m_iExplorersNeeded;
}

void CvEconomicAI::SetNavalExplorersNeeded(int iValue)
{
	if(iValue != m_iNavalExplorersNeeded)
	{
		m_iNavalExplorersNeeded = iValue;
	}
}

int CvEconomicAI::GetNavalExplorersNeeded() const
{
	return m_iNavalExplorersNeeded;
}

int CvEconomicAI::GetSoftSupplyCap() const
{
	int iHardSupplyCap = m_pPlayer->GetNumUnitsSupplied() + m_pPlayer->getNumUnitsSupplyFree();

	CvTreasury* pTreasury = m_pPlayer->GetTreasury();

	bool bWar = m_pPlayer->IsAtWar();
	if (!m_pPlayer->isHuman(ISHUMAN_AI_DIPLOMACY))
	{
		bWar = false;
		CvDiplomacyAI& kDiplomacyAI = *m_pPlayer->GetDiplomacyAI();
		for (int iI = 0; iI < MAX_MAJOR_CIVS; iI++)
		{
			PlayerTypes eOtherPlayer = (PlayerTypes)iI;
			
			if (eOtherPlayer == m_pPlayer->GetID())
				continue;

			if (!kDiplomacyAI.IsHasMet(eOtherPlayer))
				continue;

			if (kDiplomacyAI.GetCivApproach((PlayerTypes)iI) == CIV_APPROACH_WAR)
			{
				bWar = true;
				break;
			}
			else if (m_pPlayer->IsAtWarWith(eOtherPlayer) && !kDiplomacyAI.IsPhonyWar(eOtherPlayer))
			{
				bWar = true;
				break;
			}
		}
	}

	int iMinDesiredGPT = 1;
	if (!bWar)
	{
		EraTypes eEra = m_pPlayer->GetCurrentEra();
		if (eEra == GD_INT_GET(ANCIENT_ERA))
			iMinDesiredGPT = 2;
		else if (eEra <= GD_INT_GET(MEDIEVAL_ERA))
			iMinDesiredGPT = 5;
		else
			iMinDesiredGPT = 10;
	}
	else if (m_pPlayer->GetDiplomacyAI()->GetStateAllWars() == STATE_ALL_WARS_LOSING)
	{
		iMinDesiredGPT = -5;
		iHardSupplyCap += 3;
	}

	int iCurrentRevenue = pTreasury->CalculateGrossGold();
	int iCurrentNonUnitCosts = 0;
	iCurrentNonUnitCosts += pTreasury->GetBuildingGoldMaintenance();
	iCurrentNonUnitCosts += pTreasury->GetImprovementGoldMaintenance();
	iCurrentNonUnitCosts += pTreasury->GetVassalGoldMaintenance();
	iCurrentNonUnitCosts += pTreasury->GetExpensePerTurnFromVassalTaxes();
	iCurrentNonUnitCosts += MOD_BALANCE_CORE_JFD ? pTreasury->GetContractGoldMaintenance() : 0;
	iCurrentNonUnitCosts += m_pPlayer->GetYieldPerTurnFromEspionageEvents(YIELD_GOLD, false);

	int iMinUnits = m_pPlayer->getNumCities() * 2;

	const CvHandicapInfo& playerHandicap = m_pPlayer->getHandicapInfo();

	int iMaintenanceFreeUnits = playerHandicap.getMaintenanceFreeUnits() + m_pPlayer->GetNumMaintenanceFreeUnits() + m_pPlayer->getBaseFreeUnits();
	iMaintenanceFreeUnits += m_pPlayer->isHuman(ISHUMAN_HANDICAP) ? 0 : GC.getGame().getHandicapInfo().getAIMaintenanceFreeUnits();

	int iOtherUnits = 0;

	int iLoop = 0;
	for (const CvUnit* pLoopUnit = m_pPlayer->firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = m_pPlayer->nextUnit(&iLoop))
	{
		// We generally want to build as many air units as possible, compensate with less land and naval units
		if (!pLoopUnit->IsCombatUnit() || pLoopUnit->getDomainType() == DOMAIN_AIR)
			iOtherUnits++;

		// This unit needs supply but either isn't a land/naval unit or is not a combat unit
		if (pLoopUnit->getUnitInfo().IsMilitarySupport() && !pLoopUnit->isNoSupply() && (!pLoopUnit->IsCombatUnit() || (pLoopUnit->getDomainType() != DOMAIN_LAND && pLoopUnit->getDomainType() != DOMAIN_SEA)))
			iHardSupplyCap--;
	}

	int iSoftSupplyCap = min(iMinUnits, iHardSupplyCap);

	// We want at least iMinUnits units (including maintenance free units)
	// We want at most iHardSupplyCap total units
	// iTotalUnits includes all land and naval military units
	for (int iTotalUnits = iMinUnits; iTotalUnits <= iHardSupplyCap; iTotalUnits++)
	{
		int iUnitCost = 0;

		// If someone feels like doing the calculus to compute this without calling this function n times,
		// you can feel free to remove this loop and just compute the desired number of units based on all
		// the factors that go into the unit maintenance calculation.
		if (iTotalUnits + iOtherUnits > iMaintenanceFreeUnits)
			iUnitCost = pTreasury->CalculateUnitCost(iTotalUnits + iOtherUnits - iMaintenanceFreeUnits);

		if (iCurrentRevenue - (iUnitCost + iCurrentNonUnitCosts) >= iMinDesiredGPT)
			iSoftSupplyCap = iTotalUnits;
		else
			break;
	}

	return iSoftSupplyCap;
}

bool EconomicAIHelpers::IsPotentialLandExplorer(CvUnitEntry& kUnitInfo)
{
	// Only land or hovering units
	if (kUnitInfo.GetDomainType() != DOMAIN_LAND && kUnitInfo.GetDomainType() != DOMAIN_HOVER)
		return false;

	// Only combat units
	if (kUnitInfo.GetCombat() == 0)
		return false;

	// No archers
	if (kUnitInfo.GetRangedCombat() > 0 && kUnitInfo.GetMoves() <= 2)
		return false;

	return true;
}

//	---------------------------------------------------------------------------
bool EconomicAIHelpers::IsPotentialNavalExplorer(UnitAITypes eType)
{
	return eType == UNITAI_ATTACK_SEA ||
		eType == UNITAI_RESERVE_SEA ||
		eType == UNITAI_ASSAULT_SEA ||
		(MOD_AI_UNIT_PRODUCTION && eType == UNITAI_SUBMARINE);
}

bool EconomicAIHelpers::IsHighValueExploreTarget(const CvPlot* pPlot, const CvPlayer* pPlayer, const CvUnit* pUnit)
{
	if (pUnit->CanClaimGoody() && pPlot->isRevealedGoody(pPlayer->getTeam()) && !pPlot->isVisibleEnemyUnit(pPlayer->GetID()))
		return true;
	else if (pPlot->getRevealedImprovementType(pPlayer->getTeam()) == GD_INT_GET(BARBARIAN_CAMP_IMPROVEMENT) && pPlot->isVisible(pPlayer->getTeam()) && pPlot->getNumDefenders(BARBARIAN_PLAYER) == 0)
		return true;

	return false;
}

bool EconomicAIHelpers::ShouldExplorerAvoid(const CvPlot* pPlot, const CvPlayer* pPlayer)
{
	CvPlot** aPlotsToCheck = GC.getMap().getNeighborsUnchecked(pPlot);
	for (int iCount = 0; iCount < NUM_DIRECTION_TYPES; iCount++)
	{
		const CvPlot* pLoopPlot = aPlotsToCheck[iCount];

		if (pLoopPlot != NULL)
		{
			//if there's an adjacent barbarian camp, assume danger
			if (pLoopPlot->getRevealedImprovementType(pPlayer->getTeam()) == GD_INT_GET(BARBARIAN_CAMP_IMPROVEMENT) && !pPlot->isVisible(pPlayer->getTeam()))
				return true;
		}
	}

	return false;
}

int GetPlotExploreMultiplier(const CvPlot* pPlot)
{
	if (!pPlot->isWater())
		return /*50*/ GD_INT_GET(LAND_EXPLORE_TILE_VALUE);

	if (pPlot->getFeatureType() == FEATURE_ICE)
		return 0;

	if (pPlot->isShallowWater())
		return /*20*/ GD_INT_GET(COAST_EXPLORE_TILE_VALUE);

	return /*10*/ GD_INT_GET(OCEAN_EXPLORE_TILE_VALUE);
}

int EconomicAIHelpers::GetExtraExploreValue(const CvPlot* pPlot, int iRange, TeamTypes eTeam)
{
	if (iRange < 2)
		return 0;
	else if (iRange > 3)
		iRange = 3;

	int iRet = 0;

	for (int iI = RING1_PLOTS; iI < RING_PLOTS[iRange]; iI++)
	{
		CvPlot* pNearbyPlot = iterateRingPlots(pPlot, iI);

		if (!pNearbyPlot)
			continue;

		if (pNearbyPlot->isRevealed(eTeam))
			continue;

		if (pNearbyPlot->isAdjacentRevealed(eTeam))
			continue;

		if (pPlot->CanMaybeSeePlot(pNearbyPlot, eTeam))
		{
			// Calculate this plot's value based on what we know about plots near it
			int iAverageNeighborValue = 0;
			int iDivisor = 0;
			for (int iJ = 0; iJ < RING0_PLOTS; iJ++)
			{
				CvPlot* pAdjacentPlot = iterateRingPlots(pNearbyPlot, iJ);

				if (!pAdjacentPlot)
					continue;

				if (plotDistance(*pAdjacentPlot, *pNearbyPlot) == 1)
					continue;

				if (pAdjacentPlot->isAdjacentRevealed(eTeam))
				{
					iAverageNeighborValue += GetPlotExploreMultiplier(pAdjacentPlot);
					iDivisor++;
				}
			}

			if (iDivisor != 0)
				iRet += iAverageNeighborValue / iDivisor;
			else
				iRet += /*25*/ GD_INT_GET(UNKNOWN_EXPLORE_TILE_VALUE);
		}
	}

	return iRet;
}

/// Request that the AI set aside this much money
void CvEconomicAI::StartSaveForPurchase(PurchaseType ePurchase, int iAmount, int iPriority)
{
	int iIndex = (int)ePurchase;
	CvPurchaseRequest request;
	request.m_eType = ePurchase;
	request.m_iAmount = iAmount;
	request.m_iPriority = iPriority;
	m_RequestedSavings[iIndex] = request;
}

/// Have we put in a request for this type of purchase?
bool CvEconomicAI::IsSavingForThisPurchase(PurchaseType ePurchase)
{
	return (m_RequestedSavings[(int)ePurchase].m_iAmount > 0);
}

/// Cancel savings request
void CvEconomicAI::CancelSaveForPurchase(PurchaseType ePurchase)
{
	int iIndex = (int)ePurchase;
	CvPurchaseRequest request;
	request.m_eType = ePurchase;
	request.m_iAmount = 0;
	request.m_iPriority = 0;
	m_RequestedSavings[iIndex] = request;
}

/// Returns true if have enough saved up for this purchase. May return false if have enough but higher priority requests have dibs on the gold.
//  (Priority of -1 (default parameter) means use existing priority
bool CvEconomicAI::CanWithdrawMoneyForPurchase(PurchaseType ePurchase, int iAmount, int iPriority)
{
	int iBalance = m_pPlayer->GetTreasury()->GetGold();

	// Update this item's priority
	if(iPriority != -1)
	{
		int iIndex = (int)ePurchase;
		m_RequestedSavings[iIndex].m_iPriority = iPriority;
	}

	// Copy into temp array and sort by priority
	vector<CvPurchaseRequest> m_TempRequestedSavings = m_RequestedSavings;
	std::stable_sort(m_TempRequestedSavings.begin(), m_TempRequestedSavings.end());

	for(int iI = 0; iI < (int)m_TempRequestedSavings.size(); iI++)
	{
		CvPurchaseRequest request = m_TempRequestedSavings[iI];

		// Is this higher priority than the request we care about?
		if(request.m_eType != ePurchase)
		{
			iBalance -= request.m_iAmount;

			// No money left?
			if(iBalance <= 0)
			{
				return false;
			}
		}

		// Is this the one, if so, check balance remaining
		else
		{
			return (iBalance >=iAmount);
		}
	}

	UNREACHABLE();
	return false;  // Should never reach here
}

/// Returns amount of gold economic AI is willing to release for this type of purchase. May not be full gold balance if higher priority requests are in. Does not actually spend the gold.
int CvEconomicAI::AmountAvailableForPurchase(PurchaseType ePurchase)
{
	int iBalance = m_pPlayer->GetTreasury()->GetGold();

	// Copy into temp array and sort by priority
	vector<CvPurchaseRequest> m_TempRequestedSavings = m_RequestedSavings;
	std::stable_sort(m_TempRequestedSavings.begin(), m_TempRequestedSavings.end());

	for(int iI = 0; iI < (int)m_TempRequestedSavings.size(); iI++)
	{
		CvPurchaseRequest request = m_TempRequestedSavings[iI];

		// Is this higher priority than the request we care about?
		if(request.m_eType != ePurchase)
		{
			iBalance -= request.m_iAmount;

			// No money left?
			if(iBalance <= 0)
			{
				return 0;
			}
		}

		// Is this the one, if so, check balance remaining
		else
		{
			return (iBalance);
		}
	}

	UNREACHABLE();
	return false;  // Should never reach here
}

int CvEconomicAI::GetPurchaseSaveAmount(PurchaseType ePurchase)
{
	return (m_RequestedSavings[(int)ePurchase].m_iAmount);
}

/// What is the ratio of workers we have to the number of cities we have?
double CvEconomicAI::GetWorkersToCitiesRatio()
{
	int iNumWorkers = m_pPlayer->GetNumUnitsWithUnitAI(UNITAI_WORKER, true); // includes workers currently being produced
	int iNumCities = m_pPlayer->getNumCities();
	double fCurrentRatio = iNumWorkers / (double)iNumCities;

	return fCurrentRatio;
}

/// What is the ratio of our improved plots to all the plots we are able to improve?
double CvEconomicAI::GetImprovedToImprovablePlotsRatio()
{
	int iNumValidPlots = 0;
	int iNumImprovedPlots = 0;
	const PlotIndexContainer& aiPlots = m_pPlayer->GetPlots();
	// go through all the plots the player has under their control
	for (PlotIndexContainer::const_iterator it = aiPlots.begin(); it != aiPlots.end(); ++it)
	{
		CvPlot* pPlot = GC.getMap().plotByIndex(*it);
		if (!pPlot)
		{
			continue;
		}
		if(pPlot->isWater() || !pPlot->isValidMovePlot(GetPlayer()->GetID()) || pPlot->isCity())
		{
			continue;
		}

		iNumValidPlots++;

		if(pPlot->getImprovementType() != NO_IMPROVEMENT && !pPlot->IsImprovementPillaged())
		{
			iNumImprovedPlots++;
		}
	}
	// Avoid potential division by 0
	if(iNumValidPlots <= 0)
	{
		return 1.0;
	}
	double fCurrentRatio = iNumImprovedPlots / (double)iNumValidPlots;

	return fCurrentRatio;
}


/// Make a master log so that we can evaluate and compare changes to the economic AI
void CvEconomicAI::LogMonitor(void)
{
	if(!(GC.getLogging() && GC.getAILogging()))
	{
		return;
	}

	// don't log minor civs for now
	if(m_pPlayer->isMinorCiv())
	{
		return;
	}

	static bool bFirstRun = true;
	bool bBuildHeader = false;
	CvString strHeader;
	if(bFirstRun)
	{
		bFirstRun = false;
		bBuildHeader = true;
	}

	CvString strLog;

	// Find the name of this civ and city
	CvString strPlayerName;
	strPlayerName = m_pPlayer->getCivilizationShortDescription();
	CvString strLogName;

	// Open the log file
	if(GC.getPlayerAndCityAILogSplit())
	{
		strLogName = "EconomicMonitorLog_" + strPlayerName + ".csv";
	}
	else
	{
		strLogName = "EconomicMonitorLog.csv";
	}

	FILogFile* pLog = NULL;
	pLog = LOGFILEMGR.GetLog(strLogName, FILogFile::kDontTimeStamp);

	CvString str;

	// civ name
	AppendToLog(strHeader, strLog, "Civ Name", strPlayerName);

	// turn
	AppendToLog(strHeader, strLog, "Turn", GC.getGame().getGameTurn());

	// # cities
	AppendToLog(strHeader, strLog, "# Cities", GetPlayer()->getNumCities());

	// total pop
	int iPop = 0;
	int iLoopCity = 0;
	CvCity* pLoopCity = NULL;
	for(pLoopCity = m_pPlayer->firstCity(&iLoopCity); pLoopCity != NULL; pLoopCity = GetPlayer()->nextCity(&iLoopCity))
	{
		iPop += pLoopCity->getPopulation();
	}
	AppendToLog(strHeader, strLog, "Pop", iPop);

	// total yields this turn
	for(uint ui = 0; ui < NUM_YIELD_TYPES; ui++)
	{
		switch(ui)
		{
		case YIELD_FOOD:
			AppendToLog(strHeader, strLog, "Food", m_pPlayer->calculateTotalYield((YieldTypes)ui));
			break;
		case YIELD_PRODUCTION:
			AppendToLog(strHeader, strLog, "Production", m_pPlayer->calculateTotalYield((YieldTypes)ui));
			break;
		case YIELD_GOLD:
			AppendToLog(strHeader, strLog, "City Gold", m_pPlayer->calculateTotalYield((YieldTypes)ui));
			break;
		case YIELD_SCIENCE:
			AppendToLog(strHeader, strLog, "Science", m_pPlayer->calculateTotalYield((YieldTypes)ui));
			break;
		case YIELD_CULTURE:
			AppendToLog(strHeader, strLog, "Culture", m_pPlayer->calculateTotalYield((YieldTypes)ui));
			break;
		case YIELD_FAITH:
			AppendToLog(strHeader, strLog, "Faith", m_pPlayer->calculateTotalYield((YieldTypes)ui));
			break;
		case YIELD_TOURISM:
			AppendToLog(strHeader, strLog, "Tourism", m_pPlayer->calculateTotalYield((YieldTypes)ui));
			break;
		case YIELD_GOLDEN_AGE_POINTS:
			AppendToLog(strHeader, strLog, "Golden Age", m_pPlayer->calculateTotalYield((YieldTypes)ui));
			break;
		}
	}

	// Num Techs
	AppendToLog(strHeader, strLog, "Num Techs", GET_TEAM(GetPlayer()->getTeam()).GetTeamTechs()->GetNumTechsKnown());

	// Culture
	AppendToLog(strHeader, strLog, "Policies", GetPlayer()->GetPlayerPolicies()->GetNumPoliciesOwned());
	AppendToLog(strHeader, strLog, "Culture (lifetime)", (float)(GetPlayer()->GetJONSCultureEverGeneratedTimes100() / 100));

	// Faith
	AppendToLog(strHeader, strLog, "Faith Stored", (float)GetPlayer()->GetFaithTimes100() / 100);

	// workers
	int iWorkerCount = 0;
	CvUnit* pLoopUnit = NULL;
	int iLoopUnit = 0;
	for(pLoopUnit = m_pPlayer->firstUnit(&iLoopUnit); pLoopUnit != NULL; pLoopUnit = m_pPlayer->nextUnit(&iLoopUnit))
	{
		if(pLoopUnit->AI_getUnitAIType() == UNITAI_WORKER)
		{
			iWorkerCount++;
		}
	}
	AppendToLog(strHeader, strLog, "# Workers", iWorkerCount);
	AppendToLog(strHeader, strLog, "Positive Happiness",  m_pPlayer->GetHappiness());
	AppendToLog(strHeader, strLog, "Negative Happiness", m_pPlayer->GetUnhappiness());
	AppendToLog(strHeader, strLog, "Net Happiness", m_pPlayer->GetExcessHappiness());

	// worked tiles
	int iTiles = 0;
	int iWorkedTiles = 0;
	int iImprovedTiles = 0;
	const PlotIndexContainer& aiPlots = m_pPlayer->GetPlots();
	// go through all the plots the player has under their control
	for (PlotIndexContainer::const_iterator it = aiPlots.begin(); it != aiPlots.end(); ++it)
	{
		CvPlot* pPlot = GC.getMap().plotByIndex(*it);
		if (!pPlot)
		{
			continue;
		}

		iTiles++;

		// plot has city in it, don't count
		if(pPlot->getPlotCity())
		{
			continue;
		}

		if(pPlot->isBeingWorked())
		{
			iWorkedTiles++;
		}

		if(pPlot->getImprovementType() != NO_IMPROVEMENT)
		{
			iImprovedTiles++;
		}
	}

	AppendToLog(strHeader, strLog, "Tiles", iTiles);
	AppendToLog(strHeader, strLog, "Worked (non-city) tiles", iWorkedTiles);
	AppendToLog(strHeader, strLog, "Improved tiles", iImprovedTiles);

	AppendToLog(strHeader, strLog, "Trade units in use", m_pPlayer->GetTrade()->GetNumTradeUnits(true));
	AppendToLog(strHeader, strLog, "Trade Routes available", (int)m_pPlayer->GetTrade()->GetNumTradeRoutesPossible());

	CvTreasury *pTreasury = m_pPlayer->GetTreasury();

	int iInternationalTradeGPT = pTreasury->GetGoldFromCitiesTimes100(false) - pTreasury->GetGoldFromCitiesTimes100(true);
	AppendToLog(strHeader, strLog, "Gold From Cities", pTreasury->GetGoldFromCitiesTimes100(true) / 100);
	AppendToLog(strHeader, strLog, "Gold From Trade Routes", (iInternationalTradeGPT / 100));
	AppendToLog(strHeader, strLog, "Treasury", pTreasury->GetGold());
	AppendToLog(strHeader, strLog, "GPT - Connects", pTreasury->GetCityConnectionGold());
	AppendToLog(strHeader, strLog, "GPT - Diplo", pTreasury->GetGoldPerTurnFromDiplomacy());
	AppendToLog(strHeader, strLog, "GPT - Religion", pTreasury->GetGoldPerTurnFromReligion());
	AppendToLog(strHeader, strLog, "GPT - Traits", pTreasury->GetGoldPerTurnFromTraits());

	int iGoldFromCitiesMinusTR = pTreasury->GetGoldFromCitiesTimes100(true) / 100;
	int iGPTFromDiplomacy = pTreasury->GetGoldPerTurnFromDiplomacy();
	int iGoldFromCityConnect = pTreasury->GetCityConnectionGoldTimes100() / 100;
	int iGPTFromReligion = pTreasury->GetGoldPerTurnFromReligion();
	int iGPTFromTraits = pTreasury->GetGoldPerTurnFromTraits();
	int iTradeRouteGold = (iInternationalTradeGPT / 100);
	int iTotalIncome = iGoldFromCitiesMinusTR + iGPTFromDiplomacy + iGoldFromCityConnect + iGPTFromReligion + iGPTFromTraits + iTradeRouteGold;
	AppendToLog(strHeader, strLog, "Total Income", iTotalIncome);

	// Gold breakdown
	int iExpenses = pTreasury->GetExpensePerTurnUnitMaintenance() + pTreasury->GetBuildingGoldMaintenance() + pTreasury->GetImprovementGoldMaintenance();
	AppendToLog(strHeader, strLog, "Unit Maint", pTreasury->GetExpensePerTurnUnitMaintenance());
	AppendToLog(strHeader, strLog, "Build Maint", pTreasury->GetBuildingGoldMaintenance());
	AppendToLog(strHeader, strLog, "Improve Maint", pTreasury->GetImprovementGoldMaintenance());
	AppendToLog(strHeader, strLog, "Total Expenses", iExpenses);
	AppendToLog(strHeader, strLog, "Net GPT", iTotalIncome - iExpenses);

	if(bBuildHeader)
	{
		pLog->Msg(strHeader);
	}
	pLog->Msg(strLog);
}

void CvEconomicAI::LogCityMonitor()
{
	if(!(GC.getLogging() && GC.getAILogging()))
	{
		return;
	}

	// don't log minor civs for now
	if(m_pPlayer->isMinorCiv())
	{
		return;
	}

	static bool bFirstRun = true;
	bool bBuildHeader = false;
	if(bFirstRun)
	{
		bFirstRun = false;
		bBuildHeader = true;
	}

	// Find the name of this civ and city
	CvString strPlayerName = m_pPlayer->getCivilizationShortDescription();
	CvString strLogName = "EconomicCityMonitorLog.csv";

	// Open the log file
	if(GC.getPlayerAndCityAILogSplit())
		strLogName = "EconomicCityMonitorLog_" + strPlayerName + ".csv";

	FILogFile* pLog = LOGFILEMGR.GetLog(strLogName, FILogFile::kDontTimeStamp);

	// per city
	int iLoopCity = 0;
	for(CvCity* pLoopCity = m_pPlayer->firstCity(&iLoopCity); pLoopCity != NULL; pLoopCity = GetPlayer()->nextCity(&iLoopCity))
	{
		vector<float> afCityYields(NUM_YIELD_TYPES, 0);
		vector<int> aiSpecialistsYields(NUM_YIELD_TYPES, 0);

		CvString strHeader = "";
		CvString strLog = "";

		// civ name
		AppendToLog(strHeader, strLog, "Civ Name", strPlayerName);

		// turn
		AppendToLog(strHeader, strLog, "Turn", GC.getGame().getGameTurn());

		// city name
		CvString str = pLoopCity->getName();
		AppendToLog(strHeader, strLog, "City Name", str);

		//	pop
		AppendToLog(strHeader, strLog, "Population", pLoopCity->getPopulation());

		//	total yields
		for(uint ui = 0; ui < NUM_YIELD_TYPES; ui++)
		{
			afCityYields[ui] = (float)pLoopCity->getYieldRateTimes100((YieldTypes)ui) / 100;
			switch(ui)
			{
			case YIELD_FOOD:
				AppendToLog(strHeader, strLog, "food", afCityYields[ui]);
				break;
			case YIELD_PRODUCTION:
				AppendToLog(strHeader, strLog, "production", afCityYields[ui]);
				break;
			case YIELD_SCIENCE:
				AppendToLog(strHeader, strLog, "science", afCityYields[ui]);
				break;
			case YIELD_GOLD:
				AppendToLog(strHeader, strLog, "city gold", afCityYields[ui]);
				break;
			case YIELD_CULTURE:
				AppendToLog(strHeader, strLog, "culture", afCityYields[ui]);
				break;
			case YIELD_FAITH:
				AppendToLog(strHeader, strLog, "faith", afCityYields[ui]);
				break;
			case YIELD_TOURISM:
				AppendToLog(strHeader, strLog, "tourism", afCityYields[ui]);
				break;
			case YIELD_GOLDEN_AGE_POINTS:
				AppendToLog(strHeader, strLog, "goldenage", afCityYields[ui]);
				break;
			}
		}

		//	yields / pop
		for(uint ui = 0; ui < NUM_YIELD_TYPES; ui++)
		{
			float fRatio = 0.0f;
			if(pLoopCity->getPopulation() > 0)
			{
				fRatio = afCityYields[ui] / pLoopCity->getPopulation();
			}

			switch(ui)
			{
			case YIELD_FOOD:
				AppendToLog(strHeader, strLog, "food / pop", fRatio);
				break;
			case YIELD_PRODUCTION:
				AppendToLog(strHeader, strLog, "production / pop", fRatio);
				break;
			case YIELD_SCIENCE:
				AppendToLog(strHeader, strLog, "science / pop", fRatio);
				break;
			case YIELD_GOLD:
				AppendToLog(strHeader, strLog, "gold / pop", fRatio);
				break;
			case YIELD_CULTURE:
				AppendToLog(strHeader, strLog, "culture / pop", fRatio);
				break;
			case YIELD_FAITH:
				AppendToLog(strHeader, strLog, "faith / pop", fRatio);
				break;
			case YIELD_TOURISM:
				AppendToLog(strHeader, strLog, "tourism / pop", fRatio);
				break;
			case YIELD_GOLDEN_AGE_POINTS:
				AppendToLog(strHeader, strLog, "goldenage / pop", fRatio);
				break;
			}
		}

		//	yields from specialists
		for(uint ui = 0; ui < NUM_YIELD_TYPES; ui++)
		{
			aiSpecialistsYields[ui] = pLoopCity->getExtraSpecialistYield((YieldTypes)ui);
			switch(ui)
			{
			case YIELD_FOOD:
				AppendToLog(strHeader, strLog, "food specialist", aiSpecialistsYields[ui]);
				break;
			case YIELD_PRODUCTION:
				AppendToLog(strHeader, strLog, "production specialist", aiSpecialistsYields[ui]);
				break;
			case YIELD_SCIENCE:
				AppendToLog(strHeader, strLog, "science specialist", aiSpecialistsYields[ui]);
				break;
			case YIELD_GOLD:
				AppendToLog(strHeader, strLog, "gold specialist", aiSpecialistsYields[ui]);
				break;
			case YIELD_CULTURE:
				AppendToLog(strHeader, strLog, "culture specialist", aiSpecialistsYields[ui]);
				break;
			case YIELD_FAITH:
				AppendToLog(strHeader, strLog, "faith specialist", aiSpecialistsYields[ui]);
				break;
			case YIELD_TOURISM:
				AppendToLog(strHeader, strLog, "tourism specialist", aiSpecialistsYields[ui]);
				break;
			case YIELD_GOLDEN_AGE_POINTS:
				AppendToLog(strHeader, strLog, "goldenage specialist", aiSpecialistsYields[ui]);
				break;
			}
		}

		// ratio from specialists
		for(uint ui = 0; ui < NUM_YIELD_TYPES; ui++)
		{
			float fRatio = 0.0f;
			if(afCityYields[ui] > 0)
			{
				fRatio = aiSpecialistsYields[ui] / afCityYields[ui];
			}
			switch(ui)
			{
			case YIELD_FOOD:
				AppendToLog(strHeader, strLog, "food specialist / food", fRatio);
				break;
			case YIELD_PRODUCTION:
				AppendToLog(strHeader, strLog, "production specialist / production", fRatio);
				break;
			case YIELD_SCIENCE:
				AppendToLog(strHeader, strLog, "science specialist / science", fRatio);
				break;
			case YIELD_GOLD:
				AppendToLog(strHeader, strLog, "gold specialist / gold", fRatio);
				break;
			case YIELD_CULTURE:
				AppendToLog(strHeader, strLog, "culture specialist / culture", fRatio);
				break;
			case YIELD_FAITH:
				AppendToLog(strHeader, strLog, "faith specialist / faith", fRatio);
				break;
			case YIELD_TOURISM:
				AppendToLog(strHeader, strLog, "tourism specialist / tourism", fRatio);
				break;
			case YIELD_GOLDEN_AGE_POINTS:
				AppendToLog(strHeader, strLog, "goldenage specialist / tourism", fRatio);
				break;
			}
		}

		//	% of worked tiles that are improved
		// worked tiles
		int iTiles = 0;
		int iWorkedTiles = 0;
		int iImprovedTiles = 0;
		const PlotIndexContainer& aiPlots = m_pPlayer->GetPlots();
		// go through all the plots the player has under their control
		for (PlotIndexContainer::const_iterator it = aiPlots.begin(); it != aiPlots.end(); ++it)
		{
			CvPlot* pPlot = GC.getMap().plotByIndex(*it);
			if (!pPlot)
			{
				continue;
			}

			// plot has city in it, don't count
			if(pPlot->getPlotCity())
			{
				continue;
			}

			if(!pLoopCity->GetCityCitizens()->IsCanWork(pPlot))
			{
				continue;
			}

			iTiles++;

			if(pPlot->getEffectiveOwningCity() == pLoopCity)
			{
				iWorkedTiles++;
			}

			if(pPlot->getImprovementType() != NO_IMPROVEMENT)
			{
				iImprovedTiles++;
			}
		}

		AppendToLog(strHeader, strLog, "Tiles", iTiles);
		AppendToLog(strHeader, strLog, "Worked (non-city) tiles", iWorkedTiles);
		AppendToLog(strHeader, strLog, "Improved tiles", iImprovedTiles);

		// % of worked tiles that are improved
		// improved / worked tiles
		float fRatio = 0.0f;
		if(iWorkedTiles > 0)
		{
			fRatio = iImprovedTiles / (float)iWorkedTiles;
		}
		AppendToLog(strHeader, strLog, "improved / worked", fRatio);

		if(bBuildHeader)
		{
			bBuildHeader = false;
			pLog->Msg(strHeader);
		}
		pLog->Msg(strLog);
	}
}

//	--------------------------------------------------------------------------------
// Helpers backing the BuildingYields SQLite table (see RegisterBuildingYieldsTable).
//
// GetBuildingFlatYieldSplitTimes100 mirrors CvLuaCity::lGetBuildingYieldRateTimes100, but rather than
// returning a single total it separates the per-turn flat yield (x100) into two buckets:
//
//   BASE  - the building's own intrinsic flat yield and the self-scalers that belong to the building
//           itself: the raw YieldChange, per-population and per-empire-population, era scaling,
//           per-building, per-tile, per-religion, per-local-theme, monopoly, city-state friend/ally
//           and strategic-resource scalers, the passing-trade-route bonus, and the YieldPerX
//           terrain/feature/improvement families (which already aggregate this city's worked tiles).
//   BONUS - the extra flat yield layered on top of the base by EXTERNAL sources: the culture-building
//           trait bonus, tech-enhanced yields, accomplishment yields, every religion/belief yield
//           (majority-belief building-class yields, world-wonder yields, faith-building tourism, the
//           secondary pantheon and permanent pantheon), league and trait world-wonder yields, policy
//           building-class yields, player and trait building-class yields, the city-local
//           building-class yield, corporation-franchise yields and event building-class yields.
//
// Percentage-based modifiers (CvLuaCity::lGetBuildingYieldModifier) and instant/event yields are
// intentionally excluded here, because those are applied at the city level or tracked separately.
//
// All yields are computed in a single pass: the expensive per-domain loops (terrains, features,
// improvements, policies) and the by-value map copies are walked once for the whole building, with an
// inner yield loop accumulating into the caller's [NUM_YIELD_TYPES] arrays.
static void GetBuildingFlatYieldSplitTimes100(const CvCity* pCity, BuildingTypes eBuilding, int aiBaseTimes100[NUM_YIELD_TYPES], int aiBonusTimes100[NUM_YIELD_TYPES])
{
	for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
	{
		aiBaseTimes100[iYield] = 0;
		aiBonusTimes100[iYield] = 0;
	}

	const PlayerTypes ePlayer = pCity->getOwner();
	const CvPlayer& kPlayer = GET_PLAYER(ePlayer);
	const CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
	if (pkBuildingInfo == NULL)
		return;

	const BuildingClassTypes eBuildingClass = pkBuildingInfo->GetBuildingClassType();
	const CvBuildingClassInfo* pkBuildingClassInfo = GC.getBuildingClassInfo(eBuildingClass);
	const bool bWorldWonder = ::isWorldWonderClass(*pkBuildingClassInfo);

	// City/player scalars that are constant across yields, fetched once for the whole building.
	const int iPopulation = pCity->getPopulation();
	const int iEmpirePopulation = kPlayer.getTotalPopulation();
	const int iNumBuildings = pCity->GetCityBuildings()->GetNumBuildings();
	const int iNumPlots = static_cast<int>(pCity->GetPlotList().size());
	const bool bPassingTradeRoute = pCity->plot()->IsTradeUnitRoute();
	const int iStrategicResourcesFromMinors = kPlayer.GetNumStrategicResourcesFromMinors();
	const int iEraScale = max(1, static_cast<int>(kPlayer.GetCurrentEra()));
	const int iNumCSFriends = kPlayer.GetNumCSFriends();
	const int iNumCSAllies = kPlayer.GetNumCSAllies();
	const int iNumGlobalMonopolies = kPlayer.GetNumGlobalMonopolies();
	const int iNumReligionsWithFollowers = pCity->GetCityReligions()->GetNumReligionsWithFollowers();
	const int iNumThemedBuildings = pCity->GetCityBuildings()->GetTotalNumThemedBuildings();

	// Religion / belief context, resolved once for the whole building.
	const ReligionTypes eMajority = pCity->GetCityReligions()->GetReligiousMajority();
	const BeliefTypes eSecondaryPantheon = pCity->GetCityReligions()->GetSecondaryReligionPantheonBelief();
	const CvReligion* pReligion = GC.getGame().GetGameReligions()->GetReligion(eMajority, ePlayer);
	const int iMajorityFollowers = pReligion ? pCity->GetCityReligions()->GetNumFollowers(eMajority) : 0;

	// Secondary pantheon belief (only if it is actually active in this city).
	const CvBeliefEntry* pkSecondaryPantheonBelief = NULL;
	if (pReligion && eSecondaryPantheon != NO_BELIEF)
	{
		const CvBeliefEntry* pkBeliefInfo = GC.getBeliefInfo(eSecondaryPantheon);
		const int iSecondaryFollowers = pCity->GetCityReligions()->GetNumFollowers(pCity->GetCityReligions()->GetReligionByAccumulatedPressure(1));
		if (iSecondaryFollowers >= pkBeliefInfo->GetMinFollowers())
			pkSecondaryPantheonBelief = pkBeliefInfo;
	}

	// Permanent pantheon belief, for civs that keep their pantheon belief forever (resolved once).
	const CvBeliefEntry* pkPermanentPantheonBelief = NULL;
	if (MOD_BALANCE_PERMANENT_PANTHEONS && GC.getGame().GetGameReligions()->HasCreatedPantheon(ePlayer))
	{
		const CvReligion* pPantheon = GC.getGame().GetGameReligions()->GetReligion(RELIGION_PANTHEON, ePlayer);
		const BeliefTypes ePantheonBelief = GC.getGame().GetGameReligions()->GetBeliefInPantheon(ePlayer);
		if (pPantheon && ePantheonBelief != NO_BELIEF && ePantheonBelief != eSecondaryPantheon)
		{
			// Check that our religion does not have our belief, to prevent double counting.
			if (!pReligion || !pReligion->m_Beliefs.IsPantheonBeliefInReligion(ePantheonBelief, eMajority, ePlayer))
				pkPermanentPantheonBelief = GC.getBeliefInfo(ePantheonBelief);
		}
	}

	// BONUS: tech-enhanced yields. The accessor returns a std::map by value, so copy it once and walk
	// every entry, accumulating directly into the per-yield array.
	if (!pkBuildingInfo->GetTechEnhancedYields().empty())
	{
		const map<int, map<int, int>> mTechEnhancedYields = pkBuildingInfo->GetTechEnhancedYields();
		for (map<int, map<int, int>>::const_iterator it = mTechEnhancedYields.begin(); it != mTechEnhancedYields.end(); ++it)
		{
			if (kPlayer.HasTech(static_cast<TechTypes>(it->first)))
			{
				for (map<int, int>::const_iterator it2 = it->second.begin(); it2 != it->second.end(); ++it2)
				{
					if (it2->first >= 0 && it2->first < NUM_YIELD_TYPES)
						aiBonusTimes100[it2->first] += it2->second * 100;
				}
			}
		}
	}

	// BONUS: accomplishment yields (copy the by-value map once, then walk it).
	if (!pkBuildingInfo->GetYieldChangesFromAccomplishments().empty())
	{
		const map<int, map<int, int>> mYieldsFromAccomplishments = pkBuildingInfo->GetYieldChangesFromAccomplishments();
		for (map<int, map<int, int>>::const_iterator it = mYieldsFromAccomplishments.begin(); it != mYieldsFromAccomplishments.end(); ++it)
		{
			const int iAccomplishment = kPlayer.GetNumTimesAccomplishmentCompleted(static_cast<AccomplishmentTypes>(it->first));
			if (iAccomplishment > 0)
			{
				for (map<int, int>::const_iterator it2 = it->second.begin(); it2 != it->second.end(); ++it2)
				{
					if (it2->first >= 0 && it2->first < NUM_YIELD_TYPES)
						aiBonusTimes100[it2->first] += it2->second * iAccomplishment * 100;
				}
			}
		}
	}

	// BONUS: policy building-class yields. Walk the policies once; for the active ones add their
	// per-yield contributions.
	for (int iPolicyLoop = 0; iPolicyLoop < GC.getNumPolicyInfos(); iPolicyLoop++)
	{
		const PolicyTypes ePolicy = static_cast<PolicyTypes>(iPolicyLoop);
		if (kPlayer.GetPlayerPolicies()->HasPolicy(ePolicy) && !kPlayer.GetPlayerPolicies()->IsPolicyBlocked(ePolicy))
		{
			CvPolicyEntry* pkPolicyInfo = GC.getPolicyInfo(ePolicy);
			for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
			{
				const YieldTypes eYield = static_cast<YieldTypes>(iYield);
				aiBonusTimes100[iYield] += pkPolicyInfo->GetBuildingClassYieldChanges(eBuildingClass, eYield) * 100;
				if (bWorldWonder)
					aiBonusTimes100[iYield] += pkPolicyInfo->GetYieldChangeWorldWonder(eYield) * 100;
			}
		}
	}

	// BASE: yields per worked terrain. The worked count is per terrain (constant across yields), so
	// compute it once and apply it to every yield.
	for (int i = 0; i < GC.getNumTerrainInfos(); i++)
	{
		const TerrainTypes eTerrain = static_cast<TerrainTypes>(i);
		int iTerrainCount = 0;
		switch (eTerrain)
		{
			case TERRAIN_SNOW:
				iTerrainCount = pCity->CountTerrain(TERRAIN_SNOW);
				break;
			case TERRAIN_MOUNTAIN:
				iTerrainCount = pCity->GetNearbyMountains();
				break;
			default:
				iTerrainCount = pCity->GetNumTerrainWorked(eTerrain);
				break;
		}
		if (iTerrainCount == 0)
			continue;
		for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
			aiBaseTimes100[iYield] += pkBuildingInfo->GetYieldPerXTerrain(i, static_cast<YieldTypes>(iYield)) * iTerrainCount;
	}

	// BASE: yields per worked feature (worked count per feature is constant across yields).
	for (int i = 0; i < GC.getNumFeatureInfos(); i++)
	{
		const int iFeatureCount = pCity->GetNumFeatureWorked(static_cast<FeatureTypes>(i));
		if (iFeatureCount == 0)
			continue;
		for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
			aiBaseTimes100[iYield] += pkBuildingInfo->GetYieldPerXFeature(i, static_cast<YieldTypes>(iYield)) * iFeatureCount;
	}

	// BASE: yields per local/global improvement count (counts per improvement are constant across yields).
	fraction afYieldFromImprovementCount[NUM_YIELD_TYPES];
	for (int i = 0; i < GC.getNumImprovementInfos(); i++)
	{
		const ImprovementTypes eImprovement = static_cast<ImprovementTypes>(i);
		const int iLocalCount = pCity->GetImprovementCount(eImprovement);
		const int iGlobalCount = kPlayer.getImprovementCount(eImprovement);
		if (iLocalCount == 0 && iGlobalCount == 0)
			continue;
		for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
		{
			const YieldTypes eYield = static_cast<YieldTypes>(iYield);
			afYieldFromImprovementCount[iYield] += pkBuildingInfo->GetYieldPerXImprovementLocal(eImprovement, eYield) * iLocalCount;
			afYieldFromImprovementCount[iYield] += pkBuildingInfo->GetYieldPerXImprovementGlobal(eImprovement, eYield) * iGlobalCount;
		}
	}
	for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
		aiBaseTimes100[iYield] += (afYieldFromImprovementCount[iYield] * 100).Truncate();

	// Per-yield scalar contributions (raw yield, culture trait, religion/belief, league/trait world
	// wonders, player/trait/city-local/corporation/event building-class yields and the self-scalers).
	for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
	{
		const YieldTypes eYield = static_cast<YieldTypes>(iYield);

		// BASE: the building's own flat yield from XML.
		const int iRawYield = pkBuildingInfo->GetYieldChange(eYield);
		aiBaseTimes100[iYield] += iRawYield * 100;

		// BONUS: culture-building trait bonus (only when the building itself produces culture).
		if (eYield == YIELD_CULTURE && iRawYield != 0)
			aiBonusTimes100[iYield] += kPlayer.GetPlayerTraits()->GetCultureBuildingYieldChange() * 100;

		// BONUS: religion / belief yields.
		if (pReligion)
		{
			if (eYield == YIELD_TOURISM && pkBuildingInfo->IsFaithPurchaseOnly())
				aiBonusTimes100[iYield] += pReligion->m_Beliefs.GetFaithBuildingTourism(ePlayer, pCity) * 100;

			aiBonusTimes100[iYield] += pReligion->m_Beliefs.GetBuildingClassYieldChange(eBuildingClass, eYield, iMajorityFollowers, ePlayer, pCity) * 100;

			if (bWorldWonder)
				aiBonusTimes100[iYield] += pReligion->m_Beliefs.GetYieldChangeWorldWonder(eYield, ePlayer, pCity) * 100;

			if (pkSecondaryPantheonBelief)
				aiBonusTimes100[iYield] += pkSecondaryPantheonBelief->GetBuildingClassYieldChange(eBuildingClass, eYield) * 100;
		}

		// BONUS: civs that keep their pantheon belief forever.
		if (pkPermanentPantheonBelief)
			aiBonusTimes100[iYield] += pkPermanentPantheonBelief->GetBuildingClassYieldChange(eBuildingClass, eYield) * 100;

		// BONUS: league and trait world-wonder yields.
		if (bWorldWonder)
		{
			aiBonusTimes100[iYield] += GC.getGame().GetGameLeagues()->GetWorldWonderYieldChange(ePlayer, eYield) * 100;
			aiBonusTimes100[iYield] += kPlayer.GetPlayerTraits()->GetYieldChangeWorldWonder(eYield) * 100;
		}

		// BONUS: player, trait, city-local, corporation and event building-class yields.
		aiBonusTimes100[iYield] += kPlayer.GetBuildingClassYieldChange(eBuildingClass, eYield) * 100;
		aiBonusTimes100[iYield] += kPlayer.GetPlayerTraits()->GetBuildingClassYieldChange(eBuildingClass, eYield) * 100;
		aiBonusTimes100[iYield] += pCity->getLocalBuildingClassYield(eBuildingClass, eYield) * 100;
		aiBonusTimes100[iYield] += pCity->GetBuildingYieldChangeFromCorporationFranchises(eBuildingClass, eYield) * 100;
		aiBonusTimes100[iYield] += pCity->GetEventBuildingClassCityYield(eBuildingClass, eYield) * 100;

		// BASE: building self-scalers (population, era, per-building/tile, monopoly, city-state, etc.).
		aiBaseTimes100[iYield] += pkBuildingInfo->GetYieldChangePerPop(eYield) * iPopulation;
		aiBaseTimes100[iYield] += pkBuildingInfo->GetYieldChangePerPopInEmpire(eYield) * iEmpirePopulation;
		aiBaseTimes100[iYield] += (pkBuildingInfo->GetYieldChangePerBuilding(eYield) * iNumBuildings * 100).Truncate();
		aiBaseTimes100[iYield] += (pkBuildingInfo->GetYieldChangePerTile(eYield) * iNumPlots * 100).Truncate();
		aiBaseTimes100[iYield] += bPassingTradeRoute ? pkBuildingInfo->GetYieldChangeFromPassingTR(eYield) * 100 : 0;
		aiBaseTimes100[iYield] += (pkBuildingInfo->GetYieldChangePerCityStateStrategicResource(eYield) * iStrategicResourcesFromMinors * 100).Truncate();
		aiBaseTimes100[iYield] += pkBuildingInfo->GetYieldChangeEraScalingTimes100(eYield) * iEraScale;
		aiBaseTimes100[iYield] += pkBuildingInfo->GetYieldPerFriendTimes100(eYield) * iNumCSFriends;
		aiBaseTimes100[iYield] += pkBuildingInfo->GetYieldPerAllyTimes100(eYield) * iNumCSAllies;
		aiBaseTimes100[iYield] += pkBuildingInfo->GetYieldChangePerMonopoly(eYield) * iNumGlobalMonopolies * 100;

		const int iYieldPerReligion = pkBuildingInfo->GetYieldChangePerReligion(eYield);
		if (iYieldPerReligion != 0)
			aiBaseTimes100[iYield] += iYieldPerReligion * iNumReligionsWithFollowers;

		const int iYieldPerLocalTheme = pkBuildingInfo->GetYieldChangesPerLocalTheme(eYield);
		if (iYieldPerLocalTheme > 0)
			aiBaseTimes100[iYield] += iYieldPerLocalTheme * iNumThemedBuildings * 100;
	}
}

static void GetBuildingWorkedPlotYieldTimes100(const CvCity* pCity, BuildingTypes eBuilding, int aiYieldTimes100[NUM_YIELD_TYPES])
{
	for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
		aiYieldTimes100[iYield] = 0;

	const CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
	if (pkBuildingInfo == NULL)
		return;

	const TeamTypes eTeam = pCity->getTeam();

	for (int targetPlotIdx = 0; targetPlotIdx < RING_PLOTS[pCity->getWorkPlotDistance()]; targetPlotIdx++)
	{
		CvPlot* pLoopPlot = iterateRingPlots(pCity->plot(), targetPlotIdx);
		if (!pLoopPlot)
			continue;

		// The city-center tile is always worked; for every other tile, only count those being worked.
		const bool bCityCenter = (pLoopPlot == pCity->plot());
		if (!bCityCenter && !pCity->GetCityCitizens()->IsWorkingPlot(pLoopPlot))
			continue;

		// Classify the plot once, then apply the building's per-plot yields to every yield.
		const ResourceTypes eResource = pLoopPlot->getResourceType(eTeam);
		bool bLuxuryResource = false;
		if (eResource != NO_RESOURCE)
		{
			const CvResourceInfo* pkResourceInfo = GC.getResourceInfo(eResource);
			bLuxuryResource = (pkResourceInfo && pkResourceInfo->getResourceUsage() == RESOURCEUSAGE_LUXURY);
		}

		const TerrainTypes eTerrain = pLoopPlot->getTerrainType();
		const FeatureTypes eFeature = pLoopPlot->getFeatureType();
		const ImprovementTypes eImprovement = pLoopPlot->getImprovementType();
		const bool bWater = pLoopPlot->isWater();
		const bool bLake = bWater && pLoopPlot->isLake();
		const bool bRiver = pLoopPlot->IsFeatureRiver();
		const bool bCityConnection = pLoopPlot->IsCityConnection();

		for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
		{
			const YieldTypes eYield = static_cast<YieldTypes>(iYield);
			int iYield100 = 0;

			// Resource yields (plus the generic luxury-resource yield bonus).
			if (eResource != NO_RESOURCE)
			{
				iYield100 += pkBuildingInfo->GetResourceYieldChange(eResource, eYield);
				if (bLuxuryResource)
					iYield100 += pkBuildingInfo->GetLuxuryYieldChanges(eYield);
			}

			// Terrain yields.
			if (eTerrain != NO_TERRAIN)
				iYield100 += pkBuildingInfo->GetTerrainYieldChange(eTerrain, eYield);

			// Feature yields.
			if (eFeature != NO_FEATURE)
				iYield100 += pkBuildingInfo->GetFeatureYieldChange(eFeature, eYield);

			// Improvement yields.
			if (eImprovement != NO_IMPROVEMENT)
				iYield100 += pkBuildingInfo->GetImprovementYieldChange(eImprovement, eYield);

			// Water (sea / lake) and the sea-resource bonus.
			if (bWater)
			{
				if (!bLake)
					iYield100 += pkBuildingInfo->GetSeaPlotYieldChange(eYield);
				else
					iYield100 += pkBuildingInfo->GetLakePlotYieldChange(eYield) + pkBuildingInfo->GetLakePlotYieldChangeGlobal(eYield);

				if (eResource != NO_RESOURCE)
					iYield100 += pkBuildingInfo->GetSeaResourceYieldChange(eYield);
			}

			// River plot yields.
			if (bRiver)
				iYield100 += pkBuildingInfo->GetRiverPlotYieldChange(eYield);

			// City-connection plot yields.
			if (bCityConnection)
				iYield100 += pkBuildingInfo->GetCityConnectionPlotYieldChange(eYield) + pkBuildingInfo->GetCityConnectionPlotYieldChangeGlobal(eYield);

			aiYieldTimes100[iYield] += iYield100;
		}
	}

	for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
		aiYieldTimes100[iYield] *= 100;
}


// Helpers backing the ReligionBeliefYields SQLite table (see RegisterReligionBeliefYieldsTable).
namespace
{

// Mechanic/source label for each accumulated row. Passive per-turn mechanics plus the
// religious-building special case. Instant/event yields are logged separately (CvPlayer).
enum BeliefYieldSource
{
	BYS_CITY_YIELD,
	BYS_PER_POP,
	BYS_FOLLOWER_LOCAL,
	BYS_CAPITAL,
	BYS_COASTAL,
	BYS_NEARBY_TERRAIN,
	BYS_TRADE_ROUTE,
	BYS_ANY_SPECIALIST,
	BYS_BUILDING_CLASS,
	BYS_WORLD_WONDER,
	BYS_PLOT_NATURE,
	BYS_PLOT_IMPROVEMENT,
	BYS_TERRAIN_PER_X,
	BYS_FEATURE_PER_X,
	BYS_SPECIALIST,
	BYS_GREAT_WORK,
	BYS_HOLY_CITY,
	BYS_KNOWN_PANTHEONS,
	BYS_PER_FOREIGN_CITY,
	BYS_PER_X_FOREIGN_FOLLOWERS,
	BYS_PER_X_CS_FOLLOWERS,
	BYS_PER_OTHER_RELIGION_FOLLOWER,
	BYS_PER_FOLLOWING_CITY,
	BYS_PER_LUX,
	BYS_PER_X_FOLLOWERS,
	BYS_PER_SCIENCE,
	BYS_PER_GPT,
	BYS_PER_ACTIVE_TR,
	BYS_GREAT_PERSON_POINTS,
	BYS_RELIGIOUS_BUILDING,
};

const char* GetBeliefYieldSourceName(int eSource)
{
	switch (eSource)
	{
	case BYS_CITY_YIELD:                 return "CityYield";
	case BYS_PER_POP:                    return "PerPop";
	case BYS_FOLLOWER_LOCAL:             return "FollowerLocal";
	case BYS_CAPITAL:                    return "Capital";
	case BYS_COASTAL:                    return "Coastal";
	case BYS_NEARBY_TERRAIN:             return "NearbyTerrain";
	case BYS_TRADE_ROUTE:                return "TradeRoute";
	case BYS_ANY_SPECIALIST:            return "AnySpecialist";
	case BYS_BUILDING_CLASS:             return "BuildingClass";
	case BYS_WORLD_WONDER:               return "WorldWonder";
	case BYS_PLOT_NATURE:                return "PlotNature";
	case BYS_PLOT_IMPROVEMENT:           return "PlotImprovement";
	case BYS_TERRAIN_PER_X:              return "TerrainPerX";
	case BYS_FEATURE_PER_X:              return "FeaturePerX";
	case BYS_SPECIALIST:                 return "Specialist";
	case BYS_GREAT_WORK:                 return "GreatWork";
	case BYS_HOLY_CITY:                  return "HolyCity";
	case BYS_KNOWN_PANTHEONS:            return "KnownPantheons";
	case BYS_PER_FOREIGN_CITY:           return "PerForeignCity";
	case BYS_PER_X_FOREIGN_FOLLOWERS:    return "PerXForeignFollowers";
	case BYS_PER_X_CS_FOLLOWERS:         return "PerXCityStateFollowers";
	case BYS_PER_OTHER_RELIGION_FOLLOWER:return "PerOtherReligionFollower";
	case BYS_PER_FOLLOWING_CITY:         return "PerFollowingCity";
	case BYS_PER_LUX:                    return "PerLux";
	case BYS_PER_X_FOLLOWERS:            return "PerXFollowers";
	case BYS_PER_SCIENCE:                return "PerScience";
	case BYS_PER_GPT:                    return "PerGPT";
	case BYS_PER_ACTIVE_TR:              return "PerActiveTR";
	case BYS_GREAT_PERSON_POINTS:        return "GreatPersonPoints";
	case BYS_RELIGIOUS_BUILDING:         return "ReligiousBuilding";
	default:                             return "";
	}
}

// Accumulation key: (belief, source, dimension). Dimension is a YieldTypes for normal rows, or a
// GreatPersonTypes for BYS_GREAT_PERSON_POINTS rows.
struct SBeliefYieldKey
{
	int iBelief;
	int iSource;
	int iDim;
	bool operator<(const SBeliefYieldKey& o) const
	{
		if (iBelief != o.iBelief) return iBelief < o.iBelief;
		if (iSource != o.iSource) return iSource < o.iSource;
		return iDim < o.iDim;
	}
};

typedef std::map<SBeliefYieldKey, int> BeliefYieldMap;

void AddBeliefYield(BeliefYieldMap& kMap, BeliefTypes eBelief, BeliefYieldSource eSource, int iDim, int iValueTimes100)
{
	if (iValueTimes100 == 0)
		return;
	SBeliefYieldKey kKey;
	kKey.iBelief = (int)eBelief;
	kKey.iSource = (int)eSource;
	kKey.iDim = iDim;
	kMap[kKey] += iValueTimes100;
}

const char* GetBeliefTypeLabel(const CvBeliefEntry* pkBelief)
{
	if (pkBelief->IsPantheonBelief())    return "Pantheon";
	if (pkBelief->IsFounderBelief())     return "Founder";
	if (pkBelief->IsFollowerBelief())    return "Follower";
	if (pkBelief->IsEnhancerBelief())    return "Enhancer";
	if (pkBelief->IsReformationBelief()) return "Reformation";
	return "";
}

// Mirrors the holy-city-owner check inside CvReligionBeliefs::IsBeliefValid: the player who controls
// the religion's holy city (or, for an unfounded pantheon, its creator) is eligible for founder
// benefits. This is exactly the IsReligionOwner flag.
bool PlayerOwnsReligion(ReligionTypes eReligion, PlayerTypes ePlayer)
{
	// Pass ePlayer (not NO_PLAYER): pantheons are per-player, so NO_PLAYER would not resolve to this
	// player's own pantheon and would wrongly report owner=false for their pantheon beliefs. For full
	// religions the religion is global, so the holy-city ownership check below is unaffected.
	const CvReligion* pReligion = GC.getGame().GetGameReligions()->GetReligion(eReligion, ePlayer);
	if (!pReligion)
		return false;
	CvPlot* pHolyCityPlot = GC.getMap().plot(pReligion->m_iHolyCityX, pReligion->m_iHolyCityY);
	if (pReligion->m_bPantheon && pHolyCityPlot == NULL)
		return pReligion->m_eFounder == ePlayer;
	return pHolyCityPlot != NULL && pHolyCityPlot->getOwner() == ePlayer;
}

// "Pure" religious building: unlocked by a belief and cheap enough to be a dedicated religious
// building rather than an ordinary building merely made faith-purchasable
bool IsBuildingPureReligious(const CvBuildingEntry* pkBuildingInfo)
{
	return pkBuildingInfo != NULL && pkBuildingInfo->IsUnlockedByBelief() && pkBuildingInfo->GetFaithCost() <= 250;
}

// Per-belief equivalent of CvPlot::calculateReligionNatureYield (terrain / plot-type / lake /
// (unimproved) feature / natural-wonder / resource). The RequiresXXX flags are passed in: for the
// majority religion they are the religion-wide flags the game applies to the summed value (applying
// them per belief with the same flags reproduces the per-belief contribution); for a pantheon belief
// they are that belief's own flags. Returns a raw (not x100) yield.
int GetBeliefPlotNatureYield(const CvPlot* pPlot, YieldTypes eYield, const CvBeliefEntry* pkBelief,
	ImprovementTypes eImprovement, FeatureTypes eFeature, ResourceTypes eResource,
	bool bReqImp, bool bReqNoImp, bool bReqRes, bool bReqNoFeat)
{
	int iYield = 0;

	// Terrain yield, gated by the requires-conditions exactly as calculateReligionNatureYield does.
	const int iTerrainValue = pkBelief->GetTerrainYieldChange(pPlot->getTerrainType(), eYield);
	if (bReqImp || bReqRes || bReqNoImp)
	{
		int iReligionChange = 0;
		const bool bRequiresEmptyTile = (bReqRes && bReqNoFeat);
		const bool bRequiresBoth = (bReqImp && bReqRes);
		if (bRequiresBoth)
		{
			if (eImprovement != NO_IMPROVEMENT && eResource != NO_RESOURCE && GC.getImprovementInfo(eImprovement)->IsConnectsResource(eResource))
				iReligionChange += iTerrainValue;
		}
		else if (bReqImp)
		{
			if (eImprovement != NO_IMPROVEMENT)
				iReligionChange += iTerrainValue;
		}
		else if (bReqRes)
		{
			if (eResource != NO_RESOURCE)
				iReligionChange += iTerrainValue;
		}
		else if (bRequiresEmptyTile)
		{
			if (eImprovement == NO_IMPROVEMENT && eFeature == NO_FEATURE)
				iReligionChange += iTerrainValue;
		}
		else if (bReqNoImp)
		{
			if (eImprovement == NO_IMPROVEMENT)
				iReligionChange += iTerrainValue;
		}
		else if (bReqNoFeat)
		{
			if (eFeature == NO_FEATURE)
				iReligionChange += iTerrainValue;
		}
		if (iReligionChange > iTerrainValue)
			iReligionChange = iTerrainValue;
		iYield += iReligionChange;
	}
	else
	{
		iYield += iTerrainValue;
	}

	iYield += pkBelief->GetPlotYieldChange(pPlot->getPlotType(), eYield);

	if (pPlot->isLake())
		iYield += pkBelief->GetLakePlotYieldChange(eYield);

	if (eFeature != NO_FEATURE)
	{
		if (eImprovement == NO_IMPROVEMENT)
			iYield += pkBelief->GetUnimprovedFeatureYieldChange(eFeature, eYield);

		// In calculateReligionNatureYield every branch adds the same feature yield, so add it directly.
		iYield += pkBelief->GetFeatureYieldChange(eFeature, eYield);

		if (pPlot->IsNaturalWonder())
			iYield += pkBelief->GetYieldChangeNaturalWonder(eYield);
	}

	if (eResource != NO_RESOURCE)
		iYield += pkBelief->GetResourceYieldChange(eResource, eYield);

	return iYield;
}

// Per-belief equivalent of CvPlot::calculateReligionImprovementYield. bReqRes is the religion-wide
// (or pantheon-belief) RequiresResource flag. Returns a raw (not x100) yield.
int GetBeliefPlotImprovementYield(YieldTypes eYield, const CvBeliefEntry* pkBelief,
	ImprovementTypes eImprovement, ResourceTypes eResource, bool bReqRes)
{
	if (eImprovement == NO_IMPROVEMENT)
		return 0;
	CvImprovementEntry* pkImprovementInfo = GC.getImprovementInfo(eImprovement);
	if (!pkImprovementInfo)
		return 0;

	bool bRequiresResource = bReqRes;
	if (pkImprovementInfo->IsCreatedByGreatPerson() || pkImprovementInfo->IsAdjacentCity() || pkImprovementInfo->IsIgnoreOwnership())
		bRequiresResource = false;

	if (bRequiresResource)
	{
		if (eResource != NO_RESOURCE && (pkImprovementInfo->IsImprovementResourceMakesValid(eResource) || pkImprovementInfo->GetResourceFromImprovement() == eResource))
			return pkBelief->GetImprovementYieldChange(eImprovement, eYield);
		return 0;
	}
	return pkBelief->GetImprovementYieldChange(eImprovement, eYield);
}

// City-local scalar contributions shared by the majority religion, a secondary pantheon and a
// permanent pantheon: city yield, per-pop, capital, coastal, nearby-terrain, trade-route-to-capital,
// per-building-class yields and (optionally) world-wonder yields. bIncludeWorldWonder/bFollowerGate
// match how the game applies each path (see CvCity::UpdateReligion and the building yield logger).
void AccumulateCityLocalScalars(BeliefYieldMap& kMap, const CvCity* pCity, const CvBeliefEntry* pkBelief, BeliefTypes eBelief,
	int iPopulation, int iFollowers, const std::vector<bool>& abTerrainMatch,
	bool bIncludeWorldWonder, bool bFollowerGate)
{
	const bool bCapital = pCity->isCapital();
	const bool bCoastal = pCity->isCoastal();
	const bool bRouteToCapital = pCity->IsRouteToCapitalConnected();
	const int iNumTerrains = GC.getNumTerrainInfos();

	for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
	{
		const YieldTypes eYield = (YieldTypes)iYield;

		if (iPopulation >= pkBelief->GetMinPopulation())
			AddBeliefYield(kMap, eBelief, BYS_CITY_YIELD, iYield, pkBelief->GetCityYieldChange(eYield) * 100);

		const int iPerPop = pkBelief->GetYieldPerPop(eYield);
		if (iPopulation > 0 && iPerPop > 0)
			AddBeliefYield(kMap, eBelief, BYS_PER_POP, iYield, (iPopulation / iPerPop) * 100);

		if (bCapital)
			AddBeliefYield(kMap, eBelief, BYS_CAPITAL, iYield, pkBelief->GetCapitalYieldChange(eYield) * 100);

		if (bCoastal && iPopulation >= pkBelief->GetMinPopulation())
			AddBeliefYield(kMap, eBelief, BYS_COASTAL, iYield, pkBelief->GetCoastalCityYieldChange(eYield) * 100);

		if (iPopulation >= pkBelief->GetMinPopulation())
		{
			int iNearbyTerrainYield = 0;
			for (int iTerrain = 0; iTerrain < iNumTerrains; iTerrain++)
			{
				if (abTerrainMatch[iTerrain])
					iNearbyTerrainYield = max(iNearbyTerrainYield, pkBelief->GetNearbyTerrainYieldChange(iTerrain, iYield));
			}
			AddBeliefYield(kMap, eBelief, BYS_NEARBY_TERRAIN, iYield, iNearbyTerrainYield * 100);
		}

		if (bRouteToCapital)
			AddBeliefYield(kMap, eBelief, BYS_TRADE_ROUTE, iYield, pkBelief->GetYieldChangeTradeRoute(eYield) * 100);
	}

	// Per-building-class (and world-wonder) yields: walk the city's buildings once.
	const std::vector<BuildingTypes>& vBuildings = pCity->GetCityBuildings()->GetAllBuildingsHere();
	for (size_t iB = 0; iB < vBuildings.size(); iB++)
	{
		const CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(vBuildings[iB]);
		if (!pkBuildingInfo)
			continue;
		const BuildingClassTypes eBuildingClass = pkBuildingInfo->GetBuildingClassType();
		const int iNumBuilding = pCity->GetCityBuildings()->GetNumBuilding(vBuildings[iB]);
		if (iNumBuilding <= 0)
			continue;
		const bool bWorldWonder = ::isWorldWonderClass(*GC.getBuildingClassInfo(eBuildingClass));

		for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
		{
			const YieldTypes eYield = (YieldTypes)iYield;
			const int iClassYield = pkBelief->GetBuildingClassYieldChange((int)eBuildingClass, iYield);
			if (iClassYield != 0 && (!bFollowerGate || iFollowers >= pkBelief->GetMinFollowers()))
				AddBeliefYield(kMap, eBelief, BYS_BUILDING_CLASS, iYield, iClassYield * iNumBuilding * 100);

			if (bIncludeWorldWonder && bWorldWonder)
				AddBeliefYield(kMap, eBelief, BYS_WORLD_WONDER, iYield, pkBelief->GetYieldChangeWorldWonder(eYield) * 100);
		}
	}
}

} // anonymous namespace

/// Per-turn snapshot of how many raw yields each active religious belief generates for this player,
/// aggregated across all of the player's cities (one row per belief / source / yield), written in a
/// single batched SQLite transaction. Mirrors the game's own belief yield application paths but
/// attributes each belief's contribution individually. See RegisterReligionBeliefYieldsTable.
void CvEconomicAI::LogReligionBeliefYields()
{
	if (!MOD_SQLITE_LOGGING)
		return;

	// Mirror the CSV monitors and the building yield logger: skip minor civs.
	if (m_pPlayer->isMinorCiv())
		return;

	RegisterReligionBeliefYieldsTable();

	const PlayerTypes ePlayer = m_pPlayer->GetID();
	const TeamTypes eTeam = m_pPlayer->getTeam();
	const int iEra = (int)m_pPlayer->GetCurrentEra();
	const int iNumTerrains = GC.getNumTerrainInfos();
	const int iNumFeatures = GC.getNumFeatureInfos();
	const int iNumSpecialists = GC.getNumSpecialistInfos();

	BeliefYieldMap kMap;
	std::map<int, bool> kOwner; // belief -> IsReligionOwner

	int iLoopCity = 0;
	for (CvCity* pLoopCity = m_pPlayer->firstCity(&iLoopCity); pLoopCity != NULL; pLoopCity = m_pPlayer->nextCity(&iLoopCity))
	{
		const int iPopulation = pLoopCity->getPopulation();
		const ReligionTypes eMajority = pLoopCity->GetCityReligions()->GetReligiousMajority();
		const CvReligion* pReligion = (eMajority != NO_RELIGION) ? GC.getGame().GetGameReligions()->GetReligion(eMajority, ePlayer) : NULL;
		const int iFollowers = pReligion ? pLoopCity->GetCityReligions()->GetNumFollowers(eMajority) : 0;

		// Terrains matching this city (own plot terrain or adjacent) - reused for nearby-terrain yields.
		std::vector<bool> abTerrainMatch(iNumTerrains, false);
		for (int iTerrain = 0; iTerrain < iNumTerrains; iTerrain++)
			abTerrainMatch[iTerrain] = (pLoopCity->plot()->getTerrainType() == (TerrainTypes)iTerrain || pLoopCity->IsAdjacentToTerrain((TerrainTypes)iTerrain));

		if (pReligion)
		{
			const bool bOwner = PlayerOwnsReligion(eMajority, ePlayer);

			// Religion-wide requires flags (used by the per-plot nature/improvement yields).
			const bool bReqImp = pReligion->m_Beliefs.RequiresImprovement(ePlayer);
			const bool bReqNoImp = pReligion->m_Beliefs.RequiresNoImprovement(ePlayer);
			const bool bReqRes = pReligion->m_Beliefs.RequiresResource(ePlayer);
			const bool bReqNoFeat = pReligion->m_Beliefs.RequiresNoFeature(ePlayer);

			// Build the set of beliefs active in this city (city-local gate) and the holy-city subset.
			std::vector<BeliefTypes> vCityLocal;
			std::vector<BeliefTypes> vHoly;
			const int iNumBeliefs = pReligion->m_Beliefs.GetNumBeliefs();
			for (int i = 0; i < iNumBeliefs; i++)
			{
				const BeliefTypes eBelief = pReligion->m_Beliefs.GetBelief(i);
				if (pReligion->m_Beliefs.IsBeliefValid(eBelief, eMajority, ePlayer, pLoopCity, false))
				{
					vCityLocal.push_back(eBelief);
					kOwner[(int)eBelief] = bOwner;
				}
				if (pReligion->m_Beliefs.IsBeliefValid(eBelief, eMajority, ePlayer, pLoopCity, true))
				{
					vHoly.push_back(eBelief);
					kOwner[(int)eBelief] = bOwner;
				}
			}

			// --- A1: city-local scalar yields (+ A2 specialist / great-work / terrain-per-x) ---
			const int iTotalSpecialists = pLoopCity->GetCityCitizens()->GetTotalSpecialistCount();
			const int iNumGreatWorks = pLoopCity->GetCityBuildings()->GetNumGreatWorks();
			const int iNumTRsCity = m_pPlayer->GetTrade()->GetNumberOfTradeRoutesCity(pLoopCity);
			const int iNetGoldTimes100 = pLoopCity->getYieldRateTimes100(YIELD_GOLD, false);
			const int iNetScienceTimes100 = pLoopCity->getYieldRateTimes100(YIELD_SCIENCE, false);
			for (size_t i = 0; i < vCityLocal.size(); i++)
			{
				const BeliefTypes eBelief = vCityLocal[i];
				const CvBeliefEntry* pkBelief = GC.getBeliefInfo(eBelief);
				if (!pkBelief)
					continue;

				AccumulateCityLocalScalars(kMap, pLoopCity, pkBelief, eBelief, iPopulation, iFollowers, abTerrainMatch, true, true);

				for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
				{
					const YieldTypes eYield = (YieldTypes)iYield;

					// Per-X-followers-local (followers / divisor, capped).
					const int iDivisor = pkBelief->GetFollowerRequiredPerYield(eYield);
					if (iDivisor > 0)
					{
						int iValue = iFollowers / iDivisor;
						const int iCap = pkBelief->GetMaxYieldPerFollower(eYield);
						if (iCap > 0)
							iValue = min(iCap, iValue);
						AddBeliefYield(kMap, eBelief, BYS_FOLLOWER_LOCAL, iYield, iValue * 100);
					}

					// Yield from any specialist present.
					if (iTotalSpecialists > 0)
						AddBeliefYield(kMap, eBelief, BYS_ANY_SPECIALIST, iYield, pkBelief->GetYieldChangeAnySpecialist(eYield) * 100);

					// Great-work yields (per great work in the city, gated by min population).
					if (iNumGreatWorks > 0 && iPopulation >= pkBelief->GetMinPopulation())
						AddBeliefYield(kMap, eBelief, BYS_GREAT_WORK, iYield, pkBelief->GetGreatWorkYieldChange(eYield) * iNumGreatWorks * 100);

					// Per-specialist yields (per assigned specialist of each type).
					for (int iSpec = 0; iSpec < iNumSpecialists; iSpec++)
					{
						const int iSpecValue = pkBelief->GetSpecialistYieldChange(iSpec, iYield);
						if (iSpecValue != 0)
						{
							const int iSpecCount = pLoopCity->GetCityCitizens()->GetSpecialistCount((SpecialistTypes)iSpec);
							if (iSpecCount > 0)
								AddBeliefYield(kMap, eBelief, BYS_SPECIALIST, iYield, iSpecValue * iSpecCount * 100);
						}
					}

					// Per-X worked-terrain yields (value already x100; special mountain/snow counts + cap).
					for (int iTerrain = 0; iTerrain < iNumTerrains; iTerrain++)
					{
						const int iBase = pkBelief->GetYieldPerXTerrainTimes100(iTerrain, iYield);
						if (iBase <= 0)
							continue;
						int iCount = 0;
						if ((TerrainTypes)iTerrain == TERRAIN_MOUNTAIN)
							iCount = pLoopCity->GetNearbyMountains();
						else if ((TerrainTypes)iTerrain == TERRAIN_SNOW)
							iCount = pLoopCity->CountTerrain(TERRAIN_SNOW);
						else if (bReqNoFeat)
							iCount = pLoopCity->GetNumFeaturelessTerrainWorked((TerrainTypes)iTerrain);
						else
							iCount = pLoopCity->GetNumTerrainWorked((TerrainTypes)iTerrain);
						int iValueTimes100 = iCount * iBase;
						if (((TerrainTypes)iTerrain == TERRAIN_MOUNTAIN || (TerrainTypes)iTerrain == TERRAIN_SNOW) && iValueTimes100 > iPopulation * 100)
							iValueTimes100 = iPopulation * 100;
						AddBeliefYield(kMap, eBelief, BYS_TERRAIN_PER_X, iYield, iValueTimes100);
					}

					// Per-X worked-feature yields (value already x100).
					for (int iFeature = 0; iFeature < iNumFeatures; iFeature++)
					{
						const int iBase = pkBelief->GetYieldPerXFeatureTimes100(iFeature, iYield);
						if (iBase <= 0)
							continue;
						const int iCount = pLoopCity->GetNumFeatureWorked((FeatureTypes)iFeature);
						if (iCount > 0)
							AddBeliefYield(kMap, eBelief, BYS_FEATURE_PER_X, iYield, iCount * iBase);
					}

					// Per following city (added flat in each majority city, holy-city gate off).
					const int iPerFollowingCity = pkBelief->GetYieldPerFollowingCity(eYield);
					if (iPerFollowingCity > 0)
						AddBeliefYield(kMap, eBelief, BYS_PER_FOLLOWING_CITY, iYield, iPerFollowingCity * 100);

					// Per active trade route from this city.
					if (iNumTRsCity > 0)
						AddBeliefYield(kMap, eBelief, BYS_PER_ACTIVE_TR, iYield, pkBelief->GetYieldPerActiveTR(eYield) * iNumTRsCity * 100);

					// Per gold-per-turn / science-per-turn produced by this city (capped at 100 * followers / 2).
					const int iDivGold = pkBelief->GetYieldPerGPT(eYield);
					if (iDivGold > 0 && iNetGoldTimes100 > 0)
						AddBeliefYield(kMap, eBelief, BYS_PER_GPT, iYield, min((100 * iFollowers / 2), (iNetGoldTimes100 / iDivGold)));

					const int iDivScience = pkBelief->GetYieldPerScience(eYield);
					if (iDivScience > 0 && iNetScienceTimes100 > 0)
						AddBeliefYield(kMap, eBelief, BYS_PER_SCIENCE, iYield, min((100 * iFollowers / 2), (iNetScienceTimes100 / iDivScience)));
				}
			}

			// --- A2: per-worked-plot nature & improvement yields (majority beliefs + secondary pantheon) ---
			const BeliefTypes eSecondaryPantheon = pLoopCity->GetCityReligions()->GetSecondaryReligionPantheonBelief();
			const CvBeliefEntry* pkSecondary = (eSecondaryPantheon != NO_BELIEF) ? GC.getBeliefInfo(eSecondaryPantheon) : NULL;
			bool bSecReqImp = false;
			bool bSecReqNoImp = false;
			bool bSecReqRes = false;
			bool bSecReqNoFeat = false;
			if (pkSecondary)
			{
				bSecReqImp = pkSecondary->RequiresImprovement();
				bSecReqNoImp = pkSecondary->RequiresNoImprovement();
				bSecReqRes = pkSecondary->RequiresResource();
				bSecReqNoFeat = pkSecondary->RequiresNoFeature();
				kOwner[(int)eSecondaryPantheon] = false; // secondary pantheon is a foreign religion's belief
			}

			for (int targetPlotIdx = 0; targetPlotIdx < RING_PLOTS[pLoopCity->getWorkPlotDistance()]; targetPlotIdx++)
			{
				CvPlot* pLoopPlot = iterateRingPlots(pLoopCity->plot(), targetPlotIdx);
				if (!pLoopPlot)
					continue;
				const bool bCityCenter = (pLoopPlot == pLoopCity->plot());
				if (!bCityCenter && !pLoopCity->GetCityCitizens()->IsWorkingPlot(pLoopPlot))
					continue;

				const ImprovementTypes eImprovement = pLoopPlot->getImprovementType();
				const FeatureTypes eFeature = pLoopPlot->getFeatureType();
				const ResourceTypes eResource = pLoopPlot->getResourceType(eTeam);

				for (size_t i = 0; i < vCityLocal.size(); i++)
				{
					const BeliefTypes eBelief = vCityLocal[i];
					const CvBeliefEntry* pkBelief = GC.getBeliefInfo(eBelief);
					if (!pkBelief)
						continue;
					for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
					{
						const YieldTypes eYield = (YieldTypes)iYield;
						AddBeliefYield(kMap, eBelief, BYS_PLOT_NATURE, iYield,
							GetBeliefPlotNatureYield(pLoopPlot, eYield, pkBelief, eImprovement, eFeature, eResource, bReqImp, bReqNoImp, bReqRes, bReqNoFeat) * 100);
						AddBeliefYield(kMap, eBelief, BYS_PLOT_IMPROVEMENT, iYield,
							GetBeliefPlotImprovementYield(eYield, pkBelief, eImprovement, eResource, bReqRes) * 100);
					}
				}

				if (pkSecondary)
				{
					for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
					{
						const YieldTypes eYield = (YieldTypes)iYield;
						AddBeliefYield(kMap, eSecondaryPantheon, BYS_PLOT_NATURE, iYield,
							GetBeliefPlotNatureYield(pLoopPlot, eYield, pkSecondary, eImprovement, eFeature, eResource, bSecReqImp, bSecReqNoImp, bSecReqRes, bSecReqNoFeat) * 100);
						AddBeliefYield(kMap, eSecondaryPantheon, BYS_PLOT_IMPROVEMENT, iYield,
							GetBeliefPlotImprovementYield(eYield, pkSecondary, eImprovement, eResource, bSecReqRes) * 100);
					}
				}
			}

			// Secondary pantheon city-local scalars (no follower gate, no world-wonder, like the game).
			if (pkSecondary && iPopulation >= pkSecondary->GetMinPopulation())
				AccumulateCityLocalScalars(kMap, pLoopCity, pkSecondary, eSecondaryPantheon, iPopulation, iFollowers, abTerrainMatch, false, false);

			// --- A3: player-global yields evaluated with the holy-city gate. Most are founder beliefs that
			// IsBeliefValid restricts to the holy city; any follower beliefs match the game by being
			// evaluated in each majority city. Counts are player-wide for the city's majority religion. ---
			if (!vHoly.empty())
			{
				const bool bIsHolyCity = pLoopCity->GetCityReligions()->IsHolyCityForReligion(eMajority);
				const int iPantheonsCreated = min(8, GC.getGame().GetGameReligions()->GetNumPantheonsCreated());
				const int iForeignCities = m_pPlayer->GetReligions()->GetNumForeignCitiesFollowing(eMajority);
				const int iForeignFollowers = m_pPlayer->GetReligions()->GetNumForeignFollowers(false, eMajority);
				const int iCityStateFollowers = m_pPlayer->GetReligions()->GetNumCityStateFollowers(eMajority);
				const int iGlobalFollowers = GC.getGame().GetGameReligions()->GetNumFollowers(eMajority, ePlayer);

				int iTotalOtherFollowers = 0;
				int iOtherLoop = 0;
				for (const CvCity* pOtherCity = m_pPlayer->firstCity(&iOtherLoop); pOtherCity != NULL; pOtherCity = m_pPlayer->nextCity(&iOtherLoop))
					iTotalOtherFollowers += pOtherCity->GetCityReligions()->GetFollowersOtherReligions(eMajority);

				int iNumLux = 0;
				for (int iResourceLoop = 0; iResourceLoop < GC.getNumResourceInfos(); iResourceLoop++)
				{
					const ResourceTypes eResource = (ResourceTypes)iResourceLoop;
					if (m_pPlayer->GetHappinessFromLuxury(eResource) > 0 && (m_pPlayer->getNumResourceTotal(eResource, true) + m_pPlayer->getResourceExport(eResource)) > 0)
						iNumLux++;
				}

				for (size_t i = 0; i < vHoly.size(); i++)
				{
					const BeliefTypes eBelief = vHoly[i];
					const CvBeliefEntry* pkBelief = GC.getBeliefInfo(eBelief);
					if (!pkBelief)
						continue;

					for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
					{
						const YieldTypes eYield = (YieldTypes)iYield;

						if (bIsHolyCity)
							AddBeliefYield(kMap, eBelief, BYS_HOLY_CITY, iYield, pkBelief->GetHolyCityYieldChange(eYield) * 100);

						if (iPantheonsCreated > 0)
							AddBeliefYield(kMap, eBelief, BYS_KNOWN_PANTHEONS, iYield, pkBelief->GetYieldFromKnownPantheons(eYield) * iPantheonsCreated);

						if (iForeignCities > 0)
							AddBeliefYield(kMap, eBelief, BYS_PER_FOREIGN_CITY, iYield, pkBelief->GetYieldChangePerForeignCity(eYield) * iForeignCities * 100);

						const int iPerXForeign = pkBelief->GetYieldChangePerXForeignFollowers(eYield);
						if (iPerXForeign > 0 && iForeignFollowers > 0)
							AddBeliefYield(kMap, eBelief, BYS_PER_X_FOREIGN_FOLLOWERS, iYield, (100 * iForeignFollowers) / iPerXForeign);

						const int iPerXCS = pkBelief->GetYieldChangePerXCityStateFollowers(eYield);
						if (iPerXCS > 0 && iCityStateFollowers > 0)
							AddBeliefYield(kMap, eBelief, BYS_PER_X_CS_FOLLOWERS, iYield, (100 * iCityStateFollowers) / iPerXCS);

						const int iPerXOther = pkBelief->GetYieldPerOtherReligionFollower(eYield);
						if (iPerXOther > 0 && iTotalOtherFollowers > 0)
							AddBeliefYield(kMap, eBelief, BYS_PER_OTHER_RELIGION_FOLLOWER, iYield, (100 * iTotalOtherFollowers) / iPerXOther);

						const int iPerXFollow = pkBelief->GetYieldPerXFollowers(eYield);
						if (iPerXFollow > 0 && iGlobalFollowers > 0)
							AddBeliefYield(kMap, eBelief, BYS_PER_X_FOLLOWERS, iYield, (100 * iGlobalFollowers) / iPerXFollow);

						if (iNumLux > 0)
							AddBeliefYield(kMap, eBelief, BYS_PER_LUX, iYield, pkBelief->GetYieldPerLux(eYield) * iNumLux * 100);
					}

					// Great-person points per turn (holy-city gated). Dimension is the Great Person type.
					for (int iGP = 0; iGP < GC.getNumGreatPersonInfos(); iGP++)
					{
						const int iGPP = pkBelief->GetGreatPersonPoints((GreatPersonTypes)iGP);
						if (iGPP != 0)
							AddBeliefYield(kMap, eBelief, BYS_GREAT_PERSON_POINTS, iGP, iGPP * 100);
					}
				}
			}

			// --- Religious-building special case: attribute the intrinsic yields of pure religious
			// buildings to the belief that unlocks their building class. ---
			for (size_t i = 0; i < vCityLocal.size(); i++)
			{
				const BeliefTypes eBelief = vCityLocal[i];
				const CvBeliefEntry* pkBelief = GC.getBeliefInfo(eBelief);
				if (!pkBelief)
					continue;

				const std::vector<BuildingTypes>& vBuildings = pLoopCity->GetCityBuildings()->GetAllBuildingsHere();
				for (size_t iB = 0; iB < vBuildings.size(); iB++)
				{
					const BuildingTypes eBuilding = vBuildings[iB];
					const CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
					if (!IsBuildingPureReligious(pkBuildingInfo))
						continue;
					if (pLoopCity->GetCityBuildings()->GetNumRealBuilding(eBuilding) <= 0)
						continue;
					if (!pkBelief->IsBuildingClassEnabled((int)pkBuildingInfo->GetBuildingClassType()))
						continue;

					int aiBaseTimes100[NUM_YIELD_TYPES];
					int aiBonusTimes100[NUM_YIELD_TYPES];
					GetBuildingFlatYieldSplitTimes100(pLoopCity, eBuilding, aiBaseTimes100, aiBonusTimes100);
					int aiWorkedPlotTimes100[NUM_YIELD_TYPES];
					GetBuildingWorkedPlotYieldTimes100(pLoopCity, eBuilding, aiWorkedPlotTimes100);

					for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
						AddBeliefYield(kMap, eBelief, BYS_RELIGIOUS_BUILDING, iYield, aiBaseTimes100[iYield] + aiWorkedPlotTimes100[iYield]);
				}
			}
		}

		// --- Permanent pantheon (civs that keep their pantheon belief forever) city-local scalars ---
		if (MOD_BALANCE_PERMANENT_PANTHEONS && GC.getGame().GetGameReligions()->HasCreatedPantheon(ePlayer))
		{
			const CvReligion* pPantheon = GC.getGame().GetGameReligions()->GetReligion(RELIGION_PANTHEON, ePlayer);
			const BeliefTypes ePantheonBelief = GC.getGame().GetGameReligions()->GetBeliefInPantheon(ePlayer);
			const BeliefTypes eSecondaryPantheon = pLoopCity->GetCityReligions()->GetSecondaryReligionPantheonBelief();
			if (pPantheon != NULL && ePantheonBelief != NO_BELIEF && ePantheonBelief != eSecondaryPantheon)
			{
				if (pReligion == NULL || !pReligion->m_Beliefs.IsPantheonBeliefInReligion(ePantheonBelief, eMajority, ePlayer))
				{
					const CvBeliefEntry* pkPantheon = GC.getBeliefInfo(ePantheonBelief);
					if (pkPantheon)
					{
						kOwner[(int)ePantheonBelief] = true;
						AccumulateCityLocalScalars(kMap, pLoopCity, pkPantheon, ePantheonBelief, iPopulation, iFollowers, abTerrainMatch, true, false);
					}
				}
			}
		}
	}

	// --- Emit one row per (belief, source, yield/GP) with a non-zero accumulated value ---
	if (kMap.empty())
		return;

	const char* szCiv = m_pPlayer->getCivilizationShortDescription();
	SqliteLogger::BatchWriter kBatch = GET_SQLITE_LOGGER().BeginLogBatch("ReligionBeliefYields");
	for (BeliefYieldMap::const_iterator it = kMap.begin(); it != kMap.end(); ++it)
	{
		if (it->second == 0)
			continue;
		const CvBeliefEntry* pkBelief = GC.getBeliefInfo((BeliefTypes)it->first.iBelief);
		if (!pkBelief)
			continue;

		const CvString strBelief = GetLocalizedText(pkBelief->getShortDescription());
		const char* szBeliefType = GetBeliefTypeLabel(pkBelief);
		const bool bOwner = kOwner.count(it->first.iBelief) ? kOwner[it->first.iBelief] : false;
		const char* szSource = GetBeliefYieldSourceName(it->first.iSource);

		const char* szYield = "";
		if (it->first.iSource == BYS_GREAT_PERSON_POINTS)
		{
			const CvGreatPersonInfo* pkGP = GC.getGreatPersonInfo((GreatPersonTypes)it->first.iDim);
			szYield = pkGP ? pkGP->GetDescription() : "";
		}
		else
		{
			const CvYieldInfo* pkYieldInfo = GC.getYieldInfo((YieldTypes)it->first.iDim);
			szYield = pkYieldInfo ? pkYieldInfo->GetDescription() : "";
		}

		kBatch.BeginLogRow()
			.bind(iEra)
			.bind(szCiv)
			.bind(strBelief.c_str())
			.bind(szBeliefType)
			.bind(bOwner)
			.bind(szSource)
			.bind(szYield)
			.bind(it->second)
			.addRowToBatch();
	}
	kBatch.flush();
}

/// Per-turn snapshot of every constructed building's base and externally-buffed flat yields (one row
/// per city / building / yield), written in a single batched SQLite transaction.
void CvEconomicAI::LogBuildingYields()
{
	if (!MOD_SQLITE_LOGGING)
		return;

	// Mirror the CSV monitors: skip minor civs.
	if (m_pPlayer->isMinorCiv())
		return;

	RegisterBuildingYieldsTable();
	RegisterBuildingsOverviewTable();

	const CvString strPlayerName = m_pPlayer->getCivilizationShortDescription();
	const int iEra = static_cast<int>(m_pPlayer->GetCurrentEra());

	SqliteLogger::BatchWriter kBatch = GET_SQLITE_LOGGER().BeginLogBatch("BuildingYields");
	SqliteLogger::BatchWriter kOverviewBatch = GET_SQLITE_LOGGER().BeginLogBatch("BuildingsOverview");
	std::vector<int> aiBuildingCounts(GC.getNumBuildingInfos(), 0);

	int iLoopCity = 0;
	for (CvCity* pLoopCity = m_pPlayer->firstCity(&iLoopCity); pLoopCity != NULL; pLoopCity = m_pPlayer->nextCity(&iLoopCity))
	{
		const CvString strCityName = pLoopCity->getName();

		const std::vector<BuildingTypes>& vBuildings = pLoopCity->GetCityBuildings()->GetAllBuildingsHere();
		for (std::vector<BuildingTypes>::const_iterator it = vBuildings.begin(); it != vBuildings.end(); ++it)
		{
			const BuildingTypes eBuilding = *it;
			const int iNumControlledInCity = pLoopCity->GetCityBuildings()->GetNumBuilding(eBuilding);
			if (iNumControlledInCity > 0)
				aiBuildingCounts[eBuilding] += iNumControlledInCity;

			// Constructed buildings only (GetNumRealBuilding excludes free buildings).
			if (pLoopCity->GetCityBuildings()->GetNumRealBuilding(eBuilding) <= 0)
				continue;

			const CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
			if (pkBuildingInfo == NULL)
				continue;

			const char* szBuildingName = pkBuildingInfo->GetDescription();

			// Compute every yield's split in a single pass over the building's contributing sources.
			int aiBaseTimes100[NUM_YIELD_TYPES];
			int aiBonusTimes100[NUM_YIELD_TYPES];
			GetBuildingFlatYieldSplitTimes100(pLoopCity, eBuilding, aiBaseTimes100, aiBonusTimes100);

			int aiWorkedPlotTimes100[NUM_YIELD_TYPES];
			GetBuildingWorkedPlotYieldTimes100(pLoopCity, eBuilding, aiWorkedPlotTimes100);

			for (int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
			{
				const YieldTypes eYield = static_cast<YieldTypes>(iYield);

				const int iBaseTimes100 = aiBaseTimes100[iYield] + aiWorkedPlotTimes100[iYield];
				const int iBonusTimes100 = aiBonusTimes100[iYield];

				// Skip rows where this building contributes nothing of this yield.
				if (iBaseTimes100 == 0 && iBonusTimes100 == 0)
					continue;

				const CvYieldInfo* pkYieldInfo = GC.getYieldInfo(eYield);
				const char* szYieldName = pkYieldInfo ? pkYieldInfo->GetDescription() : "";

				kBatch.BeginLogRow()
					.bind(iEra)
					.bind(strPlayerName.c_str())
					.bind(strCityName.c_str())
					.bind(szBuildingName)
					.bind(szYieldName)
					.bind(iBaseTimes100)
					.bind(iBonusTimes100)
					.addRowToBatch();
			}
		}
	}

	for (int iBuilding = 0; iBuilding < GC.getNumBuildingInfos(); ++iBuilding)
	{
		if (aiBuildingCounts[iBuilding] <= 0)
			continue;

		const CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(static_cast<BuildingTypes>(iBuilding));
		if (!pkBuildingInfo)
			continue;

		const char* szBuildingName = pkBuildingInfo->GetDescription();
		kOverviewBatch.BeginLogRow()
			.bind(iEra)
			.bind(strPlayerName.c_str())
			.bind(szBuildingName)
			.bind(aiBuildingCounts[iBuilding])
			.addRowToBatch();
	}

	kBatch.flush();
	kOverviewBatch.flush();
}

// PRIVATE METHODS

/// See if we want to finish any of our builds by rushing
void CvEconomicAI::LogPossibleHurries(CvWeightedVector<CvCityBuildable> const& m_Buildables)
{
	if (GC.getLogging() && GC.getAILogging())
	{
		CvString strOutBuf;
		CvString strBaseString;
		CvString strTemp;
		CvString playerName;
		CvString cityName;
		CvString strDesc;

		// Find the name of this civ and city
		playerName = m_pPlayer->getCivilizationShortDescription();

		string strLogName = "HurryCityPriorities.csv";
		if (GC.getPlayerAndCityAILogSplit())
		{
			strLogName = "HurryCityPriorities_" + playerName + ".csv";
		}

		FILogFile* pLog = NULL;
		pLog = LOGFILEMGR.GetLog(strLogName.c_str(), FILogFile::kDontTimeStamp);

		// Get the leading info for this line
		strBaseString.Format("%03d, ", GC.getGame().getElapsedGameTurns());
		strBaseString += playerName + ", " + cityName + ", BUY: ";

		// Dump out the weight of each buildable item
		for (int iI = 0; iI < m_Buildables.size(); iI++)
		{
			CvCityBuildable buildable = m_Buildables.GetElement(iI);

			switch (buildable.m_eBuildableType)
			{
			case NOT_A_CITY_BUILDABLE:
				UNREACHABLE(); // m_Buildables is not supposed to contain these items.
			case CITY_BUILDABLE_BUILDING:
			{
				CvBuildingEntry* pEntry = GC.GetGameBuildings()->GetEntry(buildable.m_iIndex);
				if (pEntry != NULL)
				{
					strDesc = pEntry->GetDescription();
					strTemp.Format("Building, %s, %d, %d", strDesc.GetCString(), buildable.m_iValue, buildable.m_iTurnsToConstruct);
				}
			}
			break;
			case CITY_BUILDABLE_UNIT:
			{
				CvUnitEntry* pEntry = GC.GetGameUnits()->GetEntry(buildable.m_iIndex);
				if (pEntry != NULL)
				{
					strDesc = pEntry->GetDescription();
					strTemp.Format("Unit, %s, %d, %d", strDesc.GetCString(), buildable.m_iValue, buildable.m_iTurnsToConstruct);
				}
			}
			break;
			case CITY_BUILDABLE_PROJECT:
			{
				CvProjectEntry* pEntry = GC.GetGameProjects()->GetEntry(buildable.m_iIndex);
				if (pEntry != NULL)
				{
					strDesc = pEntry->GetDescription();
					strTemp.Format("Project, %s, %d, %d", strDesc.GetCString(), buildable.m_iValue, buildable.m_iTurnsToConstruct);
				}
			}
			break;
			case CITY_BUILDABLE_PROCESS:
			{
				CvProcessInfo* pProcess = GC.getProcessInfo((ProcessTypes)buildable.m_iIndex);
				if (pProcess != NULL)
				{
					strDesc = pProcess->GetDescription();
					strTemp.Format("Process, %s, %d, %d", strDesc.GetCString(), buildable.m_iValue, buildable.m_iTurnsToConstruct);
				}
			}
			break;
			case CITY_BUILDABLE_UNIT_FOR_OPERATION:
			{
				CvUnitEntry* pEntry = GC.GetGameUnits()->GetEntry(buildable.m_iIndex);
				if (pEntry != NULL)
				{
					strDesc = pEntry->GetDescription();
					strTemp.Format("Operation unit, %s, %d, %d", strDesc.GetCString(), buildable.m_iValue, buildable.m_iTurnsToConstruct);
				}
			}
			break;
			case CITY_BUILDABLE_UNIT_FOR_ARMY:
			{
				CvUnitEntry* pEntry = GC.GetGameUnits()->GetEntry(buildable.m_iIndex);
				if (pEntry != NULL)
				{
					strDesc = pEntry->GetDescription();
					strTemp.Format("Army unit, %s, %d, %d", strDesc.GetCString(), buildable.m_iValue, buildable.m_iTurnsToConstruct);
				}
			}
			break;
			}
			strOutBuf = strBaseString + strTemp;
			pLog->Msg(strOutBuf);
		}
	}
}
void CvEconomicAI::DoHurry()
{
	int iLoop = 0;

	//Let's give the AI a treasury cushion ...
	int iTreasuryBuffer = /*50*/ GD_INT_GET(AI_GOLD_TREASURY_BUFFER);
	// ... modified by gamespeed
	iTreasuryBuffer *= GC.getGame().getGameSpeedInfo().getGoldPercent();
	iTreasuryBuffer /= 100;
	// ... and era
	iTreasuryBuffer *= max(1, static_cast<int>(m_pPlayer->GetCurrentEra()));

	CvTreasury* pTreasury = m_pPlayer->GetTreasury();
	int iOurGold = pTreasury->GetGold();

	int iGPT = pTreasury->CalculateBaseNetGold();
	// In debt? Be more careful
	if (iGPT < 0)
	{
		iTreasuryBuffer -= 10 * iGPT;
	}
	else
	{
		iTreasuryBuffer = max(0, iTreasuryBuffer - iGPT);
	}


	if(pTreasury->GetGold() < iTreasuryBuffer)
		return;

	int iPurchaseBuffer = 0;
	for(int iPurchaseType = 0; iPurchaseType < NUM_PURCHASE_TYPES; iPurchaseType++)
	{
		PurchaseType ePurchase = (PurchaseType)iPurchaseType;
		if(ePurchase == NO_PURCHASE_TYPE)
			continue;

		if (ePurchase == PURCHASE_TYPE_BUILDING || ePurchase == PURCHASE_TYPE_UNIT)
			continue;

		if(IsSavingForThisPurchase(ePurchase))
		{
			iPurchaseBuffer += GetPurchaseSaveAmount(ePurchase) * 2;
		}
	}

	if(iOurGold <= iPurchaseBuffer)
		return;

	// Which city needs hurrying most?
	vector<CvCity*> threatCities = m_pPlayer->GetThreatenedCities(false);
	CvCity* pMostThreatenedCity = threatCities.empty() ? NULL : threatCities.front();

	CvWeightedVector<CvCityBuildable> m_Buildables;

	// Look at each of our cities
	m_Buildables.clear();
	for (CvCity* pLoopCity = m_pPlayer->firstCity(&iLoop); pLoopCity != NULL; pLoopCity = m_pPlayer->nextCity(&iLoop))
	{
		if (CityStrategyAIHelpers::IsTestCityStrategy_IsPuppetAndAnnexable(pLoopCity))
			continue;

		//Is the city threatened - don't invest there. Always be able to hurry things in the capital.
		if (pLoopCity == pMostThreatenedCity && !pLoopCity->isCapital())
			continue;

		CvCityBuildable selection = (pLoopCity->GetCityStrategyAI()->ChooseHurry());
		if (selection.m_eBuildableType == NOT_A_CITY_BUILDABLE)
			continue;

		selection.m_iCityID = pLoopCity->GetID();
		m_Buildables.push_back(selection, selection.m_iValue);
	}


	/* diplomats */
	if (MOD_BALANCE_VP && m_pPlayer->HasMetValidMinorCiv() && GC.getGame().isVictoryValid((VictoryTypes)GC.getInfoTypeForString("VICTORY_DIPLOMATIC", true)))
	{
		ResourceTypes ePaper = (ResourceTypes)GC.getInfoTypeForString("RESOURCE_PAPER", true);
		if (ePaper != NO_RESOURCE && m_pPlayer->getNumResourceAvailable(ePaper) > 0)
		{
			UnitTypes eDiplomatUnit = NO_UNIT;
			int iNumPaperPerDiplomat = 0;
			for (int iUnitLoop = 0; iUnitLoop < GC.GetGameUnits()->GetNumUnits(); iUnitLoop++)
			{
				UnitTypes eUnit = (UnitTypes)iUnitLoop;
				CvUnitEntry* pkUnitEntry = GC.getUnitInfo(eUnit);
				if (pkUnitEntry->GetDefaultUnitAIType() != UNITAI_MESSENGER)
					continue;

				if (!m_pPlayer->canTrainUnit(eUnit))
					continue;

				// found a diplo unit we can train
				eDiplomatUnit = eUnit;
				iNumPaperPerDiplomat = pkUnitEntry->GetResourceQuantityRequirement(ePaper);
				break;
			}
			if (eDiplomatUnit != NO_UNIT)
			{
				int iNumDiplomatsWeCanBuy = iNumPaperPerDiplomat > 0 ? m_pPlayer->getNumResourceAvailable(ePaper) / iNumPaperPerDiplomat : 5;
				if (iNumDiplomatsWeCanBuy > 0)
				{
					// get lowest purchase cost
					int iLowestPurchaseCost = INT_MAX;
					for (CvCity* pLoopCity = m_pPlayer->firstCity(&iLoop); pLoopCity != NULL; pLoopCity = m_pPlayer->nextCity(&iLoop))
					{
						iLowestPurchaseCost = min(iLowestPurchaseCost, pLoopCity->GetPurchaseCost(eDiplomatUnit));
					}

					for (CvCity* pLoopCity = m_pPlayer->firstCity(&iLoop); pLoopCity != NULL; pLoopCity = m_pPlayer->nextCity(&iLoop))
					{
						if (CityStrategyAIHelpers::IsTestCityStrategy_IsPuppetAndAnnexable(pLoopCity))
							continue;

						//Is the city threatened - don't invest there. Always be able to hurry things in the capital.
						if (pLoopCity == pMostThreatenedCity && !pLoopCity->isCapital())
							continue;

						if (pLoopCity->canTrain(eDiplomatUnit, false, false, false, true))
						{
							CvCityBuildable selection;
							selection.m_eBuildableType = CITY_BUILDABLE_UNIT;
							selection.m_iIndex = (int)eDiplomatUnit;
							selection.m_iCityID = pLoopCity->GetID();
							selection.m_iValue = (m_pPlayer->GetDiplomacyAI()->IsGoingForDiploVictory() ? 4 : 1) * m_pPlayer->GetCurrentEra() * 200 * (100 - 100 * (pLoopCity->GetPurchaseCost(eDiplomatUnit) - iLowestPurchaseCost) / iLowestPurchaseCost) / 100;
							if (selection.m_iValue > 0)
							{
								m_Buildables.push_back(selection, selection.m_iValue);
							}

							iNumDiplomatsWeCanBuy--;
							if (iNumDiplomatsWeCanBuy == 0)
								break;
						}
					}
				}
			}
		}
	}

	if (m_Buildables.size() <= 0)
		return;

	m_Buildables.StableSortItems();
	LogPossibleHurries(m_Buildables);

	int iSelection = 0;
	while (pTreasury->GetGold() > iTreasuryBuffer && iSelection < m_Buildables.size())
	{
		CvCityBuildable selection = m_Buildables.GetElement(iSelection);
		iSelection++;

		CvCity* pSelectedCity = m_pPlayer->getCity(selection.m_iCityID);
		if (pSelectedCity == NULL)
			continue;

		//Units
		switch (selection.m_eBuildableType)
		{
		case NOT_A_CITY_BUILDABLE:
		case CITY_BUILDABLE_PROJECT:
		case CITY_BUILDABLE_PROCESS:
			UNREACHABLE(); // selection is not supposed to be one of these items.
		case CITY_BUILDABLE_UNIT:
		case CITY_BUILDABLE_UNIT_FOR_ARMY:
		case CITY_BUILDABLE_UNIT_FOR_OPERATION:
		{
			UnitTypes eUnitType = (UnitTypes)selection.m_iIndex;
			CvUnitEntry* pkUnitInfo = GC.getUnitInfo(eUnitType);
			if (pkUnitInfo)
			{
				int iGoldCost = pSelectedCity->GetPurchaseCost(eUnitType);
				if (m_pPlayer->GetEconomicAI()->CanWithdrawMoneyForPurchase(PURCHASE_TYPE_UNIT, iGoldCost))
				{
					// Resource requirement
					if (!m_pPlayer->HasResourceForNewUnit(eUnitType, false, true))
						continue;

					if (MOD_BALANCE_UNIT_INVESTMENTS || pkUnitInfo->GetSpaceshipProject() != NO_PROJECT)
					{
						const UnitClassTypes eUnitClass = (UnitClassTypes)(pkUnitInfo->GetUnitClassType());
						pSelectedCity->SetUnitInvestment(eUnitClass, true);
						m_pPlayer->GetTreasury()->ChangeGold(-iGoldCost);
						if (GC.getLogging() && GC.getAILogging())
						{
							CvString strLogString;
							strLogString.Format("MOD - Investing in unit: %s in %s. Cost: %d, Balance (before buy): %d",
								pkUnitInfo->GetDescription(), pSelectedCity->getName().c_str(), iGoldCost, m_pPlayer->GetTreasury()->GetGold());
							m_pPlayer->GetHomelandAI()->LogHomelandMessage(strLogString);
						}
					}
					else
					{
						int iTempWeight = 100;
						iTempWeight = pSelectedCity->GetCityStrategyAI()->GetUnitProductionAI()->CheckUnitBuildSanity(eUnitType, true, iTempWeight, true);
						if (iTempWeight > 0)
						{
							CvUnit* pUnit = pSelectedCity->PurchaseUnit(eUnitType, YIELD_GOLD);
							if (pUnit)
							{
								if (GC.getLogging() && GC.getAILogging())
								{
									CvString strLogString;
									strLogString.Format("MOD - Buying unit: %s in %s. Cost: %d, Balance (before buy): %d",
										pkUnitInfo->GetDescription(), pSelectedCity->getName().c_str(), iGoldCost, m_pPlayer->GetTreasury()->GetGold());
									m_pPlayer->GetHomelandAI()->LogHomelandMessage(strLogString);
								}

								if (pkUnitInfo->IsFound())
									m_pPlayer->GetMilitaryAI()->ResetNumberOfTimesSettlerBuildSkippedOver();
								if (selection.m_eBuildableType == CITY_BUILDABLE_UNIT_FOR_OPERATION)
									m_pPlayer->GetMilitaryAI()->ResetNumberOfTimesOpsBuildSkippedOver();

								pSelectedCity->CleanUpQueue();
							}
						}
					}
				}
			}
		}
		break;

		case CITY_BUILDABLE_BUILDING:
		{
			BuildingTypes eBuildingType = (BuildingTypes)selection.m_iIndex;
			CvBuildingEntry* pkBuildingInfo = GC.GetGameBuildings()->GetEntry(eBuildingType);
			if (pkBuildingInfo)
			{
				if (pSelectedCity->IsCanPurchase(/*bTestPurchaseCost*/ true, /*bTestTrainable*/ true, NO_UNIT, eBuildingType, NO_PROJECT, YIELD_GOLD))
				{
					int iGoldCost = pSelectedCity->GetPurchaseCost(eBuildingType);
					// New investment code, turns left to produce will influence AI decision
					int iExcessValuation = 0; 
					int iTurnsLeft = pSelectedCity->getProductionTurnsLeft(eBuildingType, 0);

					if (GC.getLogging() && GC.getAILogging())
					{
						CvString strLogString;
						strLogString.Format("MOD - Considering investing in building: %s in city %s. TurnsLeft: %d, TestValuation: %d",
						pkBuildingInfo->GetDescription(), pSelectedCity->getName().c_str(), iTurnsLeft, iExcessValuation);
						m_pPlayer->GetHomelandAI()->LogHomelandMessage(strLogString);
					}

					if (iTurnsLeft == 1)
					{
						if (GC.getLogging() && GC.getAILogging())
						{
							CvString strLogString;
							strLogString.Format("MOD - Can't invest in building: %s in city %s. TurnsLeft: %d",
							pkBuildingInfo->GetDescription(), pSelectedCity->getName().c_str(), iTurnsLeft);
							m_pPlayer->GetHomelandAI()->LogHomelandMessage(strLogString);
						}
						continue;
					}
					else if (iTurnsLeft == 2)
						iExcessValuation = (int)(iGoldCost * 1.0);
					else if (iTurnsLeft == 3)
						iExcessValuation = (int)(iGoldCost * 0.5);
					else if (iTurnsLeft == 4)
						iExcessValuation = (int)(iGoldCost * 0.2);

					const CvBuildingClassInfo& kBuildingClassInfo = pkBuildingInfo->GetBuildingClassInfo();
					if (::isWorldWonderClass(kBuildingClassInfo)) // if wonder, investing late doesn't matter 
						iExcessValuation = 0;

					if (m_pPlayer->GetEconomicAI()->CanWithdrawMoneyForPurchase(PURCHASE_TYPE_BUILDING, iGoldCost + iExcessValuation)) // ExcessValuation is considered, but not actually deducted from treasury
					{
						//Log it
						if (GC.getLogging() && GC.getAILogging())
						{
							CvString strLogString;
							if (MOD_BALANCE_BUILDING_INVESTMENTS)
								strLogString = "MOD - Investing in building:";
							else
								strLogString = "MOD - Buying building:";

							strLogString.Format("%s %s in %s. Cost: %d, Balance (before buy): %d, TurnsLeft: %d, ExcessValuation: %d",
								strLogString.c_str(), pkBuildingInfo->GetDescription(), pSelectedCity->getName().c_str(),
								iGoldCost, m_pPlayer->GetTreasury()->GetGold(), iTurnsLeft, iExcessValuation);

							m_pPlayer->GetHomelandAI()->LogHomelandMessage(strLogString);
						}

						//take the money...
						m_pPlayer->GetTreasury()->ChangeGold(-iGoldCost);

						//and build it!
						if (MOD_BALANCE_BUILDING_INVESTMENTS)
						{
							const BuildingClassTypes eBuildingClass = pkBuildingInfo->GetBuildingClassType();
							pSelectedCity->SetBuildingInvestment(eBuildingClass, true);
						}
						else
						{
							pSelectedCity->CreateBuilding(eBuildingType);
							pSelectedCity->SetBuildingPurchaseCooldown(pkBuildingInfo->GetCooldown());
							if (MOD_EVENTS_CITY)
							{
								GAMEEVENTINVOKE_HOOK(GAMEEVENT_CityConstructed, pSelectedCity->getOwner(), pSelectedCity->GetID(), eBuildingType, true, false);
							}
							pSelectedCity->CleanUpQueue();
						}
					}
				}
			}
		}
		break;
		}
	}
}

/// Spend money buying plots
void CvEconomicAI::DoPlotPurchases()
{
	CvCity* pBestCity = NULL;
	int iBestX = INVALID_PLOT_COORD;
	int iBestY = INVALID_PLOT_COORD;

	// No plot buying for minors
	if(m_pPlayer->isMinorCiv())
	{
		return;
	}

	// No plot buying when at war and losing
	static MilitaryAIStrategyTypes eStrategyAtWar = (MilitaryAIStrategyTypes) GC.getInfoTypeForString("MILITARYAISTRATEGY_AT_WAR");
	if (m_pPlayer->GetMilitaryAI()->IsUsingStrategy(eStrategyAtWar) && m_pPlayer->GetDiplomacyAI()->GetStateAllWars() == STATE_ALL_WARS_LOSING)
	{
		return;
	}

	//Let's give the AI a treasury cushion ...
	int iTreasuryBuffer = /*50*/ GD_INT_GET(AI_GOLD_TREASURY_BUFFER);
	// ... modified by gamespeed
	iTreasuryBuffer *= GC.getGame().getGameSpeedInfo().getGoldPercent();
	iTreasuryBuffer /= 100;
	// ... and era
	iTreasuryBuffer *= max(1, static_cast<int>(m_pPlayer->GetCurrentEra()));

	CvTreasury* pTreasury = m_pPlayer->GetTreasury();
	//Let's check our average income over five-turn periods
	int iGPT = pTreasury->CalculateBaseNetGold();
	// In debt? Be more careful
	if (iGPT < 0)
	{
		iTreasuryBuffer -= 10 * iGPT;
	}
	else
	{
		iTreasuryBuffer = max(0, iTreasuryBuffer - iGPT);
	}

	iTreasuryBuffer += 200;

	if (pTreasury->GetGold() < iTreasuryBuffer)
		return;


	// Set up the parameters
	int iBestScore = /*150*/ GD_INT_GET(AI_GOLD_PRIORITY_MINIMUM_PLOT_BUY_VALUE);
	int iCurrentCost = m_pPlayer->GetBuyPlotCost();
	int iGoldForHalfCost = /*1000*/ GD_INT_GET(AI_GOLD_BALANCE_TO_HALVE_PLOT_BUY_MINIMUM);
	int iBalance = m_pPlayer->GetTreasury()->GetGold() - iTreasuryBuffer;
	int iBestCost = 0;
	int iMultiplier = max(2, (int)GC.getGame().getCurrentEra());

	// Let's not blow all our money on plot purchases
	if(iCurrentCost*iMultiplier < iBalance && iGoldForHalfCost > iCurrentCost)
	{
		// Lower our requirements if we're building up a sizable treasury
		int iDiscountPercent = 50 * (iBalance - iCurrentCost) / (iGoldForHalfCost - iCurrentCost);
		iBestScore = iBestScore - (iBestScore * iDiscountPercent) / 100;

		// Find the best city to buy a plot
		int iLoop = 0;
		for(CvCity* pLoopCity = m_pPlayer->firstCity(&iLoop); pLoopCity != NULL; pLoopCity = m_pPlayer->nextCity(&iLoop))
		{
			if(pLoopCity->CanBuyAnyPlot())
			{
				int iTempX = 0;
				int iTempY = 0;
				int iScore = pLoopCity->GetBuyPlotScore(iTempX, iTempY);
				if (iScore == -1)
					continue;

				int iCost = pLoopCity->GetBuyPlotCost(iTempX, iTempY);

				/*
				if(GC.getLogging() && GC.getAILogging())
				{
					CvString strLogString;
					strLogString.Format("Looking at buying plot for %s, X: %d, Y: %d, Cost: %d, Balance (before buy): %d, Priority: %d", pLoopCity->getName().c_str(), iTempX, iTempY, iCost, iBalance, iScore);
					m_pPlayer->GetHomelandAI()->LogHomelandMessage(strLogString);
				}
				*/

				if(CanWithdrawMoneyForPurchase(PURCHASE_TYPE_TILE, iCost, iScore))
				{
					if(iScore > iBestScore)
					{
						pBestCity = pLoopCity;
						iBestScore = iScore;
						iBestX = iTempX;
						iBestY = iTempY;
						iBestCost = iCost;
					}
				}
				else
				{
					StartSaveForPurchase(PURCHASE_TYPE_TILE, iCost, /*Priority*/ 2);
				}
			}
		}

		if(pBestCity != NULL)
		{
			if(iBestX != INVALID_PLOT_COORD && iBestY != INVALID_PLOT_COORD)
			{
				pBestCity->BuyPlot(iBestX, iBestY);
				if(GC.getLogging() && GC.getAILogging())
				{
					CvString strLogString;
					strLogString.Format("Buying plot, X: %d, Y: %d, Cost: %d, Balance (before buy): %d, Priority: %d", iBestX, iBestY,
						iBestCost, iBalance, iBestScore);
					m_pPlayer->GetHomelandAI()->LogHomelandMessage(strLogString);
				}
			}
		}
	}
}

//debug flag
bool g_bNoNewExplorers = false;

/// Determine how our recon efforts are going
void CvEconomicAI::DoReconState()
{
	//debug flag so combat units aren't randomly turned into explorers
	if (g_bNoNewExplorers)
		return;

	if (m_pPlayer->isMinorCiv())
		return;

	int iUnitLoop = 0;
	CvUnit* pLoopUnit = NULL;

	//important. do this exactly once per turn.
	m_eReconState = RECON_STATE_NEUTRAL;
	m_eNavalReconState = RECON_STATE_NEUTRAL;

	//No scouting if we're cityless!
	if (m_pPlayer->getNumCities() <= 0)
		return;

	bool bIsCannotRecon = EconomicAIHelpers::CannotMinorCiv(m_pPlayer, (EconomicAIStrategyTypes)GC.getInfoTypeForString("ECONOMICAISTRATEGY_NEED_RECON"));
	bool bIsCannotReconSea = EconomicAIHelpers::CannotMinorCiv(m_pPlayer, (EconomicAIStrategyTypes)GC.getInfoTypeForString("ECONOMICAISTRATEGY_NEED_RECON_SEA"));

	if (bIsCannotRecon && bIsCannotReconSea)
	{
		m_eReconState = RECON_STATE_ENOUGH;
		m_eNavalReconState = RECON_STATE_ENOUGH;
		return;
	}

	// Don't bother scouting if we're losing all wars
	if (m_pPlayer->GetDiplomacyAI()->GetStateAllWars() == STATE_ALL_WARS_LOSING)
	{
		m_eReconState = RECON_STATE_ENOUGH;
		m_eNavalReconState = RECON_STATE_ENOUGH;
		SetExplorersNeeded(0);
		SetNavalExplorersNeeded(0);
		return;
	}

	// Less desperate for explorers if we are at war
	static MilitaryAIStrategyTypes eStrategyAtWar = (MilitaryAIStrategyTypes) GC.getInfoTypeForString("MILITARYAISTRATEGY_AT_WAR");
	bool bWar = (eStrategyAtWar != NO_MILITARYAISTRATEGY) && GetPlayer()->GetMilitaryAI()->IsUsingStrategy(eStrategyAtWar);

	// RECON ON OUR HOME CONTINENT

	// How many Units do we have exploring or being trained to do this job?
	int iNumExploringUnits = m_pPlayer->GetNumUnitsWithUnitAI(UNITAI_EXPLORE, true);

	int iNumPlotsToExplore = (int)GetExplorationPlots(EXPLORATION_LAND).size();

	bool bCanEmbark = m_pPlayer->CanEmbark();

	if (bCanEmbark)
		iNumPlotsToExplore += (int)GetExplorationPlots(EXPLORATION_COAST).size() / 4;

	bool bIsOceanFarer = m_pPlayer->CanCrossOcean() || GET_TEAM(m_pPlayer->getTeam()).CanBuildOceanCrossingUnit();

	if (bIsOceanFarer)
		iNumPlotsToExplore += (int)GetExplorationPlots(EXPLORATION_OCEAN).size() / 4;

	// estimate one explorer per x open plots, depending on personality (these are only the border plots between known and unknown)
	int iPlotsPerExplorer = /*40 in CP, 54 in VP*/ GD_INT_GET(MAX_PLOTS_PER_EXPLORER) - m_pPlayer->GetGrandStrategyAI()->GetPersonalityAndGrandStrategy((FlavorTypes)GC.getInfoTypeForString("FLAVOR_RECON"));
	int iNumExplorersNeededTimes100 = 50 + (iNumPlotsToExplore*100) / iPlotsPerExplorer;

	if (bWar)
		iNumExplorersNeededTimes100 /= 2;

	//always one?
	if (iNumExplorersNeededTimes100 < 100 && iNumPlotsToExplore > 0)
		iNumExplorersNeededTimes100 = 100;

	SetExplorersNeeded(iNumExplorersNeededTimes100 / 100);

	//there is a slight hysteresis here to avoid unit AI flipping back and forth
	if(iNumExploringUnits * 100 < iNumExplorersNeededTimes100 - 50)
	{
		m_eReconState = RECON_STATE_NEEDED;

		int iNumAvailableNonNative = 0;
		bool bHasAvailableNativeExplorer = false;
		int iNumCurrentlyExploringNonNative = 0;

		// Increase number of explorers
		vector< pair<int,int> > eligibleExplorers; //distance / id (don't store pointers for stable sorting!)
		for(pLoopUnit = m_pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = m_pPlayer->nextUnit(&iUnitLoop))
		{
			if (pLoopUnit->AI_getUnitAIType() == UNITAI_EXPLORE)
			{
				if (pLoopUnit->getUnitInfo().GetDefaultUnitAIType() != UNITAI_EXPLORE && !pLoopUnit->IsGainsXPFromScouting())
					iNumCurrentlyExploringNonNative++;

				continue;
			}

			if (!EconomicAIHelpers::IsPotentialLandExplorer(pLoopUnit->getUnitInfo()))
				continue;

			// Don't send out new non-oceanfaring scouts when we can build oceanfaring ones
			if (bIsOceanFarer && !pLoopUnit->CanStayInOcean())
				continue;

			// Give units a few turns before sending them out
			if (GC.getGame().getGameTurn() - pLoopUnit->getGameTurnCreated() <= 3)
				continue;

			if (!pLoopUnit->canUseForAIOperation())
				continue;

			int iDistance = m_pPlayer->GetCityDistanceInPlots(pLoopUnit->plot());

			// Prime explorer units
			// Prioritize explorers over non-explorers
			if (pLoopUnit->getUnitInfo().GetDefaultUnitAIType() == UNITAI_EXPLORE)
			{
				eligibleExplorers.push_back(make_pair(iDistance + 2000, pLoopUnit->GetID()));
				bHasAvailableNativeExplorer = true;
			}
			else if (pLoopUnit->IsGainsXPFromScouting())
			{
				eligibleExplorers.push_back(make_pair(iDistance + 1000, pLoopUnit->GetID()));
				bHasAvailableNativeExplorer = true;
			}
			else
			{
				eligibleExplorers.push_back(make_pair(iDistance, pLoopUnit->GetID()));
				iNumAvailableNonNative++;
			}
		}

		//don't send more than half of our available non-exploration units out to explore (rounded up)
		bool bLessThanHalfExploring = iNumCurrentlyExploringNonNative * 2 < iNumCurrentlyExploringNonNative + iNumAvailableNonNative;

		//choose the one who is farthest out
		if (bHasAvailableNativeExplorer || (iNumAvailableNonNative > 0 && bLessThanHalfExploring))
		{
			std::stable_sort( eligibleExplorers.begin(), eligibleExplorers.end() );
			CvUnit* pNewExplorer = m_pPlayer->getUnit( eligibleExplorers.back().second );
			pNewExplorer->AI_setUnitAIType(UNITAI_EXPLORE);
			if(GC.getLogging() && GC.getAILogging())
				LogEconomyMessage(CvString::format("Creating new land explorer (%s %d). Have %d, want %d.%d, candidates %d",
					pNewExplorer->getName().GetCString(), pNewExplorer->GetID(), iNumExploringUnits, iNumExplorersNeededTimes100 / 100, iNumExplorersNeededTimes100 % 100, eligibleExplorers.size()));
		}
	}
	else if(iNumExploringUnits*100 > iNumExplorersNeededTimes100+50)
	{
		m_eReconState = RECON_STATE_ENOUGH;

		// Reduce number of explorers by one
		vector< pair<int, int> > eligibleExplorers; //distance / id (don't store pointers for stable sorting!)
		for (pLoopUnit = m_pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = m_pPlayer->nextUnit(&iUnitLoop))
		{
			if (pLoopUnit->AI_getUnitAIType() != UNITAI_EXPLORE)
				continue;

			int iDistance = m_pPlayer->GetCityDistanceInPlots(pLoopUnit->plot());

			// Prioritize non-explorers over explorers
			if (pLoopUnit->getUnitInfo().GetDefaultUnitAIType() == UNITAI_EXPLORE)
				eligibleExplorers.push_back(make_pair(iDistance + 2000, pLoopUnit->GetID()));
			else if (pLoopUnit->IsGainsXPFromScouting())
				eligibleExplorers.push_back(make_pair(iDistance + 1000, pLoopUnit->GetID()));
			else
				eligibleExplorers.push_back(make_pair(iDistance, pLoopUnit->GetID()));
		}

		//choose the one who is closest
		if (!eligibleExplorers.empty())
		{
			std::stable_sort(eligibleExplorers.begin(), eligibleExplorers.end());
			CvUnit* pExplorer = m_pPlayer->getUnit(eligibleExplorers.front().second);

			UnitAITypes eDefaultType = pExplorer->getUnitInfo().GetDefaultUnitAIType();
			if (eDefaultType != UNITAI_EXPLORE)
				pExplorer->AI_setUnitAIType(eDefaultType);
			else
				// Set explorers to fast attack units when we don't need to explore
				pExplorer->AI_setUnitAIType(UNITAI_FAST_ATTACK);

			if (GC.getLogging() && GC.getAILogging())
				LogEconomyMessage(CvString::format("Retiring land explorer (%s %d). Have %d, want %d.%d, candidates %d",
					pExplorer->getName().GetCString(), pExplorer->GetID(), iNumExploringUnits, iNumExplorersNeededTimes100 / 100, iNumExplorersNeededTimes100 % 100, eligibleExplorers.size()));
		}
	}
	else
	{
		m_eReconState = RECON_STATE_NEUTRAL;
	}

	// NAVAL RECON ACROSS THE ENTIRE MAP

	// No coastal cities?  Moot point...
	int iCityLoop = 0;
	bool bFoundCoastalCity = false;
	for(CvCity* pLoopCity = m_pPlayer->firstCity(&iCityLoop); pLoopCity != NULL && !bFoundCoastalCity; pLoopCity = m_pPlayer->nextCity(&iCityLoop))
		if(pLoopCity->isCoastal())
			bFoundCoastalCity = true;

	if(!bFoundCoastalCity)
	{
		m_eNavalReconState = RECON_STATE_ENOUGH;
	}
	else
	{
		iNumExploringUnits = m_pPlayer->GetNumUnitsWithUnitAI(UNITAI_EXPLORE_SEA, true);
		iNumPlotsToExplore = (int)GetExplorationPlots(EXPLORATION_COAST).size();

		if (bIsOceanFarer)
			iNumPlotsToExplore += (int)GetExplorationPlots(EXPLORATION_OCEAN).size();

		// estimate one explorer per x open plots (these are only the border plots between known and unknown)
		iPlotsPerExplorer = /*20 in CP, 27 in VP*/ GD_INT_GET(MAX_PLOTS_PER_EXPLORER) - m_pPlayer->GetGrandStrategyAI()->GetPersonalityAndGrandStrategy((FlavorTypes)GC.getInfoTypeForString("FLAVOR_NAVAL_RECON"));
		iNumExplorersNeededTimes100 = 50 + (iNumPlotsToExplore * 100) / iPlotsPerExplorer;

		if (bWar)
			iNumExplorersNeededTimes100 /= 2;

		//always one?
		if (iNumExplorersNeededTimes100 < 100 && iNumPlotsToExplore > 0)
			iNumExplorersNeededTimes100 = 100;

		SetNavalExplorersNeeded(iNumExplorersNeededTimes100 / 100);

		//there is a slight hysteresis here to avoid unit AI flipping back and forth
		if(iNumExploringUnits * 100 < iNumExplorersNeededTimes100 - 50)
		{
			m_eNavalReconState = RECON_STATE_NEEDED;

			// Send one additional boat out as a scout every round until we don't need recon anymore.
			vector< pair<int,int> > eligibleExplorers; //distance / id (don't store pointers for stable sorting!)

			for(pLoopUnit = m_pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = m_pPlayer->nextUnit(&iUnitLoop))
			{
				if (pLoopUnit->AI_getUnitAIType() == UNITAI_EXPLORE_SEA)
					continue;

				if (!EconomicAIHelpers::IsPotentialNavalExplorer(pLoopUnit->getUnitInfo().GetDefaultUnitAIType()))
					continue;

				if (pLoopUnit->IsCanAttackRanged() && pLoopUnit->isNeverInvisible())
					continue;

				// Give units a few turns before sending them out
				if (GC.getGame().getGameTurn() - pLoopUnit->getGameTurnCreated() <= 3)
					continue;

				if (!pLoopUnit->canUseForAIOperation())
					continue;

				// Don't send out new non-oceanfaring ships when we can build oceanfaring ones
				if (bIsOceanFarer && (!pLoopUnit->CanStayInOcean() || pLoopUnit->isTerrainHalfMove(TERRAIN_OCEAN)))
					continue;

				int iDistance = m_pPlayer->GetCityDistanceInPlots( pLoopUnit->plot() );
				if (pLoopUnit->IsGainsXPFromScouting() || pLoopUnit->IsGainsYieldFromScoutingTimes100() || pLoopUnit->getNumExoticGoods() > 0)
					eligibleExplorers.push_back(make_pair(iDistance + 1000, pLoopUnit->GetID()));
				else
					eligibleExplorers.push_back(make_pair(iDistance, pLoopUnit->GetID()));
			}

			//choose the one who is farthest out
			if (!eligibleExplorers.empty())
			{
				std::stable_sort( eligibleExplorers.begin(), eligibleExplorers.end() );
				CvUnit* pNewExplorer = m_pPlayer->getUnit( eligibleExplorers.back().second );
				pNewExplorer->AI_setUnitAIType(UNITAI_EXPLORE_SEA);
				if(GC.getLogging() && GC.getAILogging())
					LogEconomyMessage(CvString::format("Creating new naval explorer (%s %d). Have %d, want %d.%d, candidates %d",
						pNewExplorer->getName().GetCString(), pNewExplorer->GetID(), iNumExploringUnits, iNumExplorersNeededTimes100 / 100, iNumExplorersNeededTimes100 % 100, eligibleExplorers.size()));
			}
		}
		else if(iNumExploringUnits * 100 > iNumExplorersNeededTimes100 + 50)
		{
			m_eNavalReconState = RECON_STATE_ENOUGH;

			// Return one boat to normal unit AI since have enough recon
			vector< pair<int, int> > eligibleExplorers; //distance / id (don't store pointers for stable sorting!)
			for (pLoopUnit = m_pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = m_pPlayer->nextUnit(&iUnitLoop))
			{
				if (pLoopUnit->AI_getUnitAIType() == UNITAI_EXPLORE_SEA && pLoopUnit->getUnitInfo().GetDefaultUnitAIType() != UNITAI_EXPLORE_SEA)
				{
					int iDistance = m_pPlayer->GetCityDistanceInPlots(pLoopUnit->plot());
					eligibleExplorers.push_back(make_pair(iDistance, pLoopUnit->GetID()));
				}
			}

			//choose the one who is closest
			if (!eligibleExplorers.empty())
			{
				std::stable_sort(eligibleExplorers.begin(), eligibleExplorers.end());
				CvUnit* pExplorer = m_pPlayer->getUnit(eligibleExplorers.front().second);

				pExplorer->AI_setUnitAIType(pExplorer->getUnitInfo().GetDefaultUnitAIType());
				if (GC.getLogging() && GC.getAILogging())
					LogEconomyMessage(CvString::format("Retiring naval explorer (%s %d). Have %d, want %d.%d, candidates %d",
						pExplorer->getName().GetCString(), pExplorer->GetID(), iNumExploringUnits, iNumExplorersNeededTimes100 / 100, iNumExplorersNeededTimes100 % 100, eligibleExplorers.size()));
			}
		}
		else
		{
			m_eNavalReconState = RECON_STATE_NEUTRAL;
		}
	}

	if (bIsCannotRecon)
	{
		m_eReconState = RECON_STATE_ENOUGH;
	}
	if (bIsCannotReconSea)
	{
		m_eNavalReconState = RECON_STATE_ENOUGH;
	}
}

/// Determine how many sites we have for archaeologists
void CvEconomicAI::DoAntiquitySites()
{
	int iNumSites = 0;
	int iNumSitesOwn = 0;
	int iNumHiddenSitesOwn = 0;
	int iNumSitesNeutral = 0;

	ResourceTypes eArtifactResourceType = static_cast<ResourceTypes>(GD_INT_GET(ARTIFACT_RESOURCE));
	ResourceTypes eHiddenArtifactResourceType = static_cast<ResourceTypes>(GD_INT_GET(HIDDEN_ARTIFACT_RESOURCE));

	for (int iPlotLoop = 0; iPlotLoop < GC.getMap().numPlots(); iPlotLoop++)
	{
		CvPlot* pPlot = GC.getMap().plotByIndexUnchecked(iPlotLoop);
		if (pPlot->isRevealed(m_pPlayer->getTeam()))
		{
			if (pPlot->getResourceType(m_pPlayer->getTeam()) == eArtifactResourceType ||
				pPlot->getResourceType(m_pPlayer->getTeam()) == eHiddenArtifactResourceType)
			{
				if (pPlot->getOwner() == m_pPlayer->GetID())
				{
					iNumSitesOwn++;
					if (pPlot->getResourceType(m_pPlayer->getTeam()) == eHiddenArtifactResourceType)
					{
						iNumHiddenSitesOwn++;
					}
				}
				else if (pPlot->getOwner() == NO_PLAYER)
				{
					iNumSitesNeutral++;
				}
				else
				{
					iNumSites++;
				}
			}
		}
	}

	m_iVisibleAntiquitySitesOwn =  iNumSitesOwn;
	m_iVisibleHiddenAntiquitySitesOwn = iNumHiddenSitesOwn;
	m_iVisibleAntiquitySitesNeutral = iNumSitesNeutral;
	m_iVisibleAntiquitySites = iNumSites;
}

void CvEconomicAI::DisbandMiscUnits()
{
	if (m_pPlayer->isMinorCiv())
	{
		int iUnitLoop = 0;
		for (CvUnit* pLoopUnit = m_pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = m_pPlayer->nextUnit(&iUnitLoop))
		{
			//disband missionaries, however we got them
			if (pLoopUnit->GetReligionData()->GetSpreadsLeft(pLoopUnit) > 0)
			{
				pLoopUnit->scrap();
				LogScrapUnit(pLoopUnit, 0, 0, -1, 0);
			}
		}
	}
}

/// Disband units that require aluminum if we want to build spaceship parts and don't have enough aluminum to do so
void CvEconomicAI::DisbandUnitsToFreeSpaceshipResources()
{
	// spaceship victory turned off?
	if (!GC.getGame().isVictoryValid((VictoryTypes)GC.getInfoTypeForString("VICTORY_SPACE_RACE", true)))
		return;

	if (!m_pPlayer->GetDiplomacyAI()->IsGoingForSpaceshipVictory() && !m_pPlayer->GetDiplomacyAI()->IsCloseToSpaceshipVictory())
		return;

	int iNumTotalAluminumNeededForSpaceship = m_pPlayer->GetNumAluminumStillNeededForSpaceship();
	int iNumTotalAluminumNeededForCoreCities = m_pPlayer->GetNumAluminumStillNeededForCoreCities();

	static ResourceTypes eAluminum = (ResourceTypes)GC.getInfoTypeForString("RESOURCE_ALUMINUM", true);
	int iNumAluminumWeNeed = max(0, iNumTotalAluminumNeededForSpaceship + iNumTotalAluminumNeededForCoreCities - m_pPlayer->getNumResourceAvailable(eAluminum, true));

	const vector<int>& vCoreCities = m_pPlayer->GetCoreCitiesForSpaceshipProduction();
	if (GC.getLogging() && GC.getAILogging())
	{
		CvString strLogString;
		strLogString.Format("");
		m_pPlayer->LogSpaceshipPlanMessage(strLogString);
		if (!vCoreCities.empty())
		{
			strLogString.Format("Core Cities: ");
			for (size_t i = 0; i < vCoreCities.size(); i++)
			{
				strLogString += m_pPlayer->getCity(vCoreCities[i])->getName();
				strLogString += ", ";
			}
		}
		m_pPlayer->LogSpaceshipPlanMessage(strLogString);
		strLogString.Format("Aluminum still needed for spaceship parts: %d. Aluminum still needed for core cities: %d. Currently available: %d", iNumTotalAluminumNeededForSpaceship, iNumTotalAluminumNeededForCoreCities, m_pPlayer->getNumResourceAvailable(eAluminum, true));
		m_pPlayer->LogSpaceshipPlanMessage(strLogString);
	}

	// todo: check for units currently in production and remove them from the queue before disbanding anything
	
	// create a weighted list of all units that require aluminum and that we could disband
	CvWeightedVector<int> vUnitsDisband;
	int iValue = 0;
	if (iNumAluminumWeNeed > 0)
	{
		int iUnitLoop = 0;
		for (CvUnit* pLoopUnit = m_pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = m_pPlayer->nextUnit(&iUnitLoop))
		{
			if (!pLoopUnit->canScrap())
				continue;

			CvUnitEntry* pkUnitInfo = GC.getUnitInfo(pLoopUnit->getUnitType());
			if (!pkUnitInfo)
				continue;

			if (pkUnitInfo->GetSpaceshipProject() != NO_PROJECT)
				continue;

			int iNumResourceInUnit = pkUnitInfo->GetResourceQuantityRequirement(eAluminum);
			if (iNumResourceInUnit > 0)
			{
				// value based on unit strength
				iValue = pkUnitInfo->GetPower() / iNumResourceInUnit;
				// higher value for units currently in an operation
				if (pLoopUnit->getArmyID() != -1)
				{
					iValue *= 3;
					iValue /= 2;
				}
				// higher value for units with many promotions
				iValue *= (100 + 20 * pLoopUnit->getLevel());
				iValue /= 100;
				vUnitsDisband.push_back(pLoopUnit->GetID(), iValue);
			}
		}

		if (!vUnitsDisband.empty())
		{
			// go through the list of units and disband the ones with the lowest value until we have enough aluminum
			vUnitsDisband.StableSortItems();
			for (int i = vUnitsDisband.size() - 1; i >= 0; i--)
			{
				CvUnit* pDisbandUnit = m_pPlayer->getUnit(vUnitsDisband.GetElement(i));
				int iNumUnitResources = GC.getUnitInfo(pDisbandUnit->getUnitType())->GetResourceQuantityRequirement(eAluminum);
				const CvString strDisbandName = pDisbandUnit->getName(); // scrap(false) deletes the unit
				pDisbandUnit->scrap(false);
				if (GC.getLogging() && GC.getAILogging())
				{
					CvString strLogString;
					strLogString.Format("Disbanding %s to get aluminum for spaceship. Aluminum available after disbanding: %d", strDisbandName.GetCString(), m_pPlayer->getNumResourceAvailable(eAluminum, true));
					m_pPlayer->LogSpaceshipPlanMessage(strLogString);
				}

				iNumAluminumWeNeed -= iNumUnitResources;
				if (iNumAluminumWeNeed <= 0)
				{
					return;
				}
			}
		}

		// still need aluminum? try to sell buildings with resource requirements
		if (iNumAluminumWeNeed > 0)
		{
			// sort cities by economic value, cities in which we want to build spaceship parts are extra valuable
			CvWeightedVector<CvCity*> vCityEconomicWeights;
			const vector<int>& vCitiesForSpaceshipParts = m_pPlayer->GetCoreCitiesForSpaceshipProduction();
			int iLoopCity = 0;
			for (CvCity* pLoopCity = m_pPlayer->firstCity(&iLoopCity); pLoopCity != NULL; pLoopCity = m_pPlayer->nextCity(&iLoopCity))
			{
				// can't sell anything in this city?
				if (pLoopCity->IsPuppet() || pLoopCity->IsResistance() || pLoopCity->getDamage() > 0 || pLoopCity->GetCityBuildings()->IsSoldBuildingThisTurn() || m_pPlayer->GetPlayerTraits()->IsNoAnnexing())
					continue;

				int iWeight = pLoopCity->getEconomicValue(m_pPlayer->GetID());
				if (pLoopCity->isProductionSpaceshipPart() || (!vCitiesForSpaceshipParts.empty() && std::find(vCitiesForSpaceshipParts.begin(), vCitiesForSpaceshipParts.end(), pLoopCity->GetID()) != vCitiesForSpaceshipParts.end()))
				{
					// make sure the core cities for spaceship production have the highest score
					iWeight *= 10;
				}
				vCityEconomicWeights.push_back(pLoopCity, max(0, iWeight));
			}
			if (!vCityEconomicWeights.empty())
			{
				vCityEconomicWeights.StableSortItems();
				// start selling buildings in the worst cities
				for (int i = vCityEconomicWeights.size() - 1; i >= 0; i--)
				{

					CvCity* pLoopCity = vCityEconomicWeights.GetElement(i);
					// if this is a core city, sell buildings only if we need them for spaceship parts
					if (pLoopCity->isProductionSpaceshipPart() || (!vCitiesForSpaceshipParts.empty() && std::find(vCitiesForSpaceshipParts.begin(), vCitiesForSpaceshipParts.end(), pLoopCity->GetID()) != vCitiesForSpaceshipParts.end()))
					{
						if (iNumAluminumWeNeed - iNumTotalAluminumNeededForCoreCities <= 0)
						{
							continue;
						}
					}
					BuildingTypes eBestBuilding = NO_BUILDING;
					int iNumAluminumInBuilding = 0;
					int iWorstRefund = INT_MAX;
					// sell the building with the lowest refund, which is probably the least important one
					for (int iBuildingLoop = 0; iBuildingLoop < GC.getNumBuildingInfos(); iBuildingLoop++)
					{
						const BuildingTypes eBuilding = static_cast<BuildingTypes>(iBuildingLoop);
						CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);

						if (pkBuildingInfo && pkBuildingInfo->GetResourceQuantityRequirement(eAluminum) > 0)
						{
							// Building in queue? Cancel it.
							if (pLoopCity->isBuildingInQueue(eBuilding))
							{
								eBestBuilding = eBuilding;
								iNumAluminumInBuilding = pkBuildingInfo->GetResourceQuantityRequirement(eAluminum);
								// canceling a building in queue is always better than selling an existing one, so don't consider other options anymore
								break;
							}
							// Has this Building
							if (pLoopCity->GetCityBuildings()->GetNumBuilding(eBuilding) > 0 && pLoopCity->GetCityBuildings()->IsBuildingSellable(*pkBuildingInfo))
							{
								int iRefund = pLoopCity->GetCityBuildings()->GetSellBuildingRefund(eBuilding);
								if (iRefund < iWorstRefund)
								{
									iWorstRefund = iRefund;
									eBestBuilding = eBuilding;
									iNumAluminumInBuilding = pkBuildingInfo->GetResourceQuantityRequirement(eAluminum);
								}
							}
						}
					}
					if (eBestBuilding != NO_BUILDING)
					{
						pLoopCity->isBuildingInQueue(eBestBuilding) ? pLoopCity->clearOrderQueue() : pLoopCity->GetCityBuildings()->DoSellBuilding(eBestBuilding);
						if (GC.getLogging() && GC.getAILogging())
						{
							CvString strLogString;
							strLogString.Format("Selling or canceling production of building %s in %s to get aluminum for spaceship. Aluminum available now: %d", GC.getBuildingInfo(eBestBuilding)->GetText(), pLoopCity->getName().GetCString(), m_pPlayer->getNumResourceAvailable(eAluminum, true));
							m_pPlayer->LogSpaceshipPlanMessage(strLogString);
						}
						iNumAluminumWeNeed -= iNumAluminumInBuilding;
						if (iNumAluminumWeNeed <= 0)
						{
							return;
						}
					}
				}
			}
		}
	}
}

void CvEconomicAI::DisbandUselessSettlers()
{
	//If we want settlers, don't disband.
	static EconomicAIStrategyTypes eNoMoreSettlers = (EconomicAIStrategyTypes) GC.getInfoTypeForString("ECONOMICAISTRATEGY_ENOUGH_EXPANSION");
	int iNumSettlers = m_pPlayer->GetNumUnitsWithUnitAI(UNITAI_SETTLE, true);
	int iNumCities = m_pPlayer->GetNumCitiesFounded();

	bool bNoMoreSettlers = m_pPlayer->GetEconomicAI()->IsUsingStrategy(eNoMoreSettlers);
	if(!bNoMoreSettlers)
	{
		return;
	}

	//two settlers are ok
	if (iNumSettlers <= 2)
	{
		return;
	}

	CvCity* pCapital = m_pPlayer->getCapitalCity();
	if(!pCapital)
	{
		return;
	}

	//Don't disband during the early game.
	if(iNumCities <= 4 && (GC.getGame().getGameTurn() <= 150))
	{
		return;
	}
	if (m_pPlayer->HaveGoodSettlePlot(-1) )
	{
		return;
	}

	CvUnit* pUnit = FindSettlerToScrap(false);
	if(!pUnit)
	{
		return;
	}

	pUnit->scrap();
	LogScrapUnit(pUnit, iNumSettlers, iNumCities, -1, 0);
}

CvUnit* CvEconomicAI::FindSettlerToScrap(bool bMayBeInOperation)
{
	// Look at map for loose workers
	int iUnitLoop = 0;
	for (CvUnit* pLoopUnit = m_pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = m_pPlayer->nextUnit(&iUnitLoop))
	{
		if (!pLoopUnit->canScrap())
			continue;

		if (pLoopUnit->getDomainType() == DOMAIN_LAND && pLoopUnit->isFound() && !pLoopUnit->IsFoundAbroad() && !pLoopUnit->IsCombatUnit() && !pLoopUnit->IsGreatPerson())
		{
			if (bMayBeInOperation || pLoopUnit->getArmyID() == -1)
				return pLoopUnit;
		}
	}

	return NULL;
}

void CvEconomicAI::DisbandUselessDiplomats()
{
	bool bIsMinor = m_pPlayer->isMinorCiv();
	bool bAnyCityStatesEver = GC.getGame().GetNumMinorCivsEver(false) > 0;
	bool bAnyCityStatesAlive = GC.getGame().GetNumMinorCivsAlive() > 0;
	if (!bIsMinor && bAnyCityStatesAlive)
		return;

	// Look at map for loose diplomats
	int iUnitLoop = 0;
	for (CvUnit* pLoopUnit = m_pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = m_pPlayer->nextUnit(&iUnitLoop))
	{
		if (!pLoopUnit->canScrap())
			continue;

		if (pLoopUnit->getUnitInfo().GetDefaultUnitAIType() == UNITAI_MESSENGER && (!bAnyCityStatesAlive || bIsMinor))
			pLoopUnit->scrap();
		else if (pLoopUnit->getUnitInfo().GetDefaultUnitAIType() == UNITAI_DIPLOMAT && (!bAnyCityStatesEver || bIsMinor))
			pLoopUnit->scrap();
	}
}

void CvEconomicAI::DisbandExtraWorkboats()
{
	int iNumWorkers = m_pPlayer->GetNumUnitsWithUnitAI(UNITAI_WORKER_SEA, true);
	int iNumCities = m_pPlayer->getNumCities();
	if(iNumWorkers <= 0)
		return;

	//If we want workers in any city, don't disband.
	static AICityStrategyTypes eWantWorkers = (AICityStrategyTypes) GC.getInfoTypeForString("AICITYSTRATEGY_NEED_NAVAL_TILE_IMPROVEMENT");
	int iLoopCity = 0;
	int iNumCitiesWithStrat = 0;
	CvCity* pLoopCity = NULL;
	for(pLoopCity = m_pPlayer->firstCity(&iLoopCity); pLoopCity != NULL; pLoopCity = m_pPlayer->nextCity(&iLoopCity))
	{
		if(eWantWorkers != NO_AICITYSTRATEGY)
		{
			if(pLoopCity->GetCityStrategyAI()->IsUsingCityStrategy(eWantWorkers))
			{
				iNumCitiesWithStrat++;
			}
		}
	}
	//# of cities needing workers greater than number of workers? don't disband.
	if(iNumCitiesWithStrat >= iNumWorkers)
	{
		return;
	}
	//Don't disband during the early game.
	if(m_pPlayer->GetNumCitiesFounded() < 4 && (GC.getGame().getGameTurn() <= 100))
	{
		return;
	}

	int iNumValidPlots = 0;
	int iNumUnimprovedPlots = 0;
	const PlotIndexContainer& aiPlots = m_pPlayer->GetPlots();
	// go through all the plots the player has under their control
	for (PlotIndexContainer::const_iterator it = aiPlots.begin(); it != aiPlots.end(); ++it)
	{
		CvPlot* pPlot = GC.getMap().plotByIndex(*it);
		if (!pPlot)
		{
			continue;
		}
		if(!pPlot->isWater() || !pPlot->isValidMovePlot(GetPlayer()->GetID()))
		{
			continue;
		}

		iNumValidPlots++;

		if(pPlot->getImprovementType() == NO_IMPROVEMENT && pPlot->getResourceType(GetPlayer()->getTeam()) != NO_RESOURCE)
		{
			iNumUnimprovedPlots++;
		}
	}

	if(iNumUnimprovedPlots > iNumWorkers)
	{
		return;
	}
	else if(iNumWorkers > iNumUnimprovedPlots)
	{
		m_iLastTurnWorkerDisbanded = GC.getGame().getGameTurn();

		CvUnit* pUnit = FindSeaWorkerToScrap();
		if(!pUnit)
		{
			return;
		}

		pUnit->scrap();
		LogScrapUnit(pUnit, iNumWorkers, iNumCities, iNumUnimprovedPlots, iNumValidPlots);
	}
}

CvUnit* CvEconomicAI::FindSeaWorkerToScrap()
{
	CvUnit* pLoopUnit = NULL;
	int iUnitLoop = 0;

	// Look at map for loose workers
	for(pLoopUnit = m_pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = m_pPlayer->nextUnit(&iUnitLoop))
	{
		if (!pLoopUnit->canScrap())
			continue;

		if (pLoopUnit->getDomainType() == DOMAIN_SEA && pLoopUnit->AI_getUnitAIType() == UNITAI_WORKER_SEA && !pLoopUnit->IsCombatUnit() && pLoopUnit->getSpecialUnitType() == NO_SPECIALUNIT)
		{
			return pLoopUnit;
		}
	}

	return NULL;
}

void CvEconomicAI::DisbandExtraArchaeologists(){
	int iNumSites = GC.getGame().GetNumArchaeologySites();
	double dMaxRatio = .5; //Ratio of archaeologists to sites
	int iNumArchaeologists = m_pPlayer->GetNumUnitsWithUnitAI(UNITAI_ARCHAEOLOGIST, true);
	if(iNumArchaeologists <= 0)
		return; 

	static PolicyTypes eExpFinisher = (PolicyTypes) GC.getInfoTypeForString("POLICY_EXPLORATION_FINISHER", true /*bHideAssert*/);
	if (eExpFinisher != NO_POLICY)	
	{
		if (m_pPlayer->GetPlayerPolicies()->HasPolicy(eExpFinisher))
		{
			iNumSites += GC.getGame().GetNumHiddenArchaeologySites();
		}
	}
	
	CvUnit* pUnit = NULL;
	UnitTypes eArch = m_pPlayer->GetSpecificUnitType("UNITCLASS_ARCHAEOLOGIST", true);

	if (eArch == NO_UNIT)
		return;

	if ((double)iNumSites * dMaxRatio + 1 < iNumArchaeologists ){
		pUnit = FindArchaeologistToScrap();
	
		if(!pUnit)
		{
			return;
		}
	
		pUnit->scrap();
		LogScrapUnit(pUnit, iNumArchaeologists, iNumSites, 0, 0);
	}
}

void CvEconomicAI::DisbandExtraWorkers()
{
	int iNumWorkers = m_pPlayer->GetNumUnitsWithUnitAI(UNITAI_WORKER, true);
	if (iNumWorkers <= 1)
		return;

	//Don't disband during the early game.
	if (m_pPlayer->GetNumCitiesFounded() < 4 && GC.getGame().getGameTurn() <= 100)
		return;

	int iNumCities = m_pPlayer->getNumCities();

	int iWorstCaseWorkerPerCityRatio = 25; // one worker for four cities
	int iCurrentWorkerPerCityRatio = (100 * iNumWorkers) / max(1, iNumCities);
	if (iCurrentWorkerPerCityRatio <= iWorstCaseWorkerPerCityRatio)
		return;

	int iNumValidPlots = 0;
	int iNumImprovedPlots = 0;
	const PlotIndexContainer& aiPlots = m_pPlayer->GetPlots();
	// go through all the plots the player has under their control
	for (PlotIndexContainer::const_iterator it = aiPlots.begin(); it != aiPlots.end(); ++it)
	{
		CvPlot* pPlot = GC.getMap().plotByIndex(*it);
		if (!pPlot)
			continue;

		if (pPlot->isWater() || !pPlot->isValidMovePlot(m_pPlayer->GetID()) || pPlot->isCity())
			continue;

		iNumValidPlots++;

		if (pPlot->getImprovementType() != NO_IMPROVEMENT && !pPlot->IsImprovementPillaged())
			iNumImprovedPlots++;
	}

	if (iNumValidPlots == 0)
		return;

	int iImprovedPlotsRatio = (100 * iNumImprovedPlots) / iNumValidPlots;
	if (iImprovedPlotsRatio <= 66)
		return;

	// How many idle workers do we have?
	int iIdleWorkers = 0;
	const UnitTypes eWorker = m_pPlayer->GetSpecificUnitType("UNITCLASS_WORKER");

	int iLoopUnit = 0;
	for (CvUnit* pLoopUnit = m_pPlayer->firstUnit(&iLoopUnit); pLoopUnit != NULL; pLoopUnit = m_pPlayer->nextUnit(&iLoopUnit))
	{
		if (pLoopUnit->getDomainType() == DOMAIN_LAND && pLoopUnit->getUnitType() == eWorker && !pLoopUnit->IsCombatUnit() && pLoopUnit->getSpecialUnitType() == NO_SPECIALUNIT)
		{
			CvPlot* pUnitPlot = pLoopUnit->plot();
			if (pUnitPlot && pUnitPlot->isCity())
				iIdleWorkers++;
		}
	}

	// If we have more than one idle worker per city, start disbanding
	if (iIdleWorkers <= iNumCities)
		return;

	CvUnit* pUnit = FindWorkerToScrap();
	if (!pUnit)
		return;

	m_iLastTurnWorkerDisbanded = GC.getGame().getGameTurn();

	pUnit->scrap();
	LogScrapUnit(pUnit, iNumWorkers, iNumCities, iNumImprovedPlots, iNumValidPlots);
}

// Check for very long obsolete units that didn't get an upgrade (usual suspects are triremes and warriors)
void CvEconomicAI::DisbandLongObsoleteUnits()
{
	int iLoop = 0;
	// Treat information era as atomic for this checking.
	int playerCurrentEra = min(6,(int)m_pPlayer->GetCurrentEra());

	// Loop through our units
	for(CvUnit* pUnit = m_pPlayer->firstUnit(&iLoop); pUnit != NULL; pUnit = m_pPlayer->nextUnit(&iLoop))
	{
		int ArmyId = pUnit->getArmyID();
		if (ArmyId != -1)
		{
			CvArmyAI* pThisArmy = m_pPlayer->getArmyAI(ArmyId);
			if (pThisArmy)
				if ((pThisArmy->GetArmyAIState() == ARMYAISTATE_MOVING_TO_DESTINATION) || (pThisArmy->GetArmyAIState() == ARMYAISTATE_AT_DESTINATION))
					continue;
		}

		// The unit must have an upgrade option, if not, then we don't care about this (includes workers, settlers, explorers)
		UnitTypes eUpgradeUnitType = pUnit->GetUpgradeUnitType();

		//Fixed for settlers for advanced start.
		if(eUpgradeUnitType != NO_UNIT && !pUnit->isFound())
		{
			// Check out unit era based on the prerequirement tech, defaults at ancient era.
			int unitEra = 0;
			UnitTypes currentUnitType = pUnit->getUnitType();
			TechTypes ePrereqTech = (TechTypes)GC.getUnitInfo(currentUnitType)->GetPrereqAndTech();

			if (ePrereqTech != NO_TECH)
			{
				CvTechEntry* pkTechInfo = GC.getTechInfo(ePrereqTech);
				if (pkTechInfo)
				{
					unitEra = pkTechInfo->GetEra();
				}
			}

			// Too much era difference for that unit, lets scrap it.
			if ((playerCurrentEra - unitEra) > 2)
			{
				if(GC.getLogging() && GC.getAILogging())
				{
					CvString strLogString;
					strLogString.Format("Disbanding long obsolete unit. %s, X: %d, Y: %d", pUnit->getName().GetCString(), pUnit->getX(), pUnit->getY());
					m_pPlayer->GetHomelandAI()->LogHomelandMessage(strLogString);
				}

				pUnit->scrap();
				// Only one unit scrap per turn.
				return;
			}
		}
	}
}

void CvEconomicAI::AddPlotToExplorePlots(const CvPlot* pPlot)
{
	if (!pPlot)
		return;

	InitiateExplorePlot(pPlot);

	if (pPlot->isAdjacentRevealed(m_pPlayer->getTeam()))
		UpdateNearbyExplorePlots(pPlot, -1);

	for (int iI = RING0_PLOTS; iI < RING1_PLOTS; iI++)
	{
		CvPlot* pAdjacentPlot = iterateRingPlots(pPlot, iI);
		if (!pAdjacentPlot)
			continue;

		if (pAdjacentPlot->isRevealed(m_pPlayer->getTeam()))
			continue;

		bool bAdjacentRevealed = false;

		for (int iJ = RING0_PLOTS; iJ < RING1_PLOTS; iJ++)
		{
			CvPlot* pAdjacentAdjacentPlot = iterateRingPlots(pAdjacentPlot, iJ);
			if (!pAdjacentAdjacentPlot)
				continue;

			if (pAdjacentAdjacentPlot == pPlot)
				continue;

			if (pAdjacentAdjacentPlot->isRevealed(m_pPlayer->getTeam()))
			{
				bAdjacentRevealed = true;
				break;
			}
		}

		if (!bAdjacentRevealed)
			UpdateNearbyExplorePlots(pAdjacentPlot, 1, pPlot);
	}
}

void CvEconomicAI::UpdateNearbyExplorePlots(const CvPlot* pPlot, int iChange, const CvPlot* pIgnorePlot)
{
	iChange *= GetPlotExploreMultiplier(pPlot);

	for (int iRange = 1; iRange <= 3; iRange++)
	{
		// This reference is valid only until the next GetPlotsAtRangeX query, so consume it before the loop advances.
		const std::vector<CvPlot*>& pPlotsToCheck = GC.getMap().GetPlotsAtRangeX(pPlot, iRange, false, true);
		for (std::vector<CvPlot*>::const_iterator it = pPlotsToCheck.begin(); it != pPlotsToCheck.end(); ++it)
		{
			CvPlot* pNearbyPlot = *it;

			if (!pNearbyPlot || pNearbyPlot == pIgnorePlot)
				continue;

			if (!pNearbyPlot->isRevealed(m_pPlayer->getTeam()))
				continue;

			if (!pNearbyPlot->isWater())
				m_vPlotsToExploreLand.ChangeValue(pNearbyPlot->GetPlotIndex(), iRange, iChange);
			else if (pNearbyPlot->isShallowWater())
				m_vPlotsToExploreCoast.ChangeValue(pNearbyPlot->GetPlotIndex(), iRange, iChange);
			else
				m_vPlotsToExploreOcean.ChangeValue(pNearbyPlot->GetPlotIndex(), iRange, iChange);
		}
	}
}

void CvEconomicAI::InitiateExplorePlot(const CvPlot* pPlot)
{
	CvPlot* pNearbyPlot;

	int iPlotIndex = pPlot->GetPlotIndex();

	for (int iRange = 1; iRange <= 3; iRange++)
	{
		// This reference is valid only until the next GetPlotsAtRangeX query, so consume it before the loop advances.
		const std::vector<CvPlot*>& pPlotsToCheck = GC.getMap().GetPlotsAtRangeX(pPlot, iRange, true, true);
		for (std::vector<CvPlot*>::const_iterator it = pPlotsToCheck.begin(); it != pPlotsToCheck.end(); ++it)
		{
			pNearbyPlot = *it;

			if (!pNearbyPlot)
				continue;

			if (pNearbyPlot->isRevealed(m_pPlayer->getTeam()))
				continue;

			if (iRange > 1 && !pNearbyPlot->isAdjacentRevealed(m_pPlayer->getTeam()))
				continue;

			if (!pPlot->isWater())
				m_vPlotsToExploreLand.ChangeValue(iPlotIndex, iRange, GetPlotExploreMultiplier(pNearbyPlot));
			else if (pPlot->isShallowWater())
				m_vPlotsToExploreCoast.ChangeValue(iPlotIndex, iRange, GetPlotExploreMultiplier(pNearbyPlot));
			else
				m_vPlotsToExploreOcean.ChangeValue(iPlotIndex, iRange, GetPlotExploreMultiplier(pNearbyPlot));
		}
	}
}

void CvEconomicAI::UpdateExplorePlotLoS(const CvPlot* pPlot, int iRange, const vector<CvPlot*>& oldVisiblePlots, const vector<CvPlot*>& newVisiblePlots)
{
	if (!pPlot->isRevealed(m_pPlayer->getTeam()))
		return;

	int iPlotIndex = pPlot->GetPlotIndex();

	for (size_t i = 0; i < oldVisiblePlots.size(); i++)
	{
		CvPlot* pOldVisiblePlot = oldVisiblePlots[i];
		if (!pOldVisiblePlot || pOldVisiblePlot->isRevealed(m_pPlayer->getTeam()))
			continue;

		if (std::find(newVisiblePlots.begin(), newVisiblePlots.end(), pOldVisiblePlot) != newVisiblePlots.end())
			continue;

		if (!pPlot->isWater())
			m_vPlotsToExploreLand.ChangeValue(iPlotIndex, iRange, -GetPlotExploreMultiplier(pOldVisiblePlot));
		else if (pPlot->isShallowWater())
			m_vPlotsToExploreCoast.ChangeValue(iPlotIndex, iRange, -GetPlotExploreMultiplier(pOldVisiblePlot));
		else
			m_vPlotsToExploreOcean.ChangeValue(iPlotIndex, iRange, -GetPlotExploreMultiplier(pOldVisiblePlot));
	}

	for (size_t i = 0; i < newVisiblePlots.size(); i++)
	{
		CvPlot* pNewVisiblePlot = newVisiblePlots[i];
		if (!pNewVisiblePlot || pNewVisiblePlot->isRevealed(m_pPlayer->getTeam()))
			continue;

		if (std::find(oldVisiblePlots.begin(), oldVisiblePlots.end(), pNewVisiblePlot) != oldVisiblePlots.end())
			continue;

		if (!pPlot->isWater())
			m_vPlotsToExploreLand.ChangeValue(iPlotIndex, iRange, GetPlotExploreMultiplier(pNewVisiblePlot));
		else if (pPlot->isShallowWater())
			m_vPlotsToExploreCoast.ChangeValue(iPlotIndex, iRange, GetPlotExploreMultiplier(pNewVisiblePlot));
		else
			m_vPlotsToExploreOcean.ChangeValue(iPlotIndex, iRange, GetPlotExploreMultiplier(pNewVisiblePlot));
	}
}

int CvEconomicAI::GetExploreValue(const CvPlot* pPlot, int iRange)
{
	int iRet = 0;
	if (!pPlot->isWater())
		iRet = m_vPlotsToExploreLand.GetValue(pPlot->GetPlotIndex(), iRange);
	
	else if (pPlot->isShallowWater())
		iRet = m_vPlotsToExploreCoast.GetValue(pPlot->GetPlotIndex(), iRange);
	else
		iRet = m_vPlotsToExploreOcean.GetValue(pPlot->GetPlotIndex(), iRange);

	if (iRet > 0)
	{
		iRet += EconomicAIHelpers::GetExtraExploreValue(pPlot, iRange, m_pPlayer->getTeam());
	}

	return iRet;
}

CvUnit* CvEconomicAI::FindWorkerToScrap()
{
	CvUnit* pLoopUnit = NULL;
	int iUnitLoop = 0;
	int iBestUnitValue = 0;
	CvUnit* pBestUnit = NULL;
	// Look at map for loose workers
	for(pLoopUnit = m_pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = m_pPlayer->nextUnit(&iUnitLoop))
	{
		UnitTypes eWorker = m_pPlayer->GetSpecificUnitType("UNITCLASS_WORKER");

		if(pLoopUnit->getDomainType() == DOMAIN_LAND && pLoopUnit->getUnitType() == eWorker && !pLoopUnit->IsCombatUnit() && pLoopUnit->getSpecialUnitType() == NO_SPECIALUNIT)
		{
			int WorkRateMod = 100 - pLoopUnit->GetWorkRateMod();
			if (WorkRateMod < 100 && WorkRateMod > 0)
			{
				if (WorkRateMod > iBestUnitValue)
				{
					iBestUnitValue = WorkRateMod;
					pBestUnit = pLoopUnit;
				}
			}
		}
	}

	if (pBestUnit == NULL)
	{
		for (pLoopUnit = m_pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = m_pPlayer->nextUnit(&iUnitLoop))
		{
			if (!pLoopUnit->canScrap())
				continue;

			UnitTypes eWorker = m_pPlayer->GetSpecificUnitType("UNITCLASS_WORKER");

			if (pLoopUnit->getDomainType() == DOMAIN_LAND && pLoopUnit->getUnitType() == eWorker && !pLoopUnit->IsCombatUnit() && pLoopUnit->getSpecialUnitType() == NO_SPECIALUNIT)
			{
				return pLoopUnit;
			}
		}
	}

	return pBestUnit;
}

CvUnit* CvEconomicAI::FindArchaeologistToScrap()
{
	CvUnit* pLoopUnit = NULL;
	int iUnitLoop = 0;

	// Look at map for loose archaeologists
	for(pLoopUnit = m_pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = m_pPlayer->nextUnit(&iUnitLoop))
	{
		if (!pLoopUnit->canScrap())
			continue;

		UnitTypes eArch = m_pPlayer->GetSpecificUnitType("UNITCLASS_ARCHAEOLOGIST");

		if(pLoopUnit->getUnitType() == eArch)
		{
			return pLoopUnit;
		}
	}

	return NULL;
}

/// Log that a strategy is being turned on or off
void CvEconomicAI::LogStrategy(EconomicAIStrategyTypes eStrategy, bool bValue)
{
	if(GC.getLogging() && GC.getAILogging())
	{
		// Find the name of this civ and city
		CvString playerName = GetPlayer()->getCivilizationShortDescription();

		// Open the log file
		CvString strLogName = "FlavorAILog.csv";
		if(GC.getPlayerAndCityAILogSplit())
		{
			strLogName = "FlavorAILog_" + playerName + ".csv";
		}

		FILogFile* pLog = LOGFILEMGR.GetLog(strLogName, FILogFile::kDontTimeStamp);

		// Get the leading info for this line
		CvString strBaseString;
		strBaseString.Format("%03d, ", GC.getGame().getElapsedGameTurns());
		strBaseString += playerName + ", ";

		CvString strOutBuf = strBaseString;

		// Strategy Info
		CvEconomicAIStrategyXMLEntry* pEconomicAIStrategyEntry = GC.getEconomicAIStrategyInfo(eStrategy);
		if(pEconomicAIStrategyEntry != NULL)
		{
			CvString strTemp;
			strTemp.Format("%s, %d", pEconomicAIStrategyEntry->GetType(), bValue);
			strOutBuf += strTemp;
		}

		pLog->Msg(strOutBuf);

		// Also - write to Other Logs, so that we know what the player is doing in there as well

		if(GC.getPlayerAndCityAILogSplit())
		{
			strLogName = "TechAILog_" + playerName + ".csv";
			pLog = LOGFILEMGR.GetLog(strLogName, FILogFile::kDontTimeStamp);
			pLog->Msg(strOutBuf);

			CvString cityName;

			CvCity* pLoopCity = NULL;
			int iLoop = 0;

			for(pLoopCity = GetPlayer()->firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GetPlayer()->nextCity(&iLoop))
			{
				cityName = pLoopCity->getName();
				strLogName = "CityStrategyAILog_" + playerName + "_" + cityName + ".csv";
				pLog = LOGFILEMGR.GetLog(strLogName, FILogFile::kDontTimeStamp);
				pLog->Msg(strOutBuf);
			}
		}
		else
		{
			pLog = LOGFILEMGR.GetLog("CityStrategyAILog.csv", FILogFile::kDontTimeStamp);
			pLog->Msg(strOutBuf);
			pLog = LOGFILEMGR.GetLog("TechAILog.csv", FILogFile::kDontTimeStamp);
			pLog->Msg(strOutBuf);
		}
	}
}

/// Log that a unit is disbanded
void CvEconomicAI::LogScrapUnit(CvUnit* pUnit, int iNumWorkers, int iNumCities, int iNumImprovedPlots, int iNumValidPlots)
{
	if(!GC.getLogging() || !GC.getAILogging())
	{
		return;
	}

	CvString strLogString;
	strLogString.Format("Disbanding %s, X: %d, Y: %d, iNumWorkers: %d, iNumCities: %d, improved/valid plots: %d/%d", pUnit->getName().GetCString(), pUnit->getX(), pUnit->getY(), iNumWorkers, iNumCities, iNumImprovedPlots, iNumValidPlots);
	m_pPlayer->GetHomelandAI()->LogHomelandMessage(strLogString);
}

///
template<typename PurchaseRequest, typename Visitor>
void CvPurchaseRequest::Serialize(PurchaseRequest& purchaseRequest, Visitor& visitor)
{
	visitor(purchaseRequest.m_eType);
	visitor(purchaseRequest.m_iAmount);
	visitor(purchaseRequest.m_iPriority);
}

FDataStream& operator<<(FDataStream& saveTo, const CvPurchaseRequest& readFrom)
{
	CvStreamSaveVisitor serialVisitor(saveTo);
	CvPurchaseRequest::Serialize(readFrom, serialVisitor);
	return saveTo;
}

FDataStream& operator>>(FDataStream& loadFrom, CvPurchaseRequest& writeTo)
{
	CvStreamLoadVisitor serialVisitor(loadFrom);
	CvPurchaseRequest::Serialize(writeTo, serialVisitor);
	return loadFrom;
}


void CvExplorationPlotSet::ChangeValue(int iPlotIndex, int iRange, int iChange)
{
	ASSERT(iRange >= 1 && iRange <= 3, "Exploration plot update not valid for range <1 or >3");

	ExploreEntry& entry = m_aValues[iPlotIndex];

	entry.value[iRange - 1] += iChange;

	if (entry.value[0] == 0 && entry.value[1] == 0 && entry.value[2] == 0)
		m_aValues.erase(iPlotIndex);
}

int CvExplorationPlotSet::GetValue(int iPlotIndex, int iRange) const
{
	std::tr1::unordered_map<int, ExploreEntry>::const_iterator it = m_aValues.find(iPlotIndex);

	if (it == m_aValues.end())
		return 0;

	int iRet = 0;

	if (iRange >= 1)
		iRet += it->second.value[0];
	if (iRange >= 2)
		iRet += it->second.value[1];
	if (iRange >= 3)
		iRet += it->second.value[2];

	return iRet;
}

template<typename T, typename Visitor>
void CvExplorationPlotSet::Serialize(T& explorationPlot, Visitor& visitor)
{
	visitor(explorationPlot.m_aValues);
}

FDataStream& operator<<(FDataStream& saveTo, const CvExplorationPlotSet& readFrom)
{
	CvStreamSaveVisitor serialVisitor(saveTo);
	CvExplorationPlotSet::Serialize(readFrom, serialVisitor);
	return saveTo;
}

FDataStream& operator>>(FDataStream& loadFrom, CvExplorationPlotSet& writeTo)
{
	CvStreamLoadVisitor serialVisitor(loadFrom);
	CvExplorationPlotSet::Serialize(writeTo, serialVisitor);
	return loadFrom;
}

FDataStream& operator<<(FDataStream& saveTo, const CvExplorationPlotSet::ExploreEntry& entry)
{
	saveTo << entry.value[0];
	saveTo << entry.value[1];
	saveTo << entry.value[2];
	return saveTo;
}

FDataStream& operator>>(FDataStream& loadFrom, CvExplorationPlotSet::ExploreEntry& entry)
{
	loadFrom >> entry.value[0];
	loadFrom >> entry.value[1];
	loadFrom >> entry.value[2];
	return loadFrom;
}

// NON-MEMBER FUNCTIONS
//
// These are functions that do not need access to the internals of the CvEconomicAI class.
// Keep them as non-member functions to:
// a) simplify the class (improving encapsulation, reducing coupling)
// b) allow their general use by other classes

// Figure out what the WeightThreshold Mod should be by looking at the Flavors for this player & the Strategy
int EconomicAIHelpers::GetWeightThresholdModifier(EconomicAIStrategyTypes eStrategy, CvPlayer* pPlayer)
{
	int iWeightThresholdModifier = 0;

	// Look at all Flavors for the Player & this Strategy
	for(int iFlavorLoop = 0; iFlavorLoop < GC.getNumFlavorTypes(); iFlavorLoop++)
	{
		FlavorTypes eFlavor = (FlavorTypes) iFlavorLoop;
		int iPersonalityFlavor = pPlayer->GetFlavorManager()->GetPersonalityIndividualFlavor(eFlavor);
		int iStrategyFlavorMod = pPlayer->GetEconomicAI()->GetEconomicAIStrategies()->GetEntry(eStrategy)->GetPersonalityFlavorThresholdMod(eFlavor);

		iWeightThresholdModifier += (iPersonalityFlavor * iStrategyFlavorMod);
	}

	return iWeightThresholdModifier;
}

/// "Need Recon" Player Strategy: chosen by the DoRecon() function
bool EconomicAIHelpers::IsTestStrategy_NeedRecon(EconomicAIStrategyTypes eStrategy, CvPlayer* pPlayer)
{
	if (CannotMinorCiv(pPlayer,eStrategy))
	{
		return false;
	}
	// Never desperate for explorers if we are at war
	static MilitaryAIStrategyTypes eStrategyAtWar = (MilitaryAIStrategyTypes) GC.getInfoTypeForString("MILITARYAISTRATEGY_AT_WAR");
	if(pPlayer->GetMilitaryAI()->IsUsingStrategy(eStrategyAtWar))
	{
		return false;
	}

	return (pPlayer->GetEconomicAI()->GetReconState() == RECON_STATE_NEEDED);
}

/// "Enough Recon" Player Strategy: chosen by the DoRecon() function
bool EconomicAIHelpers::IsTestStrategy_EnoughRecon(CvPlayer* pPlayer)
{
	return (pPlayer->GetEconomicAI()->GetReconState() == RECON_STATE_ENOUGH);
}

/// "Really Need Recon Sea" Player Strategy: If we could theoretically start exploring other continents but we don't have any appropriate ship...
bool EconomicAIHelpers::IsTestStrategy_ReallyNeedReconSea(CvPlayer* pPlayer)
{
	if(pPlayer->GetEconomicAI()->GetNavalReconState() == RECON_STATE_NEEDED)
	{
		if(pPlayer->CanCrossOcean())  // get a caravel out there NOW!
		{
			CvUnit* pLoopUnit = NULL;
			CvCity* pLoopCity = NULL;
			int iLoop = 0;

			// Current Units
			for(pLoopUnit = pPlayer->firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = pPlayer->nextUnit(&iLoop))
			{
				if(pLoopUnit->AI_getUnitAIType() == UNITAI_EXPLORE_SEA && !pLoopUnit->isTerrainImpassable(TERRAIN_OCEAN))
				{
					return false;
				}
			}

			// Figure out which Promotion is the one which makes a unit not cross oceans
			PromotionTypes eOceanImpassablePromotion = NO_PROMOTION;
			for(int iI = 0; iI < GC.getNumPromotionInfos(); iI++)
			{
				const PromotionTypes eLoopPromotion = static_cast<PromotionTypes>(iI);
				CvPromotionEntry* pkPromotionInfo = GC.getPromotionInfo(eLoopPromotion);
				if(pkPromotionInfo)
				{
					if(pkPromotionInfo->GetTerrainImpassable(TERRAIN_OCEAN) && pkPromotionInfo->GetTerrainPassableTech(TERRAIN_OCEAN) == -1)
					{
						eOceanImpassablePromotion = eLoopPromotion;
						break;
					}
				}
			}

			// Units being trained now
			for(pLoopCity = pPlayer->firstCity(&iLoop); pLoopCity != NULL; pLoopCity = pPlayer->nextCity(&iLoop))
			{
				if(pLoopCity->isProductionUnit())
				{
					CvUnitEntry* pkUnitEntry = GC.getUnitInfo(pLoopCity->getProductionUnit());
					if(pkUnitEntry)
					{
						if(pkUnitEntry->GetDomainType() == DOMAIN_SEA && pkUnitEntry->GetDefaultUnitAIType() == UNITAI_EXPLORE_SEA)
						{
							if(!pkUnitEntry->GetFreePromotions(eOceanImpassablePromotion))
							{
								return false;
							}
						}
					}
				}
			}
			return true;
		}
		else if(pPlayer->CanEmbark())  // get a trireme out there NOW!
		{
			int iLoop = 0;

			// Current Units
			for(CvUnit* pLoopUnit = pPlayer->firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = pPlayer->nextUnit(&iLoop))
			{
				if(pLoopUnit->AI_getUnitAIType() == UNITAI_EXPLORE_SEA)
				{
					return false;
				}
			}

			// Units being trained now
			for(CvCity* pLoopCity = pPlayer->firstCity(&iLoop); pLoopCity != NULL; pLoopCity = pPlayer->nextCity(&iLoop))
			{
				if(pLoopCity->isProductionUnit())
				{
					CvUnitEntry* pkUnitEntry = GC.getUnitInfo(pLoopCity->getProductionUnit());
					if(pkUnitEntry)
					{
						if(pkUnitEntry->GetDomainType() == DOMAIN_SEA && pkUnitEntry->GetDefaultUnitAIType() == UNITAI_EXPLORE_SEA)
						{
							return false;
						}
					}
				}
			}
			return true;
		}
	}

	return false;
}

/// "Need Recon Sea" Player Strategy: chosen by the DoRecon() function
bool EconomicAIHelpers::IsTestStrategy_NeedReconSea(EconomicAIStrategyTypes eStrategy, CvPlayer* pPlayer)
{
	if (CannotMinorCiv(pPlayer, eStrategy))
	{
		return false;
	}
	// Never desperate for explorers if we are at war
	static MilitaryAIStrategyTypes eStrategyAtWar = (MilitaryAIStrategyTypes) GC.getInfoTypeForString("MILITARYAISTRATEGY_LOSING_WARS");
	if(pPlayer->GetMilitaryAI()->IsUsingStrategy(eStrategyAtWar))
	{
		return false;
	}

	return (pPlayer->GetEconomicAI()->GetNavalReconState() == RECON_STATE_NEEDED);
}

/// "Enough Recon Sea" Player Strategy: chosen by the DoRecon() function
bool EconomicAIHelpers::IsTestStrategy_EnoughReconSea(CvPlayer* pPlayer)
{
	// Never desperate for explorers if we are at war
	static MilitaryAIStrategyTypes eStrategyAtWar = (MilitaryAIStrategyTypes) GC.getInfoTypeForString("MILITARYAISTRATEGY_LOSING_WARS");
	if(pPlayer->GetMilitaryAI()->IsUsingStrategy(eStrategyAtWar))
	{
		return true;
	}

	return (pPlayer->GetEconomicAI()->GetNavalReconState() == RECON_STATE_ENOUGH);
}

/// "Developing Religion" Player Strategy: planning to create and spread religion
bool EconomicAIHelpers::IsTestStrategy_DevelopingReligion(CvPlayer* pPlayer)
{
	if(pPlayer->isHuman(ISHUMAN_AI_ECONOMY))
	{
		return false;
	}

	// Always true if we've already created a religion
	CvGameReligions* pReligions = GC.getGame().GetGameReligions();
	if(pPlayer->GetReligions()->OwnsReligion())
	{
		return true;
	}

	// Also true if created a pantheon and there are religions left to create
	if(pReligions->HasCreatedPantheon(pPlayer->GetID()))
	{
		if (pReligions->GetNumReligionsStillToFound() > 0 || pPlayer->GetPlayerTraits()->IsAlwaysReligion())
		{
			return true;
		}
	}

	return false;
}

/// "Tech Leader" player strategy: if the player is a leader technologically, they should build espionage buildings to slow stealing
bool EconomicAIHelpers::IsTestStrategy_TechLeader(CvPlayer* pPlayer)
{
	if (pPlayer->isHuman(ISHUMAN_AI_ECONOMY))
	{
		return false;
	}

	// don't evaluate if espionage hasn't started yet
	if (pPlayer->GetEspionageAI()->m_iTurnEspionageStarted == -1)
	{
		return false;
	}

	int iMyTechNum = GET_TEAM(pPlayer->getTeam()).GetTeamTechs()->GetNumTechsKnown();

	int iNumOtherPlayers = 0;
	int iNumPlayersAheadInTech = 0;
	for(uint ui = 0; ui < MAX_MAJOR_CIVS; ui++)
	{
		PlayerTypes ePlayer = (PlayerTypes)ui;
		if(!GET_PLAYER(ePlayer).isAlive())
		{
			continue;
		}

		if (ePlayer == pPlayer->GetID())
		{
			continue;
		}

		iNumOtherPlayers++;
		int iNumTechs = GET_TEAM(GET_PLAYER(ePlayer).getTeam()).GetTeamTechs()->GetNumTechsKnown();
		if (iNumTechs > iMyTechNum)
		{
			iNumPlayersAheadInTech++;
		}
	}

	if (iNumOtherPlayers > 0)
	{
		FlavorTypes eFlavorEspionage = NO_FLAVOR;
		for (int iFlavor = 0; iFlavor < GC.getNumFlavorTypes(); iFlavor++)
		{
			FlavorTypes eFlavor = (FlavorTypes)iFlavor;
			if (GC.getFlavorTypes(eFlavor) == "FLAVOR_ESPIONAGE")
			{
				eFlavorEspionage = eFlavor;
			}
		}
		PRECONDITION(eFlavorEspionage != NO_FLAVOR, "Could not find espionage flavor!");

		float fRatio = iNumPlayersAheadInTech / (float)iNumOtherPlayers;
		float fCutOff = (0.05f * pPlayer->GetFlavorManager()->GetPersonalityIndividualFlavor(eFlavorEspionage));

		return fRatio < fCutOff;
	}
	else
	{
		return false;
	}
}

/// "Early Expansion" Player Strategy: An early Strategy simply designed to get player up to 3 Cities quickly.
/// This should be run every turn because it is used in garrison logic and we need to react quickly
bool EconomicAIHelpers::IsTestStrategy_EarlyExpansion(EconomicAIStrategyTypes eStrategy, CvPlayer* pPlayer)
{
	if (CannotMinorCiv(pPlayer, eStrategy))
		return false;

	if (pPlayer->isHuman(ISHUMAN_MECHANICS) && GC.getGame().isOption(GAMEOPTION_ONE_CITY_CHALLENGE))
		return false;

	if(pPlayer->IsEmpireUnhappy())
		return false;

	//we do not want to lose time for building our settlers even if we haven't explored yet
	if (pPlayer->GetNumCitiesFounded() < 3)
		return true;

	//midgame depends on the map sitation ...
	PlayerProximityTypes closestNeighborProximity = NO_PLAYER_PROXIMITY;
	for (int i = 0; i < MAX_MAJOR_CIVS; i++)
	{
		CvPlayer& other = GET_PLAYER((PlayerTypes)i);
		if (pPlayer->getTeam() == other.getTeam())
			continue;
		//continue expanding if our military is good enough
		if (pPlayer->GetDiplomacyAI()->GetMilitaryStrengthComparedToUs(other.GetID()) <= STRENGTH_AVERAGE)
			continue;
		PlayerProximityTypes p = pPlayer->GetProximityToPlayer(other.GetID());
		if (p > closestNeighborProximity)
			closestNeighborProximity = p;
	}
	if (closestNeighborProximity >= PLAYER_PROXIMITY_NEIGHBORS)
		return false;

	//never in late game
	if (GC.getGame().getElapsedGameTurns() > 169)
		return false;

	//do this check as late as possible, it can be expensive
	CvPlot* pSettlePlot = pPlayer->GetBestSettlePlot(NULL);
	if (!pSettlePlot)
		return false;

	//as long as it's within our "sphere of influence"
	CvCity* pClosestCity = GC.getGame().GetClosestCityByPathLength(pSettlePlot, true);
	if (pClosestCity)
	{
		if (pClosestCity->getOwner() == pPlayer->GetID())
			return true;

		//check for near ties ...
		int iTheirDist = GC.getGame().GetClosestCityDistancePathLength(pSettlePlot, true);
		int iOurDist = pPlayer->GetCityDistancePathLength(pSettlePlot);
		if (iOurDist <= iTheirDist + 1)
			return true;
	}

	//if the neighbors are far away it's also good
	int iOffset = 0;
	if (pPlayer->GetPlayerTraits()->IsExpansionist())
		iOffset--; //smaller distance - keep expanding longer
	if (pPlayer->GetPlayerTraits()->IsSmaller() || pPlayer->GetPlayerTraits()->IsTourism())
		iOffset++; //larger distance - stop expanding earlier

	if (GC.getGame().GetClosestCityDistancePathLength(pSettlePlot, true) > 7 + iOffset)
		return true;

	return false;
}

/// "Enough Expansion" Player Strategy: Never want a lot of settlers hanging around
bool EconomicAIHelpers::IsTestStrategy_EnoughExpansion(EconomicAIStrategyTypes eStrategy, CvPlayer* pPlayer)
{
	bool bCannotExpand = pPlayer->isBarbarian() || CannotMinorCiv(pPlayer, eStrategy) || pPlayer->GetPlayerTraits()->IsNoAnnexing();

	if ((GC.getGame().isOption(GAMEOPTION_ONE_CITY_CHALLENGE) && pPlayer->isHuman(ISHUMAN_MECHANICS)) || bCannotExpand)
	{
		return true;
	}
	
	if(pPlayer->getNumCities() <= 1)
	{
		return false;
	}

	if(pPlayer->IsEmpireVeryUnhappy())
	{
		return true;
	}

	static MilitaryAIStrategyTypes eBuildCriticalDefenses = (MilitaryAIStrategyTypes) GC.getInfoTypeForString("MILITARYAISTRATEGY_LOSING_WARS");
	if(pPlayer->GetMilitaryAI()->IsUsingStrategy(eBuildCriticalDefenses))
	{
		return true;
	}

	// If we are running "ECONOMICAISTRATEGY_EXPAND_TO_OTHER_CONTINENTS"
	static EconomicAIStrategyTypes eExpandOther = (EconomicAIStrategyTypes) GC.getInfoTypeForString("ECONOMICAISTRATEGY_EXPAND_TO_OTHER_CONTINENTS");
	if (pPlayer->GetEconomicAI()->IsUsingStrategy(eExpandOther))
	{
		return false;
	}

	// If we are running "ECONOMICAISTRATEGY_EARLY_EXPANSION"
	static EconomicAIStrategyTypes eEarlyExpand = (EconomicAIStrategyTypes) GC.getInfoTypeForString("ECONOMICAISTRATEGY_EARLY_EXPANSION");
	if (pPlayer->GetEconomicAI()->IsUsingStrategy(eEarlyExpand))
	{
		return false;
	}
	
	//do this check last, it can be expensive
	if (!pPlayer->HaveGoodSettlePlot(-1) )
	{
		return true;
	}

	return false;
}

/// "Need Happiness" Player Strategy: Time for Happiness?
bool EconomicAIHelpers::IsTestStrategy_NeedHappiness(EconomicAIStrategyTypes eStrategy, CvPlayer* pPlayer)
{
	if(GC.getGame().isOption(GAMEOPTION_NO_HAPPINESS))
	{
		return false;
	}

	if(CannotMinorCiv(pPlayer, eStrategy) || pPlayer->isBarbarian())
	{
		return false;
	}

	if(pPlayer->getTotalPopulation() > 0 && pPlayer->GetUnhappiness() > 0)
	{
		int iExcessHappiness = pPlayer->GetExcessHappiness();

		CvEconomicAIStrategyXMLEntry* pStrategy = pPlayer->GetEconomicAI()->GetEconomicAIStrategies()->GetEntry(eStrategy);
		int iWeightThresholdModifier = GetWeightThresholdModifier(eStrategy, pPlayer);	// 1 Weight per HAPPINESS Flavor

		// This will range from 0 to 5. If Happiness is less than this we will activate the strategy
		int iDivisor = /*2*/ pStrategy->GetWeightThreshold();
		iWeightThresholdModifier /= iDivisor;

		if(iExcessHappiness <= iWeightThresholdModifier)
			return true;
	}

	return false;
}

/// "Need Happiness" Player Strategy: REALLY time for Happiness?
bool EconomicAIHelpers::IsTestStrategy_NeedHappinessCritical(EconomicAIStrategyTypes eStrategy, CvPlayer* pPlayer)
{
	if(GC.getGame().isOption(GAMEOPTION_NO_HAPPINESS))
	{
		return false;
	}

	// If we're losing at war, return false
	if(pPlayer->GetDiplomacyAI()->GetStateAllWars() == STATE_ALL_WARS_LOSING)
		return false;

	if(pPlayer->getTotalPopulation() > 0 && pPlayer->GetUnhappiness() > 0)
	{
		int iExcessHappiness = pPlayer->GetExcessHappiness();

		CvEconomicAIStrategyXMLEntry* pStrategy = pPlayer->GetEconomicAI()->GetEconomicAIStrategies()->GetEntry(eStrategy);
		int iThreshold = /*-3*/ pStrategy->GetWeightThreshold();

		if(iExcessHappiness <= iThreshold)
			return true;
	}

	return false;
}

/// "Cities Need Naval Growth" Player Strategy: Looks at how many of this player's Cities need NAVAL_GROWTH, and depending on the intrinsic NAVAL_GROWTH Flavor decides whether or not it's worth prioritizing this Flavor on an empire-wide scale
bool EconomicAIHelpers::IsTestStrategy_CitiesNeedNavalGrowth(EconomicAIStrategyTypes eStrategy, CvPlayer* pPlayer)
{
	int iNumCitiesNeedNavalGrowth = 0;

	CvCity* pLoopCity = NULL;
	int iLoop = 0;

	AICityStrategyTypes eStrategyNeedNavalGrowth = (AICityStrategyTypes) GC.getInfoTypeForString("AICITYSTRATEGY_NEED_NAVAL_GROWTH");

	// CityStrategy doesn't exist in XML, so abort
	if(eStrategyNeedNavalGrowth == NO_AICITYSTRATEGY)
	{
		return false;
	}

	for(pLoopCity = pPlayer->firstCity(&iLoop); pLoopCity != NULL; pLoopCity = pPlayer->nextCity(&iLoop))
	{
		if(pLoopCity->GetCityStrategyAI()->IsUsingCityStrategy(eStrategyNeedNavalGrowth))
		{
			iNumCitiesNeedNavalGrowth++;
		}
	}

	if(iNumCitiesNeedNavalGrowth > 0)
	{
		CvEconomicAIStrategyXMLEntry* pStrategy = pPlayer->GetEconomicAI()->GetEconomicAIStrategies()->GetEntry(eStrategy);
		int iWeightThresholdModifier = GetWeightThresholdModifier(eStrategy, pPlayer);	// 1 Weight per NAVAL_GROWTH Flavor
		int iWeightThreshold = pStrategy->GetWeightThreshold() + iWeightThresholdModifier;	// 25

		int iCurrentWeight = (pPlayer->getNumCities() - 1) * 10;
		iCurrentWeight /= iWeightThreshold;

		if(iNumCitiesNeedNavalGrowth > iCurrentWeight)
		{
			return true;
		}
	}

	return false;
}

/// "Cities Need Naval Tile Improvement" Player Strategy: Looks at how many of this player's Cities need NAVAL_TILE_IMPROVEMENT, and depending on the intrinsic NAVAL_TILE_IMPROVEMENT Flavor decides whether or not it's worth prioritizing this Flavor on an empire-wide scale
bool EconomicAIHelpers::IsTestStrategy_CitiesNeedNavalTileImprovement(EconomicAIStrategyTypes /*eStrategy*/, CvPlayer* pPlayer)
{
	int iNumCitiesNeedNavalTileImprovement = 0;

	CvCity* pLoopCity = NULL;
	int iLoop = 0;

	AICityStrategyTypes eStrategyNeedNavalTileImprovement = (AICityStrategyTypes) GC.getInfoTypeForString("AICITYSTRATEGY_NEED_NAVAL_TILE_IMPROVEMENT");

	// CityStrategy doesn't exist in XML, so abort
	if(eStrategyNeedNavalTileImprovement == NO_AICITYSTRATEGY)
	{
		return false;
	}

	for(pLoopCity = pPlayer->firstCity(&iLoop); pLoopCity != NULL; pLoopCity = pPlayer->nextCity(&iLoop))
	{
		if(pLoopCity->GetCityStrategyAI()->IsUsingCityStrategy(eStrategyNeedNavalTileImprovement))
		{
			iNumCitiesNeedNavalTileImprovement++;
		}
	}

	return iNumCitiesNeedNavalTileImprovement > 0; // We need to do this to enable cities to build work boats for each other
	/*
	if(iNumCitiesNeedNavalTileImprovement > 0)
	{

		CvEconomicAIStrategyXMLEntry* pStrategy = pPlayer->GetEconomicAI()->GetEconomicAIStrategies()->GetEntry(eStrategy);
		int iWeightThresholdModifier = GetWeightThresholdModifier(eStrategy, pPlayer);	// 1 Weight per NAVAL_TILE_IMPROVEMENT Flavor
		int iWeightThreshold = pStrategy->GetWeightThreshold() + iWeightThresholdModifier;	// 25

		int iCurrentWeight = (pPlayer->getNumCities() - 1) * 10;
		iCurrentWeight /= iWeightThreshold;

		// See CvStrategyAI::IsTestStrategy_CitiesNeedBorders for a couple examples on how the math here works

		// Do enough of our Cities want NavalTileImprovement? [Average is 10/30; range is 10/25 to 10/35]
		if(iNumCitiesNeedNavalTileImprovement > iCurrentWeight)
		{
			return true;
		}
	}

	return false;
	*/
}

/// "Found City" Player Strategy: If there is a settler who isn't in an operation?  If so, find him a city site
bool EconomicAIHelpers::IsTestStrategy_FoundCity(EconomicAIStrategyTypes eStrategy, CvPlayer* pPlayer)
{
	// Never run this strategy for OCC, barbarians or minor civs
	if ((GC.getGame().isOption(GAMEOPTION_ONE_CITY_CHALLENGE) && pPlayer->isHuman(ISHUMAN_MECHANICS)) || pPlayer->isBarbarian() || CannotMinorCiv(pPlayer, eStrategy))
		return false;

	if (pPlayer->GetNumCitiesFounded() == 0) //in this case homeland (first settler moves) should apply
		return false;

	// Never run this strategy for a human player
	if(pPlayer->isHuman(ISHUMAN_AI_UNITS))
		return false;

	// Won't be allowed to settle ...
	if (pPlayer->IsEmpireVeryUnhappy())
		return false;

	// Look at map for loose settlers
	std::vector<CvUnit*> vSettlers;
	int iUnitLoop = 0;
	for(CvUnit* pLoopUnit = pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = pPlayer->nextUnit(&iUnitLoop))
	{
		if (pLoopUnit->getArmyID() != -1)
			continue;

		if(pLoopUnit->canFoundCity(NULL,true,true) && pLoopUnit->getUnitInfo().GetCombat() == 0)
			vSettlers.push_back(pLoopUnit);
	}

	if (vSettlers.empty())
		return false;

	EconomicAIStrategyTypes eEarlyExpand = (EconomicAIStrategyTypes) GC.getInfoTypeForString("ECONOMICAISTRATEGY_EARLY_EXPANSION");
	bool bIsEarlyExpansion = (eEarlyExpand != NO_ECONOMICAISTRATEGY) && pPlayer->GetEconomicAI()->IsUsingStrategy(eEarlyExpand);

	for (size_t i=0; i<vSettlers.size(); i++)
	{
		CvUnit* pLoopUnit = vSettlers[i];
		//this ignores all existing operations' targets by default so we won't pick the same plot twice
		CvPlot* pBestSettle = pPlayer->GetBestSettlePlot(pLoopUnit);
		if (!pBestSettle)
			continue;

		//we need good plots for our core cities, so hold off for a while if the plot is not good enough
		//there's a chance we just haven't explored enough yet
		int iFoundValue = pBestSettle->getFoundValue(pPlayer->GetID());
		if (bIsEarlyExpansion && pPlayer->getCapitalCity())
		{
			int iCapitalFoundValue = pPlayer->getCapitalCity()->plot()->getFoundValue(pPlayer->GetID());
			if (iFoundValue < iCapitalFoundValue / 2)
			{
				CvString msg = CvString::format("Passing on settle plot for unit %d at %d,%d - value %d - because it is not good enough", 
					pLoopUnit->GetID(), pBestSettle->getX(), pBestSettle->getY(), iFoundValue);
				pPlayer->GetHomelandAI()->LogHomelandMessage(msg);
				continue;
			}
		}

		pPlayer->addAIOperation(AI_OPERATION_FOUND_CITY, 1, NO_PLAYER, NULL, NULL);
;	}

	//always return false! this strategy never starts, but we try each turn
	return false;
}


/// "Trade with City State" Player Strategy: If there is a merchant who isn't in an operation?  If so, find him a city state
bool EconomicAIHelpers::IsTestStrategy_TradeWithCityState(EconomicAIStrategyTypes eStrategy, CvPlayer* pPlayer)
{
	// Never run this strategy for a human player
	if (pPlayer->isHuman(ISHUMAN_AI_UNITS))
		return false;

	// Look at map for loose merchants
	int iLooseMerchant = 0;
	int iUnitLoop = 0;
	for(CvUnit* pLoopUnit = pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = pPlayer->nextUnit(&iUnitLoop))
	{
		if(pLoopUnit->AI_getUnitAIType() == UNITAI_MERCHANT && pLoopUnit->GetGreatPeopleDirective() == GREAT_PEOPLE_DIRECTIVE_USE_POWER)
		{
			if(pLoopUnit->getArmyID() == -1)
			{
				iLooseMerchant++;
			}
		}
	}

	CvEconomicAIStrategyXMLEntry* pStrategy = pPlayer->GetEconomicAI()->GetEconomicAIStrategies()->GetEntry(eStrategy);
	int iStrategyWeight = iLooseMerchant * 10;   // Just one merchant will trigger this
	int iWeightThresholdModifier = GetWeightThresholdModifier(eStrategy, pPlayer);
	int iWeightThreshold = pStrategy->GetWeightThreshold() + iWeightThresholdModifier;

	if(iStrategyWeight >= iWeightThreshold)
	{
		// Launch an operation.
		return pPlayer->addAIOperation(AI_OPERATION_MERCHANT_DELEGATION, 1) != NULL;
	}

	return false;
}

/// "Influence City State" Player Strategy: If there is a diplomat who isn't in an operation?  If so, find him a city state
bool EconomicAIHelpers::IsTestStrategy_InfluenceCityState(EconomicAIStrategyTypes eStrategy, CvPlayer* pPlayer)
{
	int iUnitLoop = 0;
	CvUnit* pLoopUnit = NULL;
	int iLooseDiplomat = 0;
	int iStrategyWeight = 0;

	// Never run this strategy for a human player
	if(!pPlayer->isHuman(ISHUMAN_AI_UNITS))
	{
		// Look at map for loose diplomats
		for(pLoopUnit = pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = pPlayer->nextUnit(&iUnitLoop))
		{
			if((pLoopUnit->AI_getUnitAIType() == UNITAI_DIPLOMAT) && (pLoopUnit->GetGreatPeopleDirective() == GREAT_PEOPLE_DIRECTIVE_USE_POWER))
			{
				if(pLoopUnit->getArmyID() == -1)
				{
					iLooseDiplomat++;
				}
			}
		}

		CvEconomicAIStrategyXMLEntry* pStrategy = pPlayer->GetEconomicAI()->GetEconomicAIStrategies()->GetEntry(eStrategy);
		iStrategyWeight = iLooseDiplomat * 10;   // Just one diplomat will trigger this
		int iWeightThresholdModifier = GetWeightThresholdModifier(eStrategy, pPlayer);
		int iWeightThreshold = pStrategy->GetWeightThreshold() + iWeightThresholdModifier;

		if(iStrategyWeight >= iWeightThreshold)
		{
			// Launch an operation.
			return pPlayer->addAIOperation(AI_OPERATION_DIPLOMAT_DELEGATION,1)!=NULL;
		}
	}

	return false;
}

/// "Concert Tour" Player Strategy: If there is a musician who isn't in an operation?  If so, find him a major civ to target
bool EconomicAIHelpers::IsTestStrategy_ConcertTour(EconomicAIStrategyTypes eStrategy, CvPlayer* pPlayer)
{
	int iUnitLoop = 0;
	CvUnit* pLoopUnit = NULL;
	int iLooseMusician = 0;
	int iStrategyWeight = 0;

	// Never run this strategy for a human player
	if(!pPlayer->isHuman(ISHUMAN_AI_UNITS))
	{
		// Look at map for loose merchants
		for(pLoopUnit = pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = pPlayer->nextUnit(&iUnitLoop))
		{
			if(pLoopUnit->AI_getUnitAIType() == UNITAI_MUSICIAN && pLoopUnit->GetGreatPeopleDirective() == GREAT_PEOPLE_DIRECTIVE_TOURISM_BLAST)
			{
				if(pLoopUnit->getArmyID() == -1)
				{
					iLooseMusician++;
				}
			}
		}

		CvEconomicAIStrategyXMLEntry* pStrategy = pPlayer->GetEconomicAI()->GetEconomicAIStrategies()->GetEntry(eStrategy);
		iStrategyWeight = iLooseMusician * 10;   // Just one musician will trigger this
		int iWeightThresholdModifier = GetWeightThresholdModifier(eStrategy, pPlayer);
		int iWeightThreshold = pStrategy->GetWeightThreshold() + iWeightThresholdModifier;

		if(iStrategyWeight >= iWeightThreshold)
		{
			// Launch an operation.
			return pPlayer->addAIOperation(AI_OPERATION_MUSICIAN_CONCERT_TOUR,1)!=NULL;
		}
	}

	return false;
}

/// "Need Improvement" Player Strategy: Do the cities need an improvement that increases a yield? Do we have access to an improvement that builds that yield?
bool EconomicAIHelpers::IsTestStrategy_NeedImprovement(CvPlayer* pPlayer, YieldTypes eYield)
{
	// find the city strategy associated with this issue
	AICityStrategyTypes eCityStrategy = NO_AICITYSTRATEGY;
	switch(eYield)
	{
	case YIELD_FOOD:
		eCityStrategy = (AICityStrategyTypes)GC.getInfoTypeForString("AICITYSTRATEGY_NEED_IMPROVEMENT_FOOD");
		break;
	case YIELD_PRODUCTION:
		eCityStrategy = (AICityStrategyTypes)GC.getInfoTypeForString("AICITYSTRATEGY_NEED_IMPROVEMENT_PRODUCTION");
		break;
	default:
		UNREACHABLE(); // Only YIELD_FOOD & YIELD_PRODUCTION supported.
	}

	PRECONDITION(eCityStrategy != NO_AICITYSTRATEGY, "No strategy found. What?");
	if(eCityStrategy == NO_AICITYSTRATEGY)
	{
		return false;
	}

	// if enough cities are worried about this problem
	int iNumCities = pPlayer->getNumCities();
	if(iNumCities == 0)
	{
		return false; // no cities, no problem!
	}

	int iCityLoop = 0;
	CvCity* pLoopCity = NULL;
	int iNumCitiesConcerned = 0;
	for(pLoopCity = pPlayer->firstCity(&iCityLoop); pLoopCity != NULL; pLoopCity = pPlayer->nextCity(&iCityLoop))
	{
		if(pLoopCity->GetCityStrategyAI()->IsUsingCityStrategy(eCityStrategy))
		{
			iNumCitiesConcerned++;
		}
	}

	double fWarningRatio = /*0.34f*/ GD_FLOAT_GET(AI_STRATEGY_NEED_IMPROVEMENT_CITY_RATIO);

	// if not enough cities are upset
	if((iNumCitiesConcerned / (double)iNumCities) < fWarningRatio)
	{
		return false;
	}

	// see if there's a builder
	int iUnitLoop = 0;
	CvUnit* pLoopUnit = NULL;
	CvUnit* pBuilder = NULL;
	for(pLoopUnit = pPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = pPlayer->nextUnit(&iUnitLoop))
	{
		if(pLoopUnit->AI_getUnitAIType() == UNITAI_WORKER)
		{
			pBuilder = pLoopUnit;
			break;
		}
	}

	// if no builder, ignore
	// perhaps prompt a builder?
	if(!pBuilder)
	{
		return false;
	}

	// is there a build that I can create to improve the yield?

	// loop through the build types to find one that we can use
	BuildTypes eBuild;
	int iBuildIndex = 0;
	for(iBuildIndex = 0; iBuildIndex < GC.getNumBuildInfos(); iBuildIndex++)
	{
		eBuild = (BuildTypes)iBuildIndex;
		CvBuildInfo* pkBuildInfo = GC.getBuildInfo(eBuild);
		if(pkBuildInfo)
		{
			if(pkBuildInfo->getTechPrereq() != NO_TECH)
			{
				if(!(GET_TEAM(pPlayer->getTeam()).GetTeamTechs()->HasTech((TechTypes)GC.getBuildInfo(eBuild)->getTechPrereq())))
				{
					// don't have the tech needed for this build, so look at the next one
					continue;
				}
			}
			if(pkBuildInfo->getTechObsolete() != NO_TECH)
			{
				if((GET_TEAM(pPlayer->getTeam()).GetTeamTechs()->HasTech((TechTypes)GC.getBuildInfo(eBuild)->getTechObsolete())))
				{
					// don'have the tech that obsoletes this build, so look at the next one
					continue;
				}
			}

			ImprovementTypes eImprovement = (ImprovementTypes)GC.getBuildInfo(eBuild)->getImprovement();
			if(eImprovement == NO_IMPROVEMENT)
			{
				continue;
			}

			bool bCanBuild = false;
			const PlotIndexContainer& aiPlots = pPlayer->GetPlots();
			// go through all the plots the player has under their control
			for (PlotIndexContainer::const_iterator it = aiPlots.begin(); it != aiPlots.end(); ++it)
			{
				CvPlot* pPlot = GC.getMap().plotByIndex(*it);
				if (!pPlot)
				{
					continue;
				}
				if(pPlayer->canBuild(pPlot, eBuild, false /*test era*/, false /*test visible*/, false /*test gold*/))
				{
					bCanBuild = true;
					break;
				}
			}

			if(!bCanBuild)
			{
				continue;
			}

			// we can use an improvement that increases the yield
			if(GC.getImprovementInfo(eImprovement)->GetYieldChange(eYield) > 0)
			{
				return false;
			}
		}
	}

	return true;
}

/// "One or Fewer Coastal Cities" Player Strategy: If we don't have 2 coastal cities, this runs nullifying the WATER_CONNECTION Flavor
bool EconomicAIHelpers::IsTestStrategy_OneOrFewerCoastalCities(CvPlayer* pPlayer)
{
	int iCityLoop = 0;
	CvCity* pLoopCity = NULL;
	int iNumCoastalCities = 0;
	for(pLoopCity = pPlayer->firstCity(&iCityLoop); pLoopCity != NULL; pLoopCity = pPlayer->nextCity(&iCityLoop))
	{
		if(pLoopCity->isCoastal())
		{
			iNumCoastalCities++;
		}
	}
	return iNumCoastalCities <= 1;
}

/// "Losing Money" Player Strategy: Stop building military if in a financial downturn
bool EconomicAIHelpers::IsTestStrategy_LosingMoney(EconomicAIStrategyTypes eStrategy, CvPlayer* pPlayer)
{
	CvEconomicAIStrategyXMLEntry* pStrategy = pPlayer->GetEconomicAI()->GetEconomicAIStrategies()->GetEntry(eStrategy);
	
	// Need a certain number of turns of history before we can turn this on
	if(GC.getGame().getGameTurn() <= pStrategy->GetFirstTurnExecuted())
		return false;

	int iInterval = pStrategy->GetMinimumNumTurnsExecuted();
	int iIncome100 = pPlayer->GetTreasury()->AverageIncome100(iInterval);
	if (iIncome100 >= 0)
		return false;

	int iTurnsTillBroke = (pPlayer->GetTreasury()->GetGold() * 100) / abs(iIncome100);
	return iTurnsTillBroke < 23;
}

/// Are we paying more in unit maintenance than we are taking in from our cities?
bool EconomicAIHelpers::IsTestStrategy_TooManyUnits(CvPlayer* pPlayer)
{
	if(pPlayer->GetTreasury()->AverageIncome100(10) <= -500 && pPlayer->GetTreasury()->GetGold() <= 100)
	{
		return true;
	}
	if(pPlayer->GetTreasury()->GetGold() <= 0)
	{
		return true;
	}
	if(pPlayer->GetTreasury()->AverageIncome100(15) <= -1500)
	{
		if (pPlayer->GetTreasury()->CalculateUnitCost() > (pPlayer->GetTreasury()->GetBuildingGoldMaintenance() + pPlayer->GetTreasury()->GetImprovementGoldMaintenance()))
		{
			return true;
		}
	}

	return (pPlayer->GetUnitProductionMaintenanceMod()) != 0;
}

/// Did we start the game on a small continent (50 tiles or less)?
bool EconomicAIHelpers::IsTestStrategy_IslandStart(EconomicAIStrategyTypes eStrategy, CvPlayer* pPlayer)
{
	int iCoastalTiles = 0;
	int iRevealedCoastalTiles = 0;

	CvEconomicAIStrategyXMLEntry* pStrategy = pPlayer->GetEconomicAI()->GetEconomicAIStrategies()->GetEntry(eStrategy);

	// Only kick off this strategy in the first 25 turns of the game (though it will last 50 turns once selected)
	if(GC.getGame().getGameTurn() < 25 && pPlayer->getStartingPlot())
	{
		if(!pPlayer->CanEmbark())
		{
			int iStartLandmass = pPlayer->getStartingPlot()->getLandmass();

			// Have we revealed a high enough percentage of the coast of our landmass?
			for(int iI = 0; iI < GC.getMap().numPlots(); iI++)
			{
				CvPlot* pLoopPlot = GC.getMap().plotByIndexUnchecked(iI);
				if(pLoopPlot->getLandmass() == iStartLandmass)
				{
					if(pLoopPlot->isCoastalLand())
					{
						iCoastalTiles++;
						if(pLoopPlot->isRevealed(pPlayer->getTeam()))
						{
							iRevealedCoastalTiles++;
						}
					}
				}
			}

			if((iRevealedCoastalTiles * 100 / (iCoastalTiles + 1)) > /*80*/ GD_INT_GET(AI_STRATEGY_ISLAND_START_COAST_REVEAL_PERCENT) &&
			        GC.getMap().getLandmassById(iStartLandmass)->getNumTiles() < pStrategy->GetWeightThreshold())
			{
				return true;
			}
		}
	}

	return false;
}

/// Are we running out of room on our current landmass?
bool EconomicAIHelpers::IsTestStrategy_ExpandToOtherContinents(EconomicAIStrategyTypes eStrategy, CvPlayer* pPlayer)
{
	if(GC.getGame().isOption(GAMEOPTION_ONE_CITY_CHALLENGE) && pPlayer->isHuman(ISHUMAN_MECHANICS))
		return false;

	if (pPlayer->IsEmpireUnhappy() || CannotMinorCiv(pPlayer, eStrategy) || !pPlayer->getCapitalCity())
		return false;

	if(!pPlayer->CanEmbark())
		return false;

	int iLoopCity = 0;
	bool bCoastal = false;
	CvCity* pLoopCity = NULL;
	for(pLoopCity = pPlayer->firstCity(&iLoopCity); pLoopCity != NULL; pLoopCity = pPlayer->nextCity(&iLoopCity))
	{
		if(pLoopCity->isCoastal())
		{
			bCoastal = true;
			break;
		}
	}
	if(!bCoastal)
		return false;

	static MilitaryAIStrategyTypes eBuildCriticalDefenses = (MilitaryAIStrategyTypes) GC.getInfoTypeForString("MILITARYAISTRATEGY_LOSING_WARS");
	// scale based on flavor and world size
	if(eBuildCriticalDefenses != NO_MILITARYAISTRATEGY && pPlayer->GetMilitaryAI()->IsUsingStrategy(eBuildCriticalDefenses) && !pPlayer->IsCramped())
		return false;

	// Never run this at the same time as island start
	static EconomicAIStrategyTypes eStrategyIslandStart = (EconomicAIStrategyTypes) GC.getInfoTypeForString("ECONOMICAISTRATEGY_ISLAND_START");
	if(eStrategyIslandStart != NO_ECONOMICAISTRATEGY)
	{
		if(pPlayer->GetEconomicAI()->IsUsingStrategy(eStrategyIslandStart))
			return false;
	}

	// we should settle our island first
	static EconomicAIStrategyTypes eEarlyExpansion = (EconomicAIStrategyTypes) GC.getInfoTypeForString("ECONOMICAISTRATEGY_EARLY_EXPANSION");
	if(eEarlyExpansion != NO_ECONOMICAISTRATEGY)
	{
		if(pPlayer->GetEconomicAI()->IsUsingStrategy(eEarlyExpansion))
			return false;
	}

	//don't do it if we already have a lot of cities
	int iFlavorExpansion = pPlayer->GetGrandStrategyAI()->GetPersonalityAndGrandStrategy((FlavorTypes)GC.getInfoTypeForString("FLAVOR_EXPANSION"));
	if (pPlayer->GetNumCitiesFounded() >= iFlavorExpansion * 2)
		return false;

	//check for sparseley settled areas first
	CvArea* pStart = pPlayer->getCapitalCity()->plot()->area();
	for (int i = 0; i < GC.getMap().getNumAreas(); i++)
	{
		CvArea* pArea = GC.getMap().getAreaByIndex(i);
		if (!pArea)
			continue;

		if (pArea->isWater())
			continue;

		//make up an arbitrary threshold for islands
		if (pArea->getNumTiles() < 23)
			continue;

		//have to know about it
		if (pArea->getNumRevealedTiles(pPlayer->getTeam()) < 3)
			continue;

		//assuming 10 tiles per city (some may be water) at most 1/3 of the good plots should be claimed
		if (pArea->getNumCities() * 10 > (pArea->getNumTiles()-pArea->GetNumBadPlots()) / 3)
			continue;

		//do this last, potentially expensive!
		// * note this doesn't guarantee that our settler will actually go there ...
		// * note this doesn't guarantee that our area is actually on another continent ...
		//but good enough, this strategy is called only in the mid-game, by then all empty areas are fair game
		if (pPlayer->HaveGoodSettlePlot(pArea->GetID()) && !pPlayer->HaveGoodSettlePlot(pStart->GetID()))
			return true;
	}

	return false;
}

/// Are we mostly on the coast?
bool EconomicAIHelpers::IsTestStrategy_MostlyOnTheCoast(CvPlayer* pPlayer)
{
	// total pop
	int iInlandPop = 0;
	int iCoastalPop = 0;
	int iLoopCity = 0;
	CvCity* pLoopCity = NULL;
	for(pLoopCity = pPlayer->firstCity(&iLoopCity); pLoopCity != NULL; pLoopCity = pPlayer->nextCity(&iLoopCity))
	{
		if(pLoopCity->isCoastal())  // don't run this for lakes or even small inland seas
		{
			iCoastalPop += pLoopCity->getPopulation();
		}
		else
		{
			iInlandPop += pLoopCity->getPopulation();
		}
	}
	return (iCoastalPop > 0 && iCoastalPop >= iInlandPop);
}

// MORE NON-MEMBER FUNCTIONS
//    This set of non member functions are used to evaluate which operation to launch

/// "Grand Strategy Culture" Player Strategy: Run this if our Grand Strategy is to go for Culture
bool EconomicAIHelpers::IsTestStrategy_GS_Culture(CvPlayer* pPlayer)
{
	return pPlayer->isMajorCiv() && pPlayer->GetDiplomacyAI()->IsGoingForCultureVictory();
}

/// "Grand Strategy Conquest" Player Strategy: Run this if our Grand Strategy is to go for Conquest
bool EconomicAIHelpers::IsTestStrategy_GS_Conquest(CvPlayer* pPlayer)
{
	return pPlayer->isMajorCiv() && pPlayer->GetDiplomacyAI()->IsGoingForWorldConquest();
}

/// "Grand Strategy Diplomacy" Player Strategy: Run this if our Grand Strategy is to go for Diplomacy
bool EconomicAIHelpers::IsTestStrategy_GS_Diplomacy(CvPlayer* pPlayer)
{
	return pPlayer->isMajorCiv() && pPlayer->GetDiplomacyAI()->IsGoingForDiploVictory();
}

/// "Grand Strategy Spaceship" Player Strategy: Run this if our Grand Strategy is to go for the Spaceship
bool EconomicAIHelpers::IsTestStrategy_GS_Spaceship(CvPlayer* pPlayer)
{
	return pPlayer->isMajorCiv() && pPlayer->GetDiplomacyAI()->IsGoingForSpaceshipVictory();
}

/// We are in the home stretch of the "Grand Strategy Spaceship" Player Strategy
bool EconomicAIHelpers::IsTestStrategy_GS_SpaceshipHomestretch(CvPlayer* pPlayer)
{
	// if I already built the Apollo Program I should follow through
	ProjectTypes eApolloProgram = (ProjectTypes) GC.getInfoTypeForString("PROJECT_APOLLO_PROGRAM", true);
	if(eApolloProgram != NO_PROJECT)
	{
		if(GET_TEAM(pPlayer->getTeam()).getProjectCount(eApolloProgram) > 0)
		{
			return true;
		}
	}

	return false;
}

/// We see a lot of sites needing archaeologists
bool EconomicAIHelpers::IsTestStrategy_NeedArchaeologists(CvPlayer* pPlayer)
{
	int iNumSites = pPlayer->GetEconomicAI()->GetVisibleAntiquitySites();
	int iNumArchaeologists = pPlayer->GetNumUnitsWithUnitAI(UNITAI_ARCHAEOLOGIST, true);
	int iNumSitesOwn = pPlayer->GetEconomicAI()->GetVisibleAntiquitySitesOwnTerritory();
	int iNumSitesNeutral = pPlayer->GetEconomicAI()->GetVisibleAntiquitySitesUnownedTerritory();

	if (iNumSitesOwn > iNumArchaeologists)
		return true;

	if ((iNumSitesOwn + iNumSitesNeutral > iNumArchaeologists * 2) && !pPlayer->IsAtWar())
		return true;

	if ((iNumSitesOwn + iNumSitesNeutral + iNumSites > iNumArchaeologists * 4) && !pPlayer->IsAtWar() && iNumArchaeologists < 3)
		return true;

	return false;
}

/// There are more archaeologists than sites
bool EconomicAIHelpers::IsTestStrategy_EnoughArchaeologists(CvPlayer* pPlayer)
{
	int iNumSites = GC.getGame().GetNumArchaeologySites();
	double iMaxRatio = .25; //Ratio of archaeologists to sites

	int iNumArchaeologists = pPlayer->GetNumUnitsWithUnitAI(UNITAI_ARCHAEOLOGIST, true);
	PolicyTypes eExpFinisher = (PolicyTypes) GC.getInfoTypeForString("POLICY_EXPLORATION_FINISHER", true /*bHideAssert*/);

	if (eExpFinisher != NO_POLICY)
	{
		if (pPlayer->GetPlayerPolicies()->HasPolicy(eExpFinisher))
		{
			iNumSites += GC.getGame().GetNumHiddenArchaeologySites();
		}
	}

	if ((double)iNumSites * iMaxRatio + 1 < iNumArchaeologists)
	{
		return true;
	}

	return false;
}

/// Do we need more Diplomatic Units? Let's score it and see.
bool EconomicAIHelpers::IsTestStrategy_NeedDiplomats(CvPlayer* pPlayer)
{
	static EconomicAIStrategyTypes eStrategyNeedDiplomatsCritical = (EconomicAIStrategyTypes) GC.getInfoTypeForString("ECONOMICAISTRATEGY_NEED_DIPLOMATS_CRITICAL");

	if(pPlayer->GetEconomicAI()->IsUsingStrategy(eStrategyNeedDiplomatsCritical))
	{
		return false;
	}

	int iScore = IsTestStrategy_ScoreDiplomats(pPlayer);

	return (iScore > 0) && (iScore <= 15);
}

bool EconomicAIHelpers::IsTestStrategy_NeedDiplomatsCritical(CvPlayer* pPlayer)
{
	static EconomicAIStrategyTypes eStrategyNeedDiplomats = (EconomicAIStrategyTypes) GC.getInfoTypeForString("ECONOMICAISTRATEGY_NEED_DIPLOMATS");

	if(pPlayer->GetEconomicAI()->IsUsingStrategy(eStrategyNeedDiplomats))
	{
		return false;
	}

	int iScore = IsTestStrategy_ScoreDiplomats(pPlayer);
	return iScore > 15;
}

int EconomicAIHelpers::IsTestStrategy_ScoreDiplomats(CvPlayer* pPlayer)
{

	PlayerTypes ePlayer = pPlayer->GetID();
	CvLeague* pLeague = GC.getGame().GetGameLeagues()->GetActiveLeague();

	//The Base INTs
	int iNumCities = 0;
	int iNumAllies = 0;
	int iNumFriends = 0;

	CvUnit* pLoopUnit = NULL;
	int iLoopUnit = 0;
	CvUnit* TestUnit = NULL;
	for (pLoopUnit = pPlayer->firstUnit(&iLoopUnit); pLoopUnit != NULL; pLoopUnit = pPlayer->nextUnit(&iLoopUnit))
	{
		if (pLoopUnit->AI_getUnitAIType() == UNITAI_MESSENGER)
		{
			TestUnit = pLoopUnit;
			break;
		}
	}

	if (TestUnit != NULL && GET_PLAYER(pPlayer->GetID()).ChooseMessengerTargetPlot(TestUnit) == NULL)
		return -1;

	// Loop through all minors and get the total number we've met.
	for(int iPlayerLoop = 0; iPlayerLoop < MAX_CIV_PLAYERS; iPlayerLoop++)
	{
		PlayerTypes eMinor = (PlayerTypes) iPlayerLoop;

		if (eMinor != ePlayer && GET_PLAYER(eMinor).isAlive() && GET_PLAYER(eMinor).isMinorCiv())
		{
			if (GET_PLAYER(eMinor).GetMinorCivAI()->IsNoAlly())
				continue;

			if(GET_PLAYER(eMinor).GetMinorCivAI()->IsHasMetPlayer(ePlayer))
			{
				iNumCities++;
			}
			if (GET_PLAYER(eMinor).GetMinorCivAI()->IsAllies(ePlayer))
			{
				iNumAllies++;
			}
			if (GET_PLAYER(eMinor).GetMinorCivAI()->IsFriends(ePlayer))
			{
				iNumFriends++;
			}
		}
	}
	if(iNumCities > 0)
	{
		//are we allied with everyone? Well, we don't need any diplo units then!
		if (iNumAllies == iNumCities)
			return 0;

		int iNumApConq = 0;
		int iNumApBully = 0;
		int iNumCloseNotAllies = 0;
		int iNumInfluenceQuest = 0;
		int iMinorAllyEnemy = 0;
		int iMinorAllyCompetitor = 0;
		int iMinorAllyHostile = 0;
		int iMinorAllyDispute = 0;
		int iVictoryAllyDispute = 0;
		int iLotsOfVotes = 0;
		int iWinVotes = 0;
		//The rest of the INTs
	
		int iFlavorDiplo =  pPlayer->GetFlavorManager()->GetPersonalityIndividualFlavor((FlavorTypes)GC.getInfoTypeForString("FLAVOR_DIPLOMACY"));

		int iCSDesire = (((iFlavorDiplo + /*2*/ GD_INT_GET(NEED_DIPLOMAT_DESIRE_MODIFIER)) * iNumCities) / 10); //Baseline Desire. Global modifier increases this.

		int iCSDistaste = /*6*/ GD_INT_GET(NEED_DIPLOMAT_DISTASTE_MODIFIER) - iFlavorDiplo; //Lack of desire. Lower is better for diplo. If negative, counts as zero.

		int	iThreshold = iNumCities * /*125*/ GD_INT_GET(NEED_DIPLOMAT_THRESHOLD_MODIFIER) / 100; //This is the baseline threshold: Number of city-states in-game increases baseline. Changing Global value decreases diplomatic competitiveness.

		//The Minor/Major Loop Tests
		// Loop through all minors and majors to get our relations with them.
		for(int iMinorCivLoop = MAX_MAJOR_CIVS; iMinorCivLoop < MAX_CIV_PLAYERS; iMinorCivLoop++)
		{
			PlayerTypes eMinor = (PlayerTypes) iMinorCivLoop;
			PlayerTypes eMinorAlly = NO_PLAYER;
			eMinorAlly = GET_PLAYER(eMinor).GetMinorCivAI()->GetAlly();

			if(eMinor)
			{
				//Are we aggressive towards city-states? If so, discourage building diplo units.
				if (pPlayer->GetDiplomacyAI()->GetCivApproach(eMinor) == CIV_APPROACH_WAR)
				{
					iNumApConq++;
				}
				//Are we planning on bullying them?
				else if (pPlayer->GetDiplomacyAI()->GetCivApproach(eMinor) == CIV_APPROACH_HOSTILE)
				{
					iNumApBully++;
				}

				//About to lose an ally? Build units!
				if (GET_PLAYER(eMinor).GetMinorCivAI()->IsCloseToNotBeingAllies(ePlayer))
				{
					iNumCloseNotAllies++;
				}

				// Is there an active influence quest? Let's take advantage of that.
				if (GET_PLAYER(eMinor).GetMinorCivAI()->IsActiveQuestForPlayer(ePlayer, MINOR_CIV_QUEST_INFLUENCE))
				{
					iNumInfluenceQuest++;
				}

				//MINOR ALLY TESTS - If other minors are allied, what's our opinion of the ally? 
				if (eMinorAlly != NO_PLAYER)
				{
					CivOpinionTypes eOpinion = pPlayer->GetDiplomacyAI()->GetCivOpinion(eMinorAlly);
					CivApproachTypes eApproach = pPlayer->GetDiplomacyAI()->GetCivApproach(eMinorAlly);
					CivApproachTypes eApproachTowardsUs = pPlayer->GetDiplomacyAI()->GetVisibleApproachTowardsUs(eMinorAlly);

					if (eOpinion == CIV_OPINION_COMPETITOR)
					{
						iMinorAllyCompetitor++;
					}
					if (eOpinion <= CIV_OPINION_ENEMY)
					{
						iMinorAllyEnemy++;
					}
					if (eApproach <= CIV_APPROACH_HOSTILE || eApproachTowardsUs <= CIV_APPROACH_HOSTILE)
					{
						iMinorAllyHostile++;
					}
					if (pPlayer->GetDiplomacyAI()->GetMinorCivDisputeLevel(eMinorAlly) == DISPUTE_LEVEL_STRONG || pPlayer->GetDiplomacyAI()->GetMinorCivDisputeLevel(eMinorAlly) == DISPUTE_LEVEL_FIERCE)
					{					
						iMinorAllyDispute++;
					}
					if (pPlayer->GetDiplomacyAI()->GetVictoryDisputeLevel(eMinorAlly) == DISPUTE_LEVEL_STRONG || pPlayer->GetDiplomacyAI()->GetVictoryDisputeLevel(eMinorAlly) == DISPUTE_LEVEL_FIERCE)
					{					
						iVictoryAllyDispute++;
					}
				}
			}
		}

		for(int iPlayerLoop = 0; iPlayerLoop < MAX_CIV_PLAYERS; iPlayerLoop++)
		{
			PlayerTypes eOtherMajor = (PlayerTypes) iPlayerLoop;

			if (eOtherMajor != ePlayer && GET_PLAYER(eOtherMajor).isAlive() && !GET_PLAYER(eOtherMajor).isMinorCiv())
			{	
				//Does someone have more than half of the votes needed to win a diplomatic victory? Let's not like them at all!
				if(pLeague != NULL)
				{
					if(pLeague->CalculateStartingVotesForMember(eOtherMajor) >= (GC.getGame().GetVotesNeededForDiploVictory() / 2))
					{
						iLotsOfVotes++;
					}
					//Does someone have more than 4/5? That's awful!
					if(pLeague->CalculateStartingVotesForMember(eOtherMajor) >= ((GC.getGame().GetVotesNeededForDiploVictory() * 400) / 500))
					{
						iWinVotes++;
					}
				}
			}
		}

//////////////////
/////////////
//Positive Tests
////////////
/////////////////

		int iScore = 0;

		//Do we have less alliances than we want?
		if(iNumAllies < iCSDesire)
		{
			iScore += iCSDesire + (iNumCities - iNumAllies);
		}
		
		// You have non-ally friends? Add points for this.
		if((iNumFriends - iNumAllies) > 0)
		{
			iScore += (iNumFriends - iNumAllies);
		}

		//About to lose an ally? Is there an active influence quest? Build units!
		if((iNumCloseNotAllies > 0) || (iNumInfluenceQuest > 0))
		{
			iScore += iCSDesire;
		}

		//Going for a Diplo Victory?
		if(pPlayer->GetDiplomacyAI()->IsGoingForDiploVictory())
		{
			iScore += (iCSDesire * 5);
		}

		//APPROACH WEIGHTS - These will make the AI more competitive if they are fighting for minors.
		//iCSDistaste used to show how sensitive a player is to alliances. The lower the distaste, the more sensitive they are (i.e. the higher their diplo flavor, the more they care).
		//In order of importance...

		//How many minors are allied to civs we are disputing over minors with?
		if(iCSDistaste >= 0)
		{
			if((iMinorAllyDispute - iCSDistaste) > 0)
			{
				iScore += (iMinorAllyDispute - iCSDistaste);
			}

			//How many minors are allied to competitors?
			if((iMinorAllyCompetitor - iCSDistaste) > 0)
			{
				iScore += (iMinorAllyCompetitor - iCSDistaste);
			}

			//How many minors are allied to enemies?
			if((iMinorAllyEnemy - iCSDistaste) > 0)
			{
				iScore += (iMinorAllyEnemy - iCSDistaste);
			}
			//How many minors are allied to players we are hostile towards?
			if((iMinorAllyHostile - iCSDistaste) > 0)
			{
				iScore += (iMinorAllyHostile - iCSDistaste);
			}

			//How many minors are allied to civs we are disputing over victory with?
			if((iVictoryAllyDispute - iCSDistaste) > 0)
			{
				iScore += (iVictoryAllyDispute - iCSDistaste);
			}
		}
		else
		{
			if(iMinorAllyDispute > 0)
			{
				iScore += iMinorAllyDispute;
			}

			//How many minors are allied to competitors?
			if(iMinorAllyCompetitor > 0)
			{
				iScore += iMinorAllyCompetitor;
			}

			//How many minors are allied to enemies?
			if(iMinorAllyEnemy > 0)
			{
				iScore += iMinorAllyEnemy;
			}
			//How many minors are allied to players we are hostile towards?
			if(iMinorAllyHostile > 0)
			{
				iScore += iMinorAllyHostile;
			}

			//How many minors are allied to civs we are disputing over victory with?
			if(iVictoryAllyDispute > 0)
			{
				iScore += iVictoryAllyDispute;
			}
		}
		//Does someone have a lot of votes? That's not cool!
		if((iLotsOfVotes > 0))
		{
			iScore += (iCSDesire * 4);
		}

		//Is someone about to win? Oh no!
		if((iWinVotes > 0))
		{
			iScore += (iCSDesire * 6);
		}

/////////////////////////
///////////////////
//NEGATIVE TESTS
//////////////////
////////////////////////

		//Are we aggressive towards city-states? If so, discourage building diplo units.
		if(iNumApConq > 0)
		{
			if (iCSDistaste > 0)
			{
				iScore -= iNumApConq + iCSDistaste;
			}
			else
			{
				iScore -= iNumApConq;
			}
		}

		//Are we planning on bullying city-states?
		if(iNumApBully > 0)
		{
			if (iCSDistaste > 0)
			{
				iScore -= iNumApBully + iCSDistaste;
			}
			else
			{
				iScore -= iNumApBully;
			}
		}

		if(iScore > iThreshold)
		{
			iScore = (iScore - iThreshold);
			return iScore;
		}
		else
		{
			return 0;
		}
	}
	return 0;
}

/// We see sites but don't have any art/artifact slots
bool EconomicAIHelpers::IsTestStrategy_NeedMuseums(CvPlayer* pPlayer)
{
	int iNumSites = pPlayer->GetEconomicAI()->GetVisibleAntiquitySites();
	GreatWorkSlotType eArtArtifactSlot = CvTypes::getGREAT_WORK_SLOT_ART_ARTIFACT();
	int iNumGreatWorkSlots = pPlayer->GetCulture()->GetNumAvailableGreatWorkSlots(eArtArtifactSlot);

	return iNumSites > iNumGreatWorkSlots;
}

/// We have the tech for guilds but haven't built them yet
bool EconomicAIHelpers::IsTestStrategy_NeedGuilds(CvPlayer* pPlayer)
{
	const CvCivilizationInfo& playerCivilizationInfo = pPlayer->getCivilizationInfo();
	BuildingTypes eWritersGuild = static_cast<BuildingTypes>(playerCivilizationInfo.getCivilizationBuildings(GC.getInfoTypeForString("BUILDINGCLASS_WRITERS_GUILD")));
	BuildingTypes eArtistsGuild = static_cast<BuildingTypes>(playerCivilizationInfo.getCivilizationBuildings(GC.getInfoTypeForString("BUILDINGCLASS_ARTISTS_GUILD")));
	BuildingTypes eMusiciansGuild = static_cast<BuildingTypes>(playerCivilizationInfo.getCivilizationBuildings(GC.getInfoTypeForString("BUILDINGCLASS_MUSICIANS_GUILD")));

	if (eWritersGuild != NO_BUILDING)
	{
		CvBuildingEntry* pkWritersGuildInfo = GC.getBuildingInfo(eWritersGuild);
		if (pPlayer->HasTech(static_cast<TechTypes>(pkWritersGuildInfo->GetPrereqAndTech())))
		{
			if (!pPlayer->HasBuildingClass(pkWritersGuildInfo->GetBuildingClassType()))
			{
				return true;
			}
		}
	}

	if (eArtistsGuild != NO_BUILDING)
	{
		CvBuildingEntry* pkArtistsGuildInfo = GC.getBuildingInfo(eArtistsGuild);
		if (pPlayer->HasTech(static_cast<TechTypes>(pkArtistsGuildInfo->GetPrereqAndTech())))
		{
			if (!pPlayer->HasBuildingClass(pkArtistsGuildInfo->GetBuildingClassType()))
			{
				return true;
			}
		}
	}

	if (eMusiciansGuild != NO_BUILDING)
	{
		CvBuildingEntry* pkMusiciansGuildInfo = GC.getBuildingInfo(eMusiciansGuild);
		if (pPlayer->HasTech(static_cast<TechTypes>(pkMusiciansGuildInfo->GetPrereqAndTech())))
		{
			if (!pPlayer->HasBuildingClass(pkMusiciansGuildInfo->GetBuildingClassType()))
			{
				return true;
			}
		}
	}

	return false;
}

/// We have the tech for guilds but haven't built them yet
bool EconomicAIHelpers::IsTestStrategy_StartedPiety(CvPlayer* pPlayer)
{
	bool bRtnValue = false;

	PolicyBranchTypes eBranch = (PolicyBranchTypes)GC.getInfoTypeForString("POLICY_BRANCH_PIETY", true);
	if (eBranch != NO_POLICY_BRANCH_TYPE)
	{
		if (pPlayer->GetPlayerPolicies()->IsPolicyBranchUnlocked(eBranch))
		{
			return true;
		}
	}

	return bRtnValue;
}

bool EconomicAIHelpers::CannotMinorCiv(CvPlayer* pPlayer, EconomicAIStrategyTypes eStrategy)
{
	if (!pPlayer->isMinorCiv() || eStrategy == NO_ECONOMICAISTRATEGY)
		return false;

	CvEconomicAIStrategyXMLEntry* pkStrategyInfo = pPlayer->GetEconomicAI()->GetEconomicAIStrategies()->GetEntry(eStrategy);
	return pkStrategyInfo->IsNoMinorCivs();
}
