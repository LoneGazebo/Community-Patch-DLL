/*	-------------------------------------------------------------------------------------------------------
	© 1991-2012 Take-Two Interactive Software and its subsidiaries.  Developed by Firaxis Games.  
	Sid Meier's Civilization V, Civ, Civilization, 2K Games, Firaxis Games, Take-Two Interactive Software 
	and their respective logos are all trademarks of Take-Two interactive Software, Inc.  
	All other marks and trademarks are the property of their respective owners.  
	All rights reserved. 
	------------------------------------------------------------------------------------------------------- */
#pragma once

#ifndef CIV5_TRAIT_CLASSES_H
#define CIV5_TRAIT_CLASSES_H

#include "CustomMods.h"

struct FreeResourceXCities
{
	FreeResourceXCities():
		m_iNumCities(0),
		m_iResourceQuantity(0)
	{};

	template<typename FreeResourceXCitiesT, typename Visitor>
	static void Serialize(FreeResourceXCitiesT& freeResourceXCities, Visitor& visitor);

	int m_iNumCities;
	int m_iResourceQuantity;
};

struct MayaBonusChoice
{
	MayaBonusChoice():
		m_eUnitType(NO_UNIT),
		m_iBaktunJustFinished(0)
	{};

	MayaBonusChoice(const MayaBonusChoice& in)
	{
		m_eUnitType = in.m_eUnitType;
		m_iBaktunJustFinished = in.m_iBaktunJustFinished;
	};

	template<typename MayaBonusChoiceT, typename Visitor>
	static void Serialize(MayaBonusChoiceT& mayaBonusChoiceT, Visitor& visitor);

	UnitTypes m_eUnitType;
	int m_iBaktunJustFinished;
};

FDataStream& operator<<(FDataStream&, const MayaBonusChoice&);
FDataStream& operator>>(FDataStream&, MayaBonusChoice&);

struct TradeRouteProductionSiphon
{
	TradeRouteProductionSiphon() :
		m_iSiphonPercent(0),
		m_iPercentIncreaseWithOpenBorders(0)
	{};

	bool IsHaveProductionSiphon()
	{
		return m_iSiphonPercent != 0 || m_iPercentIncreaseWithOpenBorders != 0;
	}

	template<typename TradeRouteProductionSiphonT, typename Visitor>
	static void Serialize(TradeRouteProductionSiphonT& tradeRouteProductionSiphon, Visitor& visitor);

	int m_iSiphonPercent;
	int m_iPercentIncreaseWithOpenBorders;
};

FDataStream& operator<<(FDataStream&, const TradeRouteProductionSiphon&);
FDataStream& operator>>(FDataStream&, TradeRouteProductionSiphon&);

struct AlternateResourceTechs
{
	AlternateResourceTechs() :
		m_eTechReveal(NO_TECH),
		m_eTechCityTrade(NO_TECH)
	{};

	bool IsAlternateResourceTechs()
	{
		return m_eTechReveal != NO_TECH || m_eTechCityTrade != NO_TECH;
	}

	template<typename AlternateResourceTechsT, typename Visitor>
	static void Serialize(AlternateResourceTechsT& alternateResourceTechs, Visitor& visitor);

	TechTypes m_eTechReveal;
	TechTypes m_eTechCityTrade;
};

FDataStream& operator<<(FDataStream&, const AlternateResourceTechs&);
FDataStream& operator>>(FDataStream&, AlternateResourceTechs&);

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
//  CLASS:      CvTraitEntry
//!  \brief		A single entry in the trait XML file
//
//!  Key Attributes:
//!  - Used to be called CvTraitInfo
//!  - Populated from XML\Civilizations\CIV5Traits.xml
//!  - Array of these contained in CvTraitXMLEntries class
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
class CvTraitEntry: public CvBaseInfo
{
public:
	CvTraitEntry(void);
	virtual ~CvTraitEntry(void);

	int GetLevelExperienceModifier() const;
	int GetGreatPeopleRateModifier() const;
	int GetGreatScientistRateModifier() const;
	int GetGreatGeneralRateModifier() const;
	int GetGreatGeneralExtraBonus() const;
	int GetGreatPersonGiftInfluence() const;
	int GetMaxGlobalBuildingProductionModifier() const;
	int GetMaxTeamBuildingProductionModifier() const;
	int GetMaxPlayerBuildingProductionModifier() const;
	int GetCityUnhappinessModifier() const;
	int GetPopulationUnhappinessModifier() const;
	int GetCityStateBonusModifier() const;
	int GetCityStateFriendshipModifier() const;
	int GetCityStateRecoveryModifier() const;
	int GetCityStateCombatModifier() const;
	int GetLandBarbarianConversionPercent() const;
	int GetLandBarbarianConversionExtraUnits() const;
	int GetSeaBarbarianConversionPercent() const;
	int GetCapitalBuildingModifier() const;
	int GetPlotBuyCostModifier() const;
	int GetNationalPopReqModifier() const;
	int GetCityWorkingChange() const;
	int GetCityAutomatonWorkersChange() const;
	int GetPlotCultureCostModifier() const;
	int GetCultureFromKills() const;
	int GetFaithFromKills() const;
	int GetCityCultureBonus() const;
	int GetCapitalThemingBonusModifier() const;
	int GetPolicyCostModifier() const;
	int GetCityConnectionTradeRouteChange() const;
	int GetWonderProductionModifier() const;
	int GetPlunderModifier() const;
	int GetImprovementMaintenanceModifier() const;
	int GetRouteBuilderCostModifier() const;
	int GetGoldenAgeDurationModifier() const;
	int GetGoldenAgeMoveChange() const;
	int GetGoldenAgeCombatModifier() const;
	int GetGoldenAgeTourismModifier() const;
	int GetExtraEmbarkMoves() const;
	int GetFreeUnitClassType() const;
	int GetNaturalWonderFirstFinderGold() const;
	int GetNaturalWonderSubsequentFinderGold() const;
	int GetNaturalWonderYieldModifier() const;
	int GetNaturalWonderHappinessModifier() const;
	int GetNearbyImprovementCombatBonus() const;
	int GetNearbyImprovementBonusRange() const;
	int GetCultureBuildingYieldChange() const;
	int GetWarWearinessModifier() const;
	int GetEnemyWarWearinessModifier() const;
	int GetCombatBonusVsHigherPop() const;
	bool IsBuyOwnedTiles() const;
	bool IsNewCitiesStartWithCapitalReligion() const;
	bool IsForeignReligionSpreadImmune() const;
	int GetXPBonusFromGreatPersonBirth() const;
	int GetUnitHealFromGreatPersonBirth() const;
	int GetBullyMilitaryStrengthModifier() const;
	int GetBullyValueModifier() const;
	bool IgnoreBullyPenalties() const;
	bool IsDiplomaticMarriage() const;
	bool IsAdoptionFreeTech() const;
	bool IsGPWLTKD() const;
	bool IsGreatWorkWLTKD() const;
	bool IsExpansionWLTKD() const;
	bool IsTradeRouteOnly() const;
	bool IsKeepConqueredBuildings() const;
	bool IsMountainPass() const;
	bool IsUniqueBeliefsOnly() const;
	bool IsNoNaturalReligionSpread() const;
	bool IsNoOpenTrade() const;
	bool IsGoldenAgeOnWar() const;
	bool IsUnableToCancelRazing() const;
	int GetWLTKDGPImprovementModifier() const;
	int GetGrowthBoon() const;
	int GetAllianceCSDefense() const;
	int GetAllianceCSStrength() const;
	int GetTourismGABonus() const;
	int GetTourismToGAP() const;
	int GetGoldToGAP() const;
	int GetInfluenceMeetCS() const;
	int GetMultipleAttackBonus() const;
	int GetCityConquestGWAM() const;
	int GetEventTourismBoost() const;
	int GetReligionSpreadTourism() const;
	int GetEventGP() const;
	int GetWLTKDCulture() const;
	int GetWLTKDGATimer() const;
	int GetWLTKDUnhappinessNeedsMod() const;
	int GetStartingSpies() const;
	int GetSpyOffensiveStrengthModifier() const;
	int GetSpyMoveRateBonus() const;
	int GetSpySecurityModifier() const;
	int GetSpyExtraRankBonus() const;
	int GetQuestYieldModifier() const;
	int GetWonderProductionModifierToBuilding() const;
	int GetPolicyGEorGM() const;
	int GetGoldenAgeGarrisonedCityRangeStrikeModifier() const;
	bool IsBestUnitSpawnOnImprovementDOW() const;
	ImprovementTypes GetBestSpawnUnitImprovement() const;
	int GetGGGARateFromDenunciationsAndWars() const;
	bool IsTradeRouteMinorInfluenceAdmiralPoints() const;
	bool IsProductionModFromNumSpecialists() const;
	int GetConquestOfTheWorldCityAttack() const;
	bool IsConquestOfTheWorld() const;
	bool IsFreeUpgrade() const;
	bool IsWarsawPact() const;
	PromotionTypes GetEnemyWarSawPactPromotion() const;
	bool IsFreeZuluPikemanToImpi() const;
	bool IsPermanentYieldsDecreaseEveryEra() const;
	bool IsImportsCountTowardsMonopolies() const;
	bool IsCanPurchaseNavalUnitsFaith() const;
	int GetPuppetYieldAndSupplyModifierChange() const;
	int GetSharedReligionTourismModifier() const;
	int GetExtraMissionaryStrength() const;
	bool IsCanGoldInternalTradeRoutes() const;
	bool IsAnnexedCityStatesGiveYields() const;
	int GetExtraTradeRoutesPerXOwnedCities() const;
	int GetExtraTradeRoutesPerXOwnedVassals() const;
	int GetMinorInfluencePerGiftedUnit() const;
	bool IsCapitalOnly() const;
	int GetInvestmentModifier() const;
	int GetCombatBonusVsHigherTech() const;
	int GetCombatBonusVsLargerCiv() const;
	int GetLandUnitMaintenanceModifier() const;
	int GetNavalUnitMaintenanceModifier() const;
	int GetRazeSpeedModifier() const;
	int GetDOFGreatPersonModifier() const;
	int GetLuxuryHappinessRetention() const;
	int GetExtraSupply() const;
	int GetExtraSupplyPerCity() const;
	int GetExtraSupplyPerPopulation() const;
	int GetExtraSpies() const;
	int GetUnresearchedTechBonusFromKills() const;
	int GetExtraFoundedCityTerritoryClaimRange() const;
	int GetExtraConqueredCityTerritoryClaimRange() const;
	int GetExtraTenetsFirstAdoption() const;
	int GetMonopolyModFlat() const;
	int GetMonopolyModPercent() const;
	int GetFreeSocialPoliciesPerEra() const;
	int GetNumTradeRoutesModifier() const;
	int GetTradeRouteResourceModifier() const;
	int GetUniqueLuxuryCities() const;
	int GetUniqueLuxuryQuantity() const;
	int GetWorkerSpeedModifier() const;
	int GetAfraidMinorPerTurnInfluence() const;
	int GetLandTradeRouteRangeBonus() const;
	int GetSeaTradeRouteRangeBonus() const;
	int GetTradeReligionModifier() const;
	int GetTradeBuildingModifier() const;
	int GetNumFreeBuildings() const;
	TechTypes GetFreeBuildingPrereqTech() const;
	TechTypes GetCapitalFreeBuildingPrereqTech() const;

	TechTypes GetFreeUnitPrereqTech() const;
	ImprovementTypes GetCombatBonusImprovement() const;
	BuildingTypes GetFreeBuilding() const;
	BuildingTypes GetFreeCapitalBuilding() const;
	UnitTypes GetFreeUnitOnConquest() const;
	BuildingTypes GetFreeBuildingOnConquest() const;
	bool IsBullyAnnex() const;
	int GetBullyYieldMultiplierAnnex() const;
	bool IsFightWellDamaged() const;
	bool IsWoodlandMovementBonus() const;
	bool IsRiverMovementBonus() const;
	bool IsFasterInHills() const;
	bool IsEmbarkedAllWater() const;
	const CvString& GetEmbarkedUnitArtDefine() const;
	bool IsEmbarkedToLandFlatCost() const;
	bool IsNoHillsImprovementMaintenance() const;
	bool IsTechBoostFromCapitalScienceBuildings() const;
	bool IsArtistGoldenAgeTechBoost() const;
	bool IsStaysAliveZeroCities() const;
	bool IsFaithFromUnimprovedForest() const;
	bool IsAnyBelief() const;
	bool IsAlwaysReligion() const;
	bool IsNoTradeRouteProximityPenalty() const;
	bool IsNoTradeRouteDestinationRestriction() const;
	bool IsCanPlunderWithoutWar() const;
	bool IsBonusReligiousBelief() const;
	bool IsAbleToAnnexCityStates() const;
	bool IsCrossesMountainsAfterGreatGeneral() const;
	bool IsCrossesIce() const;
	bool IsGGFromBarbarians() const;
	bool IsMayaCalendarBonuses() const;
	bool IsNoAnnexing() const;
	bool IsTechFromCityConquer() const;
	bool IsUniqueLuxuryRequiresNewArea() const;
	bool IsRiverTradeRoad() const;
	bool IsAngerFreeIntrusionOfCityStates() const;

	const char* getShortDescription() const;
	void setShortDescription(const char* szVal);

	int GetBasicNeedsMedianModifier() const;
	int GetGoldMedianModifier() const;
	int GetScienceMedianModifier() const;
	int GetCultureMedianModifier() const;
	int GetReligiousUnrestModifier() const;
	bool IsNoConnectionUnhappiness() const;
	bool IsNoReligiousStrife() const;
	bool IsEraScaling() const;
	bool IsOddEraScaler() const;
	int GetFractionalEraScaler() const;
	int GetWonderProductionModGA() const;
	int GetCultureBonusModifierConquest() const;
	int GetProductionBonusModifierConquest() const;

	// Arrays
	int GetExtraYieldThreshold(int i) const;
	int GetYieldChange(int i) const;
	int GetYieldChangeStrategicResources(int i) const;
	int GetYieldChangeNaturalWonder(int i) const;
	int GetYieldChangePerTradePartner(int i) const;
	int GetYieldChangeIncomingTradeRoute(int i) const;
	int GetYieldModifier(int i) const;
	int GetStrategicResourceQuantityModifier(int i) const;
	int GetObsoleteTech() const;
	int GetPrereqTech() const;
	int GetObsoleteBelief() const;
	int GetPrereqBelief() const;
	int GetObsoletePolicy() const;
	int GetPrereqPolicy() const;
	int GetResourceQuantityModifier(int i) const;
	int GetNumFreeResourceOnWorldWonderCompletion(int i) const;
	int GetMovesChangeUnitCombat(const int unitCombatID) const;
	int GetMovesChangeUnitClass(const int unitClassID) const;
	int GetGAPToYield(int i) const;
	int GetMountainRangeYield(int i) const;
	int GetNumPledgeDomainProductionModifier(DomainTypes eDomain) const;
	int GetDomainFreeExperienceModifier(DomainTypes eDomain) const;
	int GetGreatPersonProgressFromPolicyUnlock(GreatPersonTypes eIndex) const;
	int GetGreatPersonProgressFromKills(GreatPersonTypes eIndex) const;
	int GetRandomGreatPersonProgressFromKills(GreatPersonTypes eIndex) const;
	int GetFreeUnitClassesDOW(UnitClassTypes eUnitClass) const;
	int GetYieldFromTileEarnTerrainType(TerrainTypes eIndex1, YieldTypes eIndex2) const;
	int GetYieldFromTilePurchaseTerrainType(TerrainTypes eIndex1, YieldTypes eIndex2) const;
	int GetYieldFromTileConquest(TerrainTypes eIndex1, YieldTypes eIndex2) const;
	int GetYieldFromTileCultureBomb(TerrainTypes eIndex1, YieldTypes eIndex2) const;
	int GetYieldFromTileStealCultureBomb(TerrainTypes eIndex1, YieldTypes eIndex2) const;
	int GetYieldFromTileSettle(TerrainTypes eIndex1, YieldTypes eIndex2) const;
	int GetYieldChangePerImprovementBuilt(ImprovementTypes eIndex1, YieldTypes eIndex2) const;
	int GetYieldFromBarbarianCampClear(YieldTypes eIndex1, bool bEraScaling) const;
	int GetMaintenanceModifierUnitCombat(const int unitCombatID) const;
	int GetImprovementYieldChanges(ImprovementTypes eIndex1, YieldTypes eIndex2) const;
	int GetPlotYieldChanges(PlotTypes eIndex1, YieldTypes eIndex2) const;
	int GetYieldFromLevelUp(int i) const;
	int GetYieldFromHistoricEvent(int i) const;
	int GetYieldFromXMilitaryUnits(int i) const;
	int GetYieldFromOwnPantheon(int i) const;
	std::pair<int, int> GetTradeRouteEndYield(YieldTypes eYield) const;
	int GetYieldFromRouteMovement(int i) const;
	int GetYieldFromExport(int i) const;
	int GetYieldFromImport(int i) const;
	int GetYieldFromTilePurchase(int i) const;
	int GetYieldFromTileEarn(int i) const;
	int GetYieldFromCSAlly(int i) const;
	int GetYieldFromCSFriend(int i) const;
	int GetYieldFromSettle(int i) const;
	int GetYieldFromConquest(int i) const;
	int GetYieldFromCityDamageTimes100(int i) const;
	int GetPurchasedUnitsBonusXP() const;
	int GetVotePerXCSAlliance() const;
	int GetVotePerXCSFollowingYourReligion() const;
	int GetChanceToConvertReligiousUnits() const;
	int GetGoldenAgeFromVictory() const;
	bool IsFreeGreatWorkOnConquest() const;
	bool IsPopulationBoostReligion() const;
	bool StartsWithPantheon() const;
	bool IsProphetFervor() const;
	bool IsCombatBoostNearNaturalWonder() const;
	int GetFreePolicyPerXTechs() const;
	EraTypes GetGPFaithPurchaseEra() const;
	int GetFaithCostModifier() const;
	int GetYieldFromRouteMovementInForeignTerritory(YieldTypes eIndex, bool bTradePartner) const;
	int GetBuildingClassYieldChanges(BuildingClassTypes eIndex1, YieldTypes eIndex2) const;
	int GetCapitalYieldChanges(int i) const;
	int GetCityYieldChanges(int i) const;
	int GetPermanentYieldChangeWLTKD(int i) const;
	int GetCoastalCityYieldChanges(int i) const;
	int GetGreatWorkYieldChanges(int i) const;
	int GetArtifactYieldChanges(int i) const;
	int GetArtYieldChanges(int i) const;
	int GetLitYieldChanges(int i) const;
	int GetMusicYieldChanges(int i) const;
	int GetSeaPlotYieldChanges(int i) const;
	int GetFeatureYieldChanges(FeatureTypes eIndex1, YieldTypes eIndex2) const;
	int GetResourceYieldChanges(ResourceTypes eIndex1, YieldTypes eIndex2) const;
	int GetLuxuryYieldChanges(int i) const;
	std::map<int, std::map<int, int>> GetResourceYieldChangesFromGoldenAge();
	std::map<int, std::map<int, int>> GetResourceYieldChangesFromGoldenAgeCap();
	int GetTerrainYieldChanges(TerrainTypes eIndex1, YieldTypes eIndex2) const;
	int GetYieldFromKills(YieldTypes eYield) const;
	int GetYieldFromBarbarianKills(YieldTypes eYield) const;
	int GetYieldFromMinorDemand(YieldTypes eYield) const;
	int GetYieldFromLuxuryResourceGain(YieldTypes eYield) const;
	int GetYieldChangeTradeRoute(int i) const;
	int GetYieldChangeWorldWonder(int i) const;
	int GetTradeRouteYieldChange(DomainTypes eIndex1, YieldTypes eIndex2) const;
	int GetSpecialistYieldChanges(SpecialistTypes eIndex1, YieldTypes eIndex2) const;
	int GetGreatPersonExpendedYield(GreatPersonTypes eIndex1, YieldTypes eIndex2) const;
	int GetGreatPersonBornYield(GreatPersonTypes eIndex1, YieldTypes eIndex2) const;
	int GetGoldenAgeGreatPersonRateModifier(GreatPersonTypes eGreatPerson) const;
	int GetPerPuppetGreatPersonRateModifier(GreatPersonTypes eGreatPerson) const;
	int GetGreatPersonCostReduction(GreatPersonTypes eGreatPerson) const;
	int GetGreatPersonGWAM(GreatPersonTypes eGreatPerson) const;
	int GetGoldenAgeFromGreatPersonBirth(GreatPersonTypes eGreatPerson) const;
	int GetCityYieldFromUnimprovedFeature(FeatureTypes eIndex1, YieldTypes eIndex2) const;
	int GetUnimprovedFeatureYieldChanges(FeatureTypes eIndex1, YieldTypes eIndex2) const;
	FreeResourceXCities GetFreeResourceXCities(ResourceTypes eResource) const;

	bool IsFreePromotionUnitCombat(const int promotionID, const int unitCombatID) const;
	bool IsSpecialUpgradeUnitClass(const int unitClassesID, const int unitID) const;
	bool IsFreePromotionUnitClass(const int promotionID, const int unitClassID) const;
	int GetGoldenAgeYieldModifier(const int iYield) const;
	std::pair<int, bool> GetUnitCombatProductionCostModifier(const int unitCombatID) const;
	int GetNonSpecialistFoodChange() const;
	bool IsNoBuild(BuildTypes eBuild) const;
	int GetDomainProductionModifiersPerSpecialist(DomainTypes eDomain) const;
	bool UnitClassCanBuild(const int buildID, const int unitClassID) const;
	bool TerrainClaimBoost(TerrainTypes eTerrain);
	const set<int>& GetFreePromotions() const
	{
		return m_siFreePromotions;
	}
	TradeRouteProductionSiphon GetTradeRouteProductionSiphon(const bool bInternationalOnly) const;
	AlternateResourceTechs GetAlternateResourceTechs(const ResourceTypes eResource) const;
	bool IsObsoleteByTech(TeamTypes eTeam);
	bool IsEnabledByTech(TeamTypes eTeam);
	bool IsObsoleteByBelief(PlayerTypes ePlayer);
	bool IsEnabledByBelief(PlayerTypes ePlayer);
	bool IsObsoleteByPolicy(PlayerTypes ePlayer);
	bool IsEnabledByPolicy(PlayerTypes ePlayer);

	bool NoTrain(UnitClassTypes eUnitClassType);

	const map<int, vector<int>>& GetYieldChangesPerLandConnectedCityTimes100() const
	{
		return m_mviYieldChangePerLandConnectedCityTimes100;
	}

	virtual bool CacheResults(Database::Results& kResults, CvDatabaseUtility& kUtility);

protected:

	int m_iLevelExperienceModifier;
	int m_iGreatPeopleRateModifier;
	int m_iGreatScientistRateModifier;
	int m_iGreatGeneralRateModifier;
	int m_iGreatGeneralExtraBonus;
	int m_iGreatPersonGiftInfluence;
	int m_iMaxGlobalBuildingProductionModifier;
	int m_iMaxTeamBuildingProductionModifier;
	int m_iMaxPlayerBuildingProductionModifier;
	int m_iCityUnhappinessModifier;
	int m_iPopulationUnhappinessModifier;
	int m_iCityStateBonusModifier;
	int m_iCityStateFriendshipModifier;
	int m_iCityStateRecoveryModifier;
	int m_iCityStateCombatModifier;
	int m_iLandBarbarianConversionPercent;
	int m_iLandBarbarianConversionExtraUnits;
	int m_iSeaBarbarianConversionPercent;
	int m_iCapitalBuildingModifier;
	int m_iPlotBuyCostModifier;
	int m_iNationalPopReqModifier;
	int m_iCityWorkingChange;
	int m_iCityAutomatonWorkersChange;
	int m_iPlotCultureCostModifier;
	int m_iCultureFromKills;
	int m_iFaithFromKills;
	int m_iCityCultureBonus;
	int m_iCapitalThemingBonusModifier;
	int m_iPolicyCostModifier;
	int m_iCityConnectionTradeRouteChange;
	int m_iWonderProductionModifier;
	int m_iPlunderModifier;
	int m_iImprovementMaintenanceModifier;
	int m_iRouteBuilderCostModifier;
	int m_iGoldenAgeDurationModifier;
	int m_iGoldenAgeMoveChange;
	int m_iGoldenAgeCombatModifier;
	int m_iGoldenAgeTourismModifier;
	int m_iGoldenAgeGreatArtistRateModifier;
	int m_iGoldenAgeGreatMusicianRateModifier;
	int m_iGoldenAgeGreatWriterRateModifier;
	int m_iObsoleteTech;
	int m_iPrereqTech;
	int m_iObsoleteBelief;
	int m_iPrereqBelief;
	int m_iObsoletePolicy;
	int m_iPrereqPolicy;
	int m_iExtraEmbarkMoves;
	int m_iFreeUnitClassType;
	int m_iNaturalWonderFirstFinderGold;
	int m_iNaturalWonderSubsequentFinderGold;
	int m_iNaturalWonderYieldModifier;
	int m_iNaturalWonderHappinessModifier;
	int m_iNearbyImprovementCombatBonus;
	int m_iNearbyImprovementBonusRange;
	int m_iCultureBuildingYieldChange;
	int m_iWarWearinessModifier;
	int m_iEnemyWarWearinessModifier;
	int m_iCombatBonusVsHigherPop;
	bool m_bBuyOwnedTiles;
	bool m_bNewCitiesStartWithCapitalReligion;
	bool m_bNoSpread;
	int m_iXPBonusFromGreatPersonBirth;
	int m_iUnitHealFromGreatPersonBirth;
	int m_iBullyMilitaryStrengthModifier;
	int m_iBullyValueModifier;
	bool m_bIgnoreBullyPenalties;
	bool m_bDiplomaticMarriage;
	bool m_bAdoptionFreeTech;
	bool m_bGPWLTKD;
	bool m_bGreatWorkWLTKD;
	bool m_bExpansionWLTKD;
	bool m_bTradeRouteOnly;
	bool m_bKeepConqueredBuildings;
	bool m_bMountainPass;
	bool m_bWorkersMountainPass; // unused. todo: remove
	bool m_bUniqueBeliefsOnly;
	int m_iGrowthBoon;
	int m_iWLTKDGPImprovementModifier;
	int m_iAllianceCSDefense;
	int m_iAllianceCSStrength;
	int m_iTourismGABonus;
	bool m_bNoNaturalReligionSpread;
	bool m_bNoOpenTrade;
	bool m_bGoldenAgeOnWar;
	bool m_bUnableToCancelRazing;
	int m_iTourismToGAP;
	int m_iGoldToGAP;
	int m_iInfluenceMeetCS;
	int m_iMultipleAttackBonus;
	int m_iCityConquestGWAM;
	int m_iEventTourismBoost;
	int m_iReligionSpreadTourism;
	int m_iEventGP;
	int m_iWonderProductionModifierToBuilding;
	int m_iPolicyGEorGM;
	int m_iGAGarrisonCityRangeStrikeModifier;
	bool m_bBestUnitSpawnOnImpDOW;
	ImprovementTypes m_iBestUnitImprovement;
	int m_iGGGARateFromDenunciationsAndWars;
	bool m_bTradeRouteMinorInfluenceAP;
	bool m_bProdModFromNumSpecialists;
	int m_iConquestOfTheWorldCityAttack;
	bool m_bConquestOfTheWorld;
	bool m_bFreeUpgrade;
	bool m_bWarsawPact;
	int m_iEnemyWarSawPactPromotion;
	bool m_bFreeZuluPikemanToImpi;
	bool m_bPermanentYieldsDecreaseEveryEra;
	bool m_bImportsCountTowardsMonopolies;
	bool m_bCanPurchaseNavalUnitsFaith;
	int m_iPuppetYieldAndSupplyModifierChange;
	int m_iSharedReligionTourismModifier;
	int m_iExtraMissionaryStrength;
	bool m_bCanGoldInternalTradeRoutes;
	bool m_bAnnexedCityStatesGiveYields;
	int m_iExtraTradeRoutesPerXOwnedCities;
	int m_iExtraTradeRoutesPerXOwnedVassals;
	int m_iMinorInfluencePerGiftedUnit;
	bool m_bIsCapitalOnly;
	int m_iInvestmentModifier;
	int m_iCombatBonusVsHigherTech;
	int m_iCombatBonusVsLargerCiv;
	int m_iLandUnitMaintenanceModifier;
	int m_iNavalUnitMaintenanceModifier;
	int m_iRazeSpeedModifier;
	int m_iDOFGreatPersonModifier;
	int m_iLuxuryHappinessRetention;
	int m_iExtraSupply;
	int m_iExtraSupplyPerCity;
	int m_iExtraSupplyPerPopulation;
	int m_iExtraSpies;
	int m_iUnresearchedTechBonusFromKills;
	int m_iExtraFoundedCityTerritoryClaimRange;
	int m_iExtraConqueredCityTerritoryClaimRange;
	int m_iExtraTenetsFirstAdoption;
	int m_iMonopolyModFlat;
	int m_iMonopolyModPercent;
	int m_iFreeSocialPoliciesPerEra;
	int m_iNumTradeRoutesModifier;
	int m_iTradeRouteResourceModifier;
	int m_iUniqueLuxuryCities;
	int m_iUniqueLuxuryQuantity;
	int m_iWorkerSpeedModifier;
	int m_iAfraidMinorPerTurnInfluence;
	int m_iLandTradeRouteRangeBonus;
	int m_iSeaTradeRouteRangeBonus;
	int m_iTradeReligionModifier;
	int m_iTradeBuildingModifier;
	int m_iNumFreeBuildings;
	int m_iWLTKDCulture;
	int m_iWLTKDGATimer;
	int m_iWLTKDUnhappinessNeedsMod;
	int m_iStartingSpies;
	int m_iSpyOffensiveStrengthModifier;
	int m_iSpyMoveRateBonus;
	int m_iSpySecurityModifier;
	int m_iSpyExtraRankBonus;
	int m_iQuestYieldModifier;

	TechTypes m_eFreeUnitPrereqTech;
	ImprovementTypes m_eCombatBonusImprovement;
	BuildingTypes m_eFreeBuilding;
	BuildingTypes m_eFreeCapitalBuilding;
	TechTypes m_eFreeBuildingPrereqTech;
	TechTypes m_eCapitalFreeBuildingPrereqTech;
	UnitTypes m_eFreeUnitOnConquest;
	BuildingTypes m_eFreeBuildingOnConquest;
	bool m_bBullyAnnex;
	int m_iBullyYieldMultiplierAnnex;
	bool m_bFightWellDamaged;
	bool m_bWoodlandMovementBonus;
	bool m_bRiverMovementBonus;
	bool m_bFasterInHills;
	bool m_bEmbarkedAllWater;
	bool m_bEmbarkedToLandFlatCost;
	bool m_bNoHillsImprovementMaintenance;
	bool m_bTechBoostFromCapitalScienceBuildings;
	bool m_bArtistGoldenAgeTechBoost;
	bool m_bStaysAliveZeroCities;
	bool m_bFaithFromUnimprovedForest;
	bool m_bAnyBelief;
	bool m_bAlwaysReligion;
	bool m_bNoTradeRouteProximityPenalty;
	bool m_bNoTradeRouteDestinationRestriction;
	bool m_bCanPlunderWithoutWar;
	bool m_bBonusReligiousBelief;
	bool m_bAbleToAnnexCityStates;
	bool m_bCrossesMountainsAfterGreatGeneral;
	bool m_bCrossesIce;
	bool m_bGGFromBarbarians;
	bool m_bMayaCalendarBonuses;
	bool m_bNoAnnexing;
	bool m_bTechFromCityConquer;
	bool m_bUniqueLuxuryRequiresNewArea;
	bool m_bRiverTradeRoad;
	bool m_bAngerFreeIntrusionOfCityStates;
	int m_iBasicNeedsMedianModifier;
	int m_iGoldMedianModifier;
	int m_iScienceMedianModifier;
	int m_iCultureMedianModifier;
	int m_iReligiousUnrestModifier;
	bool m_bNoConnectionUnhappiness;
	bool m_bIsNoReligiousStrife;
	bool m_bIsEraScaling;
	bool m_bIsOddEraScaler;
	int m_iFractionalEraScaler;
	int m_iWonderProductionModGA;
	int m_iCultureBonusModifierConquest;
	int m_iProductionBonusModifierConquest;

	CvString m_strShortDescription;
	CvString m_strEmbarkedUnitArtDefine;

	// Arrays
	int* m_paiExtraYieldThreshold;
	int* m_paiYieldChange;
	int* m_paiYieldChangeStrategicResources;
	int* m_paiYieldChangeNaturalWonder;
	int* m_paiYieldChangePerTradePartner;
	int* m_paiYieldChangeIncomingTradeRoute;
	int* m_paiYieldModifier;
	int* m_piStrategicResourceQuantityModifier;
	int* m_piResourceQuantityModifiers;
	int* m_piNumFreeResourceOnWorldWonderCompletion;
	int* m_piMovesChangeUnitCombats;
	int* m_paiGAPToYield;
	int* m_paiMountainRangeYield;
	int* m_piMovesChangeUnitClasses;
	Lazy2DArray m_ppiYieldFromTileEarnTerrainType;
	Lazy2DArray m_ppiYieldFromTilePurchaseTerrainType;
	Lazy2DArray m_ppiYieldFromTileConquest;
	Lazy2DArray m_ppiYieldFromTileCultureBomb;
	Lazy2DArray m_ppiYieldFromTileStealCultureBomb;
	Lazy2DArray m_ppiYieldFromTileSettle;
	Lazy2DArray m_ppiYieldChangePerImprovementBuilt;
	std::map<int, std::map<bool, int>> m_pbiYieldFromBarbarianCampClear;
	int* m_piMaintenanceModifierUnitCombats;
	Lazy2DArray m_ppiImprovementYieldChanges;
	Lazy2DArray m_ppiPlotYieldChanges;
	int* m_piYieldFromLevelUp;
	int* m_piYieldFromHistoricEvent;
	int* m_piYieldFromOwnPantheon;
	int* m_piYieldFromXMilitaryUnits;
	std::map<int, std::pair<int, int>> m_tradeRouteEndYield;
	int* m_piYieldFromRouteMovement;
	int* m_piYieldFromExport;
	int* m_piYieldFromImport;
	int* m_piYieldFromTilePurchase;
	int* m_piYieldFromTileEarn;
	int* m_piYieldFromCSAlly;
	int* m_piYieldFromCSFriend;
	int* m_piYieldFromSettle;
	int* m_piYieldFromConquest;
	int* m_piYieldFromCityDamageTimes100;
	int m_iPurchasedUnitsBonusXP;
	int m_iVotePerXCSAlliance;
	int m_iVotePerXCSFollowingFollowingYourReligion;
	int m_iChanceToConvertReligiousUnits;
	int m_iGoldenAgeFromVictory;
	int m_iFreePolicyPerXTechs;
	EraTypes m_eGPFaithPurchaseEra;
	int m_iFaithCostModifier;
	bool m_bFreeGreatWorkOnConquest;
	bool m_bPopulationBoostReligion;
	bool m_bStartsWithPantheon;
	bool m_bProphetFervor;
	bool m_bCombatBoostNearNaturalWonder;
	int* m_piNumPledgesDomainProdMod;
	int* m_piDomainFreeExperienceModifier;
	int* m_piGreatPersonProgressFromPolicyUnlock;
	std::map<int, int> m_piGreatPersonProgressFromKills;
	std::map<int, int> m_piRandomGreatPersonProgressFromKills;
	int* m_piFreeUnitClassesDOW;
	std::map<int, std::map<bool, int>> m_pbiYieldFromRouteMovementInForeignTerritory;
	Lazy2DArray m_ppiBuildingClassYieldChanges;
	int* m_piCapitalYieldChanges;
	int* m_piCityYieldChanges;
	int* m_piPermanentYieldChangeWLTKD;
	int* m_piCoastalCityYieldChanges;
	int* m_piGreatWorkYieldChanges;
	int* m_piArtifactYieldChanges;
	int* m_piArtYieldChanges;
	int* m_piLitYieldChanges;
	int* m_piMusicYieldChanges;
	int* m_piSeaPlotYieldChanges;
	Lazy2DArray m_ppiFeatureYieldChanges;
	Lazy2DArray m_ppiResourceYieldChanges;
	int* m_piLuxuryYieldChanges;
	std::map<int, std::map<int, int>> m_miResourceYieldChangesFromGoldenAge;
	std::map<int, std::map<int, int>> m_miResourceYieldChangesFromGoldenAgeCap;
	Lazy2DArray m_ppiTerrainYieldChanges;
	int* m_piYieldFromKills;
	int* m_piYieldFromBarbarianKills;
	int* m_piYieldFromMinorDemand;
	int* m_piYieldFromLuxuryResourceGain;
	int* m_piYieldChangeTradeRoute;
	int* m_piYieldChangeWorldWonder;
	Lazy2DArray m_ppiTradeRouteYieldChange;
	Lazy2DArray m_ppiSpecialistYieldChanges;
	Lazy2DArray m_ppiGreatPersonExpendedYield;
	Lazy2DArray m_ppiGreatPersonBornYield;
	int* m_piGreatPersonCostReduction;
	int* m_piGoldenAgeGreatPersonRateModifier;
	int* m_piPerPuppetGreatPersonRateModifier;
	int* m_piGreatPersonGWAM;
	Lazy2DArray m_ppiCityYieldFromUnimprovedFeature;
	int* m_piGoldenAgeFromGreatPersonBirth;
	Lazy2DArray m_ppiUnimprovedFeatureYieldChanges;

	std::multimap<int, int> m_FreePromotionUnitCombats;
	std::multimap<int, int> m_FreePromotionUnitClass;
	std::multimap<int, int> m_BuildsUnitClasses;
	std::vector<bool> m_abTerrainClaimBoost;
	std::multimap<int, int> m_piUpgradeUnitClass;
	std::map<int, int> m_piGoldenAgeYieldModifier;
	std::map<int, std::pair<int, bool>> m_pibUnitCombatProductionCostModifier;
	int m_iNonSpecialistFoodChange;
	std::vector<int> m_aiNoBuilds;
	std::map<int, int> m_piDomainProductionModifiersPerSpecialist;
	std::map<bool, TradeRouteProductionSiphon> m_biiTradeRouteProductionSiphon;
	std::map<int, AlternateResourceTechs> m_piiAlternateResourceTechs;
	std::vector<FreeResourceXCities> m_aFreeResourceXCities;
	std::vector<bool> m_abNoTrainUnitClass;
	map<int, vector<int>> m_mviYieldChangePerLandConnectedCityTimes100;

	set<int> m_siFreePromotions;

private:
	CvTraitEntry(const CvTraitEntry&);
	CvTraitEntry& operator=(const CvTraitEntry&);
};

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
//  CLASS:      CvTraitXMLEntries
//!  \brief		Game-wide information about civilization traits
//
//! Key Attributes:
//! - Plan is it will be contained in CvGameRules object within CvGame class
//! - Populated from XML\GameInfo\CIV5Traits.xml
//! - Contains an array of CvTraitEntry from the above XML file
//! - One instance for the entire game
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
class CvTraitXMLEntries
{
public:
	CvTraitXMLEntries(void);
	~CvTraitXMLEntries(void);

	// Accessor functions
	std::vector<CvTraitEntry*>& GetTraitEntries();
	int GetNumTraits();
	CvTraitEntry* GetEntry(int index);

	void DeleteArray();

private:
	std::vector<CvTraitEntry*> m_paTraitEntries;
};

struct FreeTraitUnit
{
	template<typename FreeTraitUnitT, typename Visitor>
	static void Serialize(FreeTraitUnitT& freeTraitUnit, Visitor& visitor);

	UnitTypes m_iFreeUnit;
	TechTypes m_ePrereqTech;
};

FDataStream& operator<<(FDataStream&, const FreeTraitUnit&);
FDataStream& operator>>(FDataStream&, FreeTraitUnit&);

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
//  CLASS:      CvPlayerTraits
//!  \brief		Information about the traits of a player
//
//!  Key Attributes:
//!  - One instance for each player
//!  - Accessed by any class that needs to check trait info
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
class CvPlayerTraits
{
public:
	CvPlayerTraits(void);
	~CvPlayerTraits(void);
	void Init(CvTraitXMLEntries* pTraits, CvPlayer* pPlayer);
	void Uninit();
	void Reset();
	void InitPlayerTraits();

	void SetIsWarmonger();
	void SetIsNerd();
	void SetIsTourism();
	void SetIsDiplomat();
	void SetIsExpansionist();
	void SetIsSmaller();
	void SetIsReligious();

	bool IsWarmonger() const
	{
		return m_bIsWarmonger;
	}
	bool IsNerd() const
	{
		return m_bIsNerd;
	}
	bool IsTourism() const
	{
		return m_bIsTourism;
	}
	bool IsDiplomat() const
	{
		return m_bIsDiplomat;
	}
	bool IsExpansionist() const
	{
		return m_bIsExpansionist;
	}
	bool IsSmaller() const
	{
		return m_bIsSmaller;
	}
	bool IsReligious() const
	{
		return m_bIsReligious;
	}

	bool HasTrait(TraitTypes eTrait) const;

	// Handles the different types of possible scaling defined below
	int CurrentEraScalingModifier() const;

	// Accessor functions
	int GetGreatPeopleRateModifier() const
	{
		return m_iGreatPeopleRateModifier;
	};
	int GetGreatScientistRateModifier() const
	{
		return m_iGreatScientistRateModifier;
	};
	int GetGreatGeneralRateModifier() const
	{
		return m_iGreatGeneralRateModifier;
	};
	int GetGreatGeneralExtraBonus() const
	{
		return m_iGreatGeneralExtraBonus;
	};
	int GetGreatPersonGiftInfluence() const
	{
		return m_iGreatPersonGiftInfluence;
	};
	int GetLevelExperienceModifier() const
	{
		return m_iLevelExperienceModifier;
	};
	int GetMaxGlobalBuildingProductionModifier() const
	{
		return m_iMaxGlobalBuildingProductionModifier;
	};
	int GetMaxTeamBuildingProductionModifier() const
	{
		return m_iMaxTeamBuildingProductionModifier;
	};
	int GetMaxPlayerBuildingProductionModifier() const
	{
		return m_iMaxPlayerBuildingProductionModifier;
	};
	int GetCityUnhappinessModifier() const
	{
		return m_iCityUnhappinessModifier;
	};
	int GetPopulationUnhappinessModifier() const
	{
		return m_iPopulationUnhappinessModifier;
	};
	int GetCityStateBonusModifier() const
	{
		return m_iCityStateBonusModifier;
	};
	int GetCityStateFriendshipModifier() const
	{
		return m_iCityStateFriendshipModifier;
	};
	int GetCityStateRecoveryModifier() const
	{
		return m_iCityStateRecoveryModifier;
	};
	int GetCityStateCombatModifier() const
	{
		return m_iCityStateCombatModifier;
	};
	int GetLandBarbarianConversionPercent() const
	{
		return m_iLandBarbarianConversionPercent;
	};
	int GetLandBarbarianConversionExtraUnits() const
	{
		return m_iLandBarbarianConversionExtraUnits;
	};
	int GetSeaBarbarianConversionPercent() const
	{
		return m_iSeaBarbarianConversionPercent;
	};
	int GetCapitalBuildingModifier() const
	{
		return m_iCapitalBuildingModifier;
	};
	int GetPlotBuyCostModifier() const
	{
		return m_iPlotBuyCostModifier;
	};
	int GetNationalPopReqModifier() const
	{
		return m_iNationalPopReqModifier;
	};
	int GetCityWorkingChange() const
	{
		return m_iCityWorkingChange;
	};
	int GetCityAutomatonWorkersChange() const
	{
		return m_iCityAutomatonWorkersChange;
	};
	int GetPlotCultureCostModifier() const
	{
		return m_iPlotCultureCostModifier;
	};
	int GetCultureFromKills() const
	{
		return m_iCultureFromKills;
	};
	int GetFaithFromKills() const
	{
		return m_iFaithFromKills;
	};
	int GetCityCultureBonus() const
	{
		return m_iCityCultureBonus;
	};
	int GetCapitalThemingBonusModifier() const
	{
		return m_iCapitalThemingBonusModifier;
	}
	int GetPolicyCostModifier() const
	{
		return m_iPolicyCostModifier;
	};
	int GetCityConnectionTradeRouteChange() const
	{
		return m_iCityConnectionTradeRouteChange;
	};
	int GetWonderProductionModifier() const
	{
		return m_iWonderProductionModifier;
	};
	int GetPlunderModifier() const
	{
		return m_iPlunderModifier;
	};
	int GetImprovementMaintenanceModifier() const
	{
		return m_iImprovementMaintenanceModifier;
	};
	int GetRouteBuilderCostModifier() const
	{
		return m_iRouteBuilderCostModifier;
	};
	int GetGoldenAgeDurationModifier() const
	{
		return m_iGoldenAgeDurationModifier;
	};
	int GetGoldenAgeMoveChange() const
	{
		return m_iGoldenAgeMoveChange;
	};
	int GetGoldenAgeCombatModifier() const
	{
		return m_iGoldenAgeCombatModifier;
	};
	int GetGoldenAgeTourismModifier() const
	{
		return m_iGoldenAgeTourismModifier;
	};
	int GetExtraEmbarkMoves() const
	{
		return m_iExtraEmbarkMoves;
	};
	int GetFirstFreeUnit(TechTypes eTech);
	int GetNextFreeUnit();
	int GetNaturalWonderFirstFinderGold() const
	{
		return m_iNaturalWonderFirstFinderGold;
	};
	int GetNaturalWonderSubsequentFinderGold() const
	{
		return m_iNaturalWonderSubsequentFinderGold;
	};
	int GetNaturalWonderYieldModifier() const
	{
		return m_iNaturalWonderYieldModifier;
	};
	int GetNaturalWonderHappinessModifier() const
	{
		return m_iNaturalWonderHappinessModifier;
	};
	int GetNearbyImprovementCombatBonus() const
	{
		return m_iNearbyImprovementCombatBonus;
	};
	int GetNearbyImprovementBonusRange() const
	{
		return m_iNearbyImprovementBonusRange;
	};
	int GetCultureBuildingYieldChange() const
	{
		return m_iCultureBuildingYieldChange;
	};
	int GetWarWearinessModifier() const
	{
		return m_iWarWearinessModifier;
	};
	int GetEnemyWarWearinessModifier() const
	{
		return m_iEnemyWarWearinessModifier;
	};
	int GetCombatBonusVsHigherPop() const
	{
		return m_iCombatBonusVsHigherPop;
	};
	bool IsBuyOwnedTiles() const
	{
		return m_bBuyOwnedTiles;
	};
	bool IsNewCitiesStartWithCapitalReligion() const
	{
		return m_bNewCitiesStartWithCapitalReligion;
	};
	bool IsForeignReligionSpreadImmune() const
	{
		return m_bNoSpread;
	};
	int GetXPBonusFromGreatPersonBirth() const
	{
		return m_iXPBonusFromGreatPersonBirth;
	};
	int GetUnitHealFromGreatPersonBirth() const
	{
		return m_iUnitHealFromGreatPersonBirth;
	};
	int GetBullyMilitaryStrengthModifier() const
	{
		return m_iBullyMilitaryStrengthModifier;
	};
	int GetBullyValueModifier() const
	{
		return m_iBullyValueModifier;
	};
	bool IgnoreBullyPenalties() const
	{
		return m_bIgnoreBullyPenalties;
	};
	bool IsDiplomaticMarriage() const
	{
		return m_bDiplomaticMarriage;
	};
	bool IsAdoptionFreeTech() const
	{
		return m_bAdoptionFreeTech;
	};
	bool IsGPWLTKD() const
	{
		return m_bGPWLTKD;
	};
	bool IsGreatWorkWLTKD() const
	{
		return m_bGreatWorkWLTKD;
	};
	bool IsExpansionWLTKD() const
	{
		return m_bExpansionWLTKD;
	};
	bool IsTradeRouteOnly() const
	{
		return m_bTradeRouteOnly;
	};
	bool IsKeepConqueredBuildings() const
	{
		return m_bKeepConqueredBuildings;
	};
	bool IsMountainPass() const
	{
		return m_bMountainPass;
	};
	bool IsWorkersMountainPass() const;
	bool IsUniqueBeliefsOnly() const
	{
		return m_bUniqueBeliefsOnly;
	};
	bool IsNoNaturalReligionSpread() const
	{
		return m_bNoNaturalReligionSpread;
	};
	bool IsNoOpenTrade() const
	{
		return m_bNoOpenTrade;
	};
	bool IsGoldenAgeOnWar() const
	{
		return m_bGoldenAgeOnWar;
	};
	bool IsUnableToCancelRazing() const
	{
		return m_bUnableToCancelRazing;
	};
	int GetWLTKDGPImprovementModifier() const
	{
		return m_iWLTKDGPImprovementModifier;
	};
	int GetGrowthBoon() const
	{
		return m_iGrowthBoon;
	};
	int GetAllianceCSDefense() const
	{
		return m_iAllianceCSDefense;
	};
	int GetAllianceCSStrength() const
	{
		return m_iAllianceCSStrength;
	};
	int GetTourismGABonus() const
	{
		return m_iTourismGABonus;
	};
	int GetTourismToGAP() const
	{
		return m_iTourismToGAP;
	};
	int GetGoldToGAP() const
	{
		return m_iGoldToGAP;
	};
	int GetInfluenceMeetCS() const
	{
		return m_iInfluenceMeetCS;
	};
	int GetMultipleAttackBonus() const
	{
		return m_iMultipleAttackBonus;
	};
	int GetCityConquestGWAM() const
	{
		return m_iCityConquestGWAM;
	};
	int GetEventTourismBoost() const
	{
		return m_iEventTourismBoost;
	};
	int GetReligionSpreadTourism() const
	{
		return m_iReligionSpreadTourism;
	};
	int GetEventGP() const
	{
		return m_iEventGP;
	};
	int GetWLTKDCulture() const
	{
		return m_iWLTKDCulture;
	};
	int GetWLTKDGATimer() const
	{
		return m_iWLTKDGATimer;
	};
	int GetWLTKDUnhappinessNeedsMod() const
	{
		return m_iWLTKDUnhappinessNeedsMod;
	};
	int GetStartingSpies() const
	{
		return m_iStartingSpies;
	};
	int GetSpyOffensiveStrengthModifier() const
	{
		return m_iSpyOffensiveStrengthModifier;
	};
	int GetSpyMoveRateBonus() const
	{
		return m_iSpyMoveRateBonus;
	};
	int GetSpySecurityModifier() const
	{
		return m_iSpySecurityModifier;
	};
	int GetSpyExtraRankBonus() const
	{
		return m_iSpyExtraRankBonus;
	};
	int GetQuestYieldModifier() const
	{
		return m_iQuestYieldModifier;
	};
	int GetWonderProductionModifierToBuilding() const
	{
		return m_iWonderProductionModifierToBuilding;
	};
	int GetPolicyGEorGM() const
	{
		return m_iPolicyGEorGM;
	};
	int GetGoldenAgeGarrisonedCityRangeStrikeModifier() const
	{
		return m_iGAGarrisonCityRangeStrikeModifier;
	};
	bool IsBestUnitSpawnOnImprovementDOW() const
	{
		return m_bBestUnitSpawnOnImpDOW;
	};
	ImprovementTypes GetBestSpawnUnitImprovement()
	{
		return m_iBestUnitImprovement;
	};
	void SetBestSpawnUnitImprovement(ImprovementTypes eType)
	{
		m_iBestUnitImprovement = eType;
	};
	int GetGGGARateFromDenunciationsAndWars() const
	{
		return m_iGGGARateFromDenunciationsAndWars;
	};
	bool IsTradeRouteMinorInfluenceAdmiralPoints() const
	{
		return m_bTradeRouteMinorInfluenceAP;
	};
	bool IsProductionModFromNumSpecialists() const
	{
		return m_bProdModFromNumSpecialists;
	};
	int GetConquestOfTheWorldCityAttack() const
	{
		return m_iConquestOfTheWorldCityAttack;
	};
	bool IsConquestOfTheWorld() const
	{
		return m_bConquestOfTheWorld;
	};
	bool IsFreeUpgrade() const
	{
		return m_bFreeUpgrade;
	};
	bool IsFreeZuluPikemanToImpi() const
	{
		return m_bFreeZuluPikemanToImpi;
	};
	bool IsPermanentYieldsDecreaseEveryEra() const
	{
		return m_bPermanentYieldsDecreaseEveryEra;
	};
	bool IsImportsCountTowardsMonopolies() const
	{
		return m_bImportsCountTowardsMonopolies;
	};
	bool IsCanPurchaseNavalUnitsFaith() const
	{
		return m_bCanPurchaseNavalUnitsFaith;
	};
	int GetPuppetYieldAndSupplyModifierChange() const
	{
		return m_iPuppetYieldAndSupplyModifierChange;
	};
	bool IsWarsawPact() const
	{
		return m_bWarsawPact;
	};
	PromotionTypes GetEnemyWarSawPactPromotion() const
	{
		return (PromotionTypes)m_iEnemyWarSawPactPromotion;
	};
	int GetSharedReligionTourismModifier() const
	{
		return m_iSharedReligionTourismModifier;
	};
	int GetExtraMissionaryStrength() const
	{
		return m_iExtraMissionaryStrength;
	};
	bool IsCanGoldInternalTradeRoutes() const
	{
		return m_bCanGoldInternalTradeRoutes;
	};
	bool IsAnnexedCityStatesGiveYields() const
	{
		return m_bAnnexedCityStatesGiveYields;
	};
	int GetExtraTradeRoutesPerXOwnedCities() const
	{
		return m_iExtraTradeRoutesPerXOwnedCities;
	};
	int GetExtraTradeRoutesPerXOwnedVassals() const
	{
		return m_iExtraTradeRoutesPerXOwnedVassals;
	};
	int GetMinorInfluencePerGiftedUnit() const
	{
		return m_iMinorInfluencePerGiftedUnit;
	};
	bool IsCapitalOnly() const
	{
		return m_bIsCapitalOnly;
	};
	int GetInvestmentModifier() const
	{
		return m_iInvestmentModifier;
	};
	int GetCombatBonusVsHigherTech() const
	{
		return m_iCombatBonusVsHigherTech;
	};
	int GetCombatBonusVsLargerCiv() const
	{
		return m_iCombatBonusVsLargerCiv;
	};
	int GetLandUnitMaintenanceModifier() const
	{
		return m_iLandUnitMaintenanceModifier;
	};
	int GetNavalUnitMaintenanceModifier() const
	{
		return m_iNavalUnitMaintenanceModifier;
	};
	int GetRazeSpeedModifier() const
	{
		return m_iRazeSpeedModifier;
	};
	int GetDOFGreatPersonModifier() const
	{
		return m_iDOFGreatPersonModifier;
	};
	int GetLuxuryHappinessRetention() const
	{
		return m_iLuxuryHappinessRetention;
	};
	int GetExtraSupply() const
	{
		return m_iExtraSupply;
	};
	int GetExtraSupplyPerCity() const
	{
		return m_iExtraSupplyPerCity;
	};
	int GetExtraSupplyPerPopulation() const
	{
		return m_iExtraSupplyPerPopulation;
	};
	int GetExtraSpies() const
	{
		return m_iExtraSpies;
	};
	int GetUnresearchedTechBonusFromKills() const
	{
		return m_iUnresearchedTechBonusFromKills;
	}
	int GetExtraFoundedCityTerritoryClaimRange () const
	{
		return m_iExtraFoundedCityTerritoryClaimRange;
	}
	int GetExtraConqueredCityTerritoryClaimRange() const
	{
		return m_iExtraConqueredCityTerritoryClaimRange;
	}
	int GetExtraTenetsFirstAdoption() const
	{
		return m_iExtraTenetsFirstAdoption;
	}
	int GetMonopolyModFlat() const
	{
		return m_iMonopolyModFlat;
	}
	int GetMonopolyModPercent() const
	{
		return m_iMonopolyModPercent;
	}
	int GetFreeSocialPoliciesPerEra() const
	{
		return m_iFreeSocialPoliciesPerEra;
	}
	int GetNumTradeRoutesModifier() const
	{
		return m_iNumTradeRoutesModifier;
	}
	int GetTradeRouteResourceModifier() const
	{
		return m_iTradeRouteResourceModifier;
	}
	int GetUniqueLuxuryCities() const
	{
		return m_iUniqueLuxuryCities;
	}
	int GetUniqueLuxuryQuantity() const
	{
		return m_iUniqueLuxuryQuantity;
	}
	int GetWorkerSpeedModifier() const
	{
		return m_iWorkerSpeedModifier;
	}
	int GetAfraidMinorPerTurnInfluence() const
	{
		return m_iAfraidMinorPerTurnInfluence;
	}
	int GetLandTradeRouteRangeBonus() const
	{
		return m_iLandTradeRouteRangeBonus;
	}
	int GetSeaTradeRouteRangeBonus() const
	{
		return m_iSeaTradeRouteRangeBonus;
	}
	int GetTradeReligionModifier() const
	{
		return m_iTradeReligionModifier;
	}
	int GetTradeBuildingModifier() const
	{
		return m_iTradeBuildingModifier;
	}
	int GetNumFreeBuildings() const
	{
		return m_iNumFreeBuildings;
	}
	bool IsBullyAnnex() const
	{
		return m_bBullyAnnex;
	};
	int GetBullyYieldMultiplierAnnex() const
	{
		return m_iBullyYieldMultiplierAnnex;
	}

	bool IsFightWellDamaged() const
	{
		return m_bFightWellDamaged;
	};
	bool IsWoodlandMovementBonus() const
	{
		return m_bWoodlandMovementBonus;
	};
	bool IsRiverMovementBonus() const
	{
		return m_bRiverMovementBonus;
	};
	bool IsFasterInHills() const
	{
		return m_bFasterInHills;
	};
	bool IsEmbarkedAllWater() const
	{
		return m_bEmbarkedAllWater;
	};
	bool IsEmbarkedToLandFlatCost() const
	{
		return m_bEmbarkedToLandFlatCost;
	};
	bool IsNoHillsImprovementMaintenance() const
	{
		return m_bNoHillsImprovementMaintenance;
	};
	bool IsTechBoostFromCapitalScienceBuildings() const
	{
		return m_bTechBoostFromCapitalScienceBuildings;
	};
	bool IsArtistGoldenAgeTechBoost() const
	{
		return m_bArtistGoldenAgeTechBoost;
	};
	bool IsStaysAliveZeroCities() const
	{
		return m_bStaysAliveZeroCities;
	};
	bool IsFaithFromUnimprovedForest() const
	{
		return m_bFaithFromUnimprovedForest;
	};
	bool IsAnyBelief() const
	{
		return m_bAnyBelief;
	};
	bool IsAlwaysReligion() const
	{
		return m_bAlwaysReligion;
	};

	bool IsNoTradeRouteProximityPenalty() const
	{
		return m_bNoTradeRouteProximityPenalty;
	};
	bool IsNoTradeRouteDestinationRestriction() const
	{
		return m_bNoTradeRouteDestinationRestriction;
	};
	bool IsCanPlunderWithoutWar() const
	{
		return m_bCanPlunderWithoutWar;
	};
	bool IsBonusReligiousBelief() const
	{
		return m_bBonusReligiousBelief;
	};
	bool IsAbleToAnnexCityStates() const
	{
		return m_bAbleToAnnexCityStates;
	};
	bool IsCrossesMountainsAfterGreatGeneral() const
	{
		return m_bCrossesMountainsAfterGreatGeneral;
	};
	bool IsCrossesIce() const
	{
		return m_bCrossesIce;
	};
	bool IsGGFromBarbarians() const
	{
		return m_bGGFromBarbarians;
	};
	bool IsMayaCalendarBonuses() const
	{
		return m_bMayaCalendarBonuses;
	};
	bool IsNoAnnexing() const
	{
		return m_bNoAnnexing;
	};
	bool IsTechFromCityConquer() const
	{
		return m_bTechFromCityConquer;
	};
	bool IsUniqueLuxuryRequiresNewArea() const
	{
		return m_bUniqueLuxuryRequiresNewArea;
	}
	bool WillGetUniqueLuxury(CvArea *pArea) const;
	bool IsRiverTradeRoad() const
	{
		return m_bRiverTradeRoad;
	}
	bool IsAngerFreeIntrusionOfCityStates() const
	{
		return m_bAngerFreeIntrusionOfCityStates;
	}

	int GetBasicNeedsMedianModifier() const
	{
		return m_iBasicNeedsMedianModifier;
	}
	int GetGoldMedianModifier() const
	{
		return m_iGoldMedianModifier;
	}
	int GetScienceMedianModifier() const
	{
		return m_iScienceMedianModifier;
	}
	int GetCultureMedianModifier() const
	{
		return m_iCultureMedianModifier;
	}
	int GetReligiousUnrestModifier() const
	{
		return m_iReligiousUnrestModifier;
	}
	bool IsNoConnectionUnhappiness() const
	{
		return m_bNoConnectionUnhappiness;
	}
	bool IsNoReligiousStrife() const
	{
		return m_bIsNoReligiousStrife;
	}
	bool IsEraScaling() const
	{
		return m_bIsEraScaling;
	}
	bool IsOddEraScaler() const
	{
		return m_bIsOddEraScaler;
	}
	int GetFractionalEraScaler() const
	{
		return m_iFractionalEraScaler;
	}
	int GetWonderProductionModGA() const
	{
		return m_iWonderProductionModGA;
	}
	int GetCultureBonusModifierConquest() const
	{
		return m_iCultureBonusModifierConquest;
	};
	int GetProductionBonusModifierConquest() const
	{
		return m_iProductionBonusModifierConquest;
	};

	int GetExtraYieldThreshold(YieldTypes eYield) const
	{
		return m_iExtraYieldThreshold[(int)eYield];
	};
	int GetFreeCityYield(YieldTypes eYield) const
	{
		return m_iFreeCityYield[(int)eYield];
	};
	int GetYieldChangeStrategicResources(YieldTypes eYield) const
	{
		return m_iYieldChangeStrategicResources[(int)eYield];
	};
	int GetYieldChangeNaturalWonder(YieldTypes eYield) const
	{
		return m_iYieldChangeNaturalWonder[(int)eYield];
	};
	int GetYieldChangePerTradePartner(YieldTypes eYield) const
	{
		return m_iYieldChangePerTradePartner[(int)eYield];
	};
	int GetYieldChangeIncomingTradeRoute(YieldTypes eYield) const
	{
		return m_iYieldChangeIncomingTradeRoute[(int)eYield];
	};
	int GetYieldRateModifier(YieldTypes eYield) const
	{
		return m_iYieldRateModifier[(int)eYield];
	};
	int GetStrategicResourceQuantityModifier(TerrainTypes eTerrain) const
	{
		return m_iStrategicResourceQuantityModifier[(int)eTerrain];
	};
	int GetResourceQuantityModifier(ResourceTypes eResource) const
	{
		return ((uint)eResource < m_aiResourceQuantityModifier.size())?m_aiResourceQuantityModifier[(int)eResource]:0;
	};
	int GetNumFreeResourceOnWorldWonderCompletion(ResourceTypes eResource) const
	{
		return ((uint)eResource < m_aiNumFreeResourceOnWorldWonderCompletion.size())?m_aiNumFreeResourceOnWorldWonderCompletion[(int)eResource]:0;
	};
	int GetGreatPersonCostReduction(GreatPersonTypes eGreatPerson) const
	{
		return ((uint)eGreatPerson < m_aiGreatPersonCostReduction.size()) ? m_aiGreatPersonCostReduction[(int)eGreatPerson] : 0;
	};
	int GetPerPuppetGreatPersonRateModifier(GreatPersonTypes eGreatPerson) const
	{
		return ((uint)eGreatPerson < m_aiPerPuppetGreatPersonRateModifier.size()) ? m_aiPerPuppetGreatPersonRateModifier[(int)eGreatPerson] : 0;
	};
	int GetGreatPersonGWAM(GreatPersonTypes eGreatPerson) const
	{
		return ((uint)eGreatPerson < m_aiGreatPersonGWAM.size()) ? m_aiGreatPersonGWAM[(int)eGreatPerson] : 0;
	};
	int GetGoldenAgeGreatPersonRateModifier(GreatPersonTypes eGreatPerson) const
	{
		return ((uint)eGreatPerson < m_aiGoldenAgeGreatPersonRateModifier.size()) ? m_aiGoldenAgeGreatPersonRateModifier[(int)eGreatPerson] : 0;
	};

	int GetGoldenAgeFromGreatPersonBirth(GreatPersonTypes eGreatPerson) const
	{
		return ((uint)eGreatPerson < m_aiGoldenAgeFromGreatPersonBirth.size()) ? m_aiGoldenAgeFromGreatPersonBirth[(int)eGreatPerson] : 0;
	};

	int GetNumPledgeDomainProductionModifier(DomainTypes eDomain) const
	{
		return ((uint)eDomain < m_aiNumPledgesDomainProdMod.size()) ? m_aiNumPledgesDomainProdMod[(int)eDomain] : 0;
	};
	int GetDomainFreeExperienceModifier(DomainTypes eDomain) const
	{
		return ((uint)eDomain < m_aiDomainFreeExperienceModifier.size()) ? m_aiDomainFreeExperienceModifier[(int)eDomain] : 0;
	};
	int GetGreatPersonProgressFromPolicyUnlock(GreatPersonTypes eIndex) const
	{
		return ((uint)eIndex < m_aiGreatPersonProgressFromPolicyUnlock.size()) ? m_aiGreatPersonProgressFromPolicyUnlock[(int)eIndex] : 0;
	};
	int GetGreatPersonProgressFromKills(GreatPersonTypes eIndex) const;
	bool IsRandomGreatPersonProgressFromKills() const;
	std::pair<GreatPersonTypes, int> GetRandomGreatPersonProgressFromKills(const CvSeeder& additionalSeed) const;
	int GetFreeUnitClassesDOW(UnitClassTypes eUnitClass) const
	{
		return ((uint)eUnitClass < m_aiFreeUnitClassesDOW.size()) ? m_aiFreeUnitClassesDOW[(int)eUnitClass] : 0;
	}
	int GetMovesChangeUnitCombat(const int unitCombatID) const;
	int GetMovesChangeUnitClass(const int unitClassID) const;
	int GetYieldChangeFromTileEarnTerrainType(TerrainTypes eTerrain, YieldTypes eYield) const;
	int GetYieldChangeFromTilePurchaseTerrainType(TerrainTypes eTerrain, YieldTypes eYield) const;
	int GetYieldChangeFromTileConquest(TerrainTypes eTerrain, YieldTypes eYield) const;
	int GetYieldChangeFromTileCultureBomb(TerrainTypes eTerrain, YieldTypes eYield) const;
	int GetYieldChangeFromTileStealCultureBomb(TerrainTypes eTerrain, YieldTypes eYield) const;
	int GetYieldChangeFromTileSettle(TerrainTypes eTerrain, YieldTypes eYield) const;
	int GetYieldChangePerImprovementBuilt(ImprovementTypes eImprovement, YieldTypes eYield) const;
	vector<ImprovementTypes> GetImprovementTypesWithYieldChange() const;
	void UpdateYieldChangeImprovementTypes();
	int GetYieldFromBarbarianCampClear(YieldTypes eYield, bool bEraScaling) const;

	bool HasYieldFromTileCultureBomb() const
	{
		return m_bHasYieldFromTileCultureBomb;
	};
	bool HasYieldFromTileEarn() const
	{
		return m_bHasYieldFromTileEarn;
	};
	bool HasYieldFromTilePurchase() const
	{
		return m_bHasYieldFromTilePurchase;
	};
	int GetMaintenanceModifierUnitCombat(const int unitCombatID) const;
	int GetImprovementYieldChange(ImprovementTypes eImprovement, YieldTypes eYield) const;
	int GetPlotYieldChange(PlotTypes ePlot, YieldTypes eYield) const;
	int GetYieldFromLevelUp(YieldTypes eYield) const
	{
		return m_iYieldFromLevelUp[(int)eYield];
	};
	int GetYieldFromHistoricEvent(YieldTypes eYield) const
	{
		return m_iYieldFromHistoricEvent[(int)eYield];
	};
	int GetYieldFromXMilitaryUnits(YieldTypes eYield) const
	{
		return m_iYieldFromXMilitaryUnits[(int)eYield];
	};
	int GetYieldFromOwnPantheon(YieldTypes eYield) const
	{
		return m_iYieldFromOwnPantheon[(int)eYield];
	};
	int GetTradeRouteEndYieldDomestic(YieldTypes eYield) const
	{
		const std::map<int, int>::const_iterator it = m_tradeRouteEndYieldDomestic.find(static_cast<int>(eYield));
		if (it != m_tradeRouteEndYieldDomestic.end())
		{
			return it->second;
		}
		return 0;
	}
	int GetTradeRouteEndYieldInternational(YieldTypes eYield) const
	{
		const std::map<int, int>::const_iterator it = m_tradeRouteEndYieldInternational.find(static_cast<int>(eYield));
		if (it != m_tradeRouteEndYieldInternational.end())
		{
			return it->second;
		}
		return 0;
	}
	int GetYieldFromRouteMovement(YieldTypes eYield) const
	{
		return m_iYieldFromRouteMovement[(int)eYield];
	};
	int GetYieldFromExport(YieldTypes eYield) const
	{
		return m_iYieldFromExport[(int)eYield];
	};
	int GetYieldFromImport(YieldTypes eYield) const
	{
		return m_iYieldFromImport[(int)eYield];
	};
	int GetYieldFromTilePurchase(YieldTypes eYield) const
	{
		return m_iYieldFromTilePurchase[(int)eYield];
	};
	int GetYieldFromTileEarn(YieldTypes eYield) const
	{
		return m_iYieldFromTileEarn[(int)eYield];
	};
	int GetYieldFromCSAlly(YieldTypes eYield) const
	{
		return m_iYieldFromCSAlly[(int)eYield];
	};
	int GetYieldFromCSFriend(YieldTypes eYield) const
	{
		return m_iYieldFromCSFriend[(int)eYield];
	};
	int GetYieldFromSettle(YieldTypes eYield) const
	{
		return m_iYieldFromSettle[(int)eYield];
	};
	int GetYieldFromConquest(YieldTypes eYield) const
	{
		return m_iYieldFromConquest[(int)eYield];
	};
	int GetYieldFromCityDamageTimes100(YieldTypes eYield) const
	{
		return m_iYieldFromCityDamageTimes100[static_cast<int>(eYield)];
	};
	int GetPurchasedUnitsBonusXP() const
	{
		return m_iPurchasedUnitsBonusXP;
	};
	int GetVotePerXCSAlliance() const
	{
		return m_iVotePerXCSAlliance;
	};
	int GetVotePerXCSFollowingYourReligion() const
	{
		return m_iVotePerXCSFollowingFollowingYourReligion;
	};
	int GetChanceToConvertReligiousUnits() const
	{
		return m_iChanceToConvertReligiousUnits;
	};
	int GetGoldenAgeFromVictory() const
	{
		return m_iGoldenAgeFromVictory;
	};
	int GetFreePolicyPerXTechs() const
	{
		return m_iFreePolicyPerXTechs;
	};
	EraTypes GetGPFaithPurchaseEra() const
	{
		return m_eGPFaithPurchaseEra;
	};
	int GetFaithCostModifier() const
	{
		return m_iFaithCostModifier;
	};
	bool IsFreeGreatWorkOnConquest() const
	{
		return m_bFreeGreatWorkOnConquest;
	};
	bool IsPopulationBoostReligion() const
	{
		return m_bPopulationBoostReligion;
	};
	bool StartsWithPantheon() const
	{
		return m_bStartsWithPantheon;
	};
	bool IsProphetFervor() const
	{
		return m_bProphetFervor;
	};
	bool IsCombatBoostNearNaturalWonder() const
	{
		return m_bCombatBoostNearNaturalWonder;
	};
	int GetGAPToYield(YieldTypes eYield) const
	{
		return m_iGAPToYield[(int)eYield];
	};
	int GetMountainRangeYield(YieldTypes eYield) const
	{
		return m_iMountainRangeYield[(int)eYield];
	};
	int GetLuxuryYieldChanges(YieldTypes eYield) const
	{
		return m_iLuxuryYieldChanges[(int)eYield];
	};
	int GetYieldFromRouteMovementInForeignTerritory(YieldTypes eIndex, bool bTradePartner) const;
	int GetBuildingClassYieldChange(BuildingClassTypes eBuildingClass, YieldTypes eYield) const;
	int GetCapitalYieldChanges(YieldTypes eYield) const
	{
		return m_iCapitalYieldChanges[(int)eYield];
	};
	int GetCityYieldChanges(YieldTypes eYield) const
	{
		return m_iCityYieldChanges[(int)eYield];
	};
	int GetPermanentYieldChangeWLTKD(YieldTypes eYield) const
	{
		return m_iPermanentYieldChangeWLTKD[(int)eYield];
	};
	int GetCoastalCityYieldChanges(YieldTypes eYield) const
	{
		return m_iCoastalCityYieldChanges[(int)eYield];
	};
	int GetGreatWorkYieldChanges(YieldTypes eYield) const
	{
		return m_iGreatWorkYieldChanges[(int)eYield];
	};
	int GetArtifactYieldChanges(YieldTypes eYield) const
	{
		return m_iArtifactYieldChanges[(int)eYield];
	};
	int GetArtYieldChanges(YieldTypes eYield) const
	{
		return m_iArtYieldChanges[(int)eYield];
	};
	int GetLitYieldChanges(YieldTypes eYield) const
	{
		return m_iLitYieldChanges[(int)eYield];
	};
	int GetMusicYieldChanges(YieldTypes eYield) const
	{
		return m_iMusicYieldChanges[(int)eYield];
	};
	int GetSeaPlotYieldChanges(YieldTypes eYield) const
	{
		return m_iSeaPlotYieldChanges[(int)eYield];
	};

	int GetFeatureYieldChange(FeatureTypes eFeature, YieldTypes eYield) const;
	int GetResourceYieldChange(ResourceTypes eResource, YieldTypes eYield) const;
	int GetResourceYieldChangesFromGoldenAge(ResourceTypes eResource, YieldTypes eYield) const;
	int GetResourceYieldChangesFromGoldenAgeCap(ResourceTypes eResource, YieldTypes eYield) const;
	int GetTerrainYieldChange(TerrainTypes eTerrain, YieldTypes eYield) const;
	int GetYieldFromKills(YieldTypes eYield) const;
	int GetYieldFromBarbarianKills(YieldTypes eYield) const;
	int GetYieldFromMinorDemand(YieldTypes eYield) const;
	int GetYieldFromLuxuryResourceGain(YieldTypes eYield) const;
	int GetYieldChangeTradeRoute(YieldTypes eYield) const
	{
		return m_iYieldChangeTradeRoute[(int)eYield];
	};
	int GetYieldChangeWorldWonder(YieldTypes eYield) const
	{
		return m_iYieldChangeWorldWonder[(int)eYield];
	};
	int GetTradeRouteYieldChange(DomainTypes eDomain, YieldTypes eYield) const;
	int GetSpecialistYieldChange(SpecialistTypes eSpecialist, YieldTypes eYield) const;
	int GetGreatPersonExpendedYield(GreatPersonTypes eGreatPerson, YieldTypes eYield) const;
	int GetGreatPersonBornYield(GreatPersonTypes eGreatPerson, YieldTypes eYield) const;
	
	int GetCityYieldFromUnimprovedFeature(FeatureTypes eFeature, YieldTypes eYield) const;
	int GetUnimprovedFeatureYieldChange(FeatureTypes eFeature, YieldTypes eYield) const;
	FreeResourceXCities GetFreeResourceXCities(ResourceTypes eResource) const;

	bool HasFreePromotionUnitCombat(const int promotionID, const int unitCombatID) const;
	bool HasSpecialUnitUpgrade(const int unitClassID, const int unitID) const;
	bool HasFreePromotionUnitClass(const int promotionID, const int unitClassID) const;
	bool HasUnitClassCanBuild(const int buildID, const int unitClassID) const;	
	int GetGoldenAgeYieldModifier(YieldTypes eYield) const;
	std::pair <int, bool> GetUnitCombatProductionCostModifier(UnitCombatTypes eUnitCombat) const;
	int GetNonSpecialistFoodChange() const
	{
		return m_iNonSpecialistFoodChange;
	}
	bool IsNoBuild(const BuildTypes eBuild) const;
	int GetDomainProductionModifiersPerSpecialist(DomainTypes eDomain) const;
	TradeRouteProductionSiphon GetTradeRouteProductionSiphon(bool bInternationalOnly) const;
	bool IsTradeRouteProductionSiphon() const;

	AlternateResourceTechs GetAlternateResourceTechs(ResourceTypes eResource) const;
	bool IsAlternateResourceTechs() const;

	// Public functions to make trait-based game state changes
	void AddUniqueLuxuries(CvCity *pCity);
	bool AddUniqueLuxuriesAround(CvCity *pCity, int iNumResource);
	bool CheckForBarbarianConversion(CvUnit* pByUnit, CvPlot* pPlot);

	int GetCapitalBuildingDiscount(BuildingTypes eBuilding);
	TechTypes GetFreeBuildingPrereqTech() const;
	TechTypes GetCapitalFreeBuildingPrereqTech() const;
	int GetWonderProductionToBuildingDiscount(BuildingTypes eBuilding);
	void SpawnBestUnitsOnImprovementDOW(CvCity *pCity);
	BuildingTypes GetFreeBuilding() const;
	BuildingTypes GetFreeCapitalBuilding() const;
	UnitTypes GetFreeUnitOnConquest() const;
	BuildingTypes GetFreeBuildingOnConquest() const;
	void SetDefeatedBarbarianCampGuardType(UnitTypes eType)
	{
		m_eCampGuardType = eType;
	};
	UnitTypes GetDefeatedBarbarianCampGuardType() const
	{
		return m_eCampGuardType;
	};
	void SetCombatBonusImprovementType(ImprovementTypes eType)
	{
		m_eCombatBonusImprovement = eType;
	};
	ImprovementTypes GetCombatBonusImprovementType() const
	{
		return m_eCombatBonusImprovement;
	};

	bool IsAbleToCrossMountainsWithGreatGeneral() const;

	bool IsAbleToCrossIce() const;
	bool TerrainClaimBoost(TerrainTypes eTerrain);

	bool NoTrain(UnitClassTypes eUnitClassType);

	// Maya calendar routines
	bool IsUsingMayaCalendar() const;
	bool IsEndOfMayaLongCount();
	CvString GetMayaCalendarString();
	CvString GetMayaCalendarLongString();
	void ChooseMayaBoost();
	void ComputeMayaDate();
	int GetCurrentBaktun() const;
	int GetUnitBaktun(UnitTypes eUnit) const;
	void SetUnitBaktun(UnitTypes eUnit);
	bool IsFreeMayaGreatPersonChoice() const;
	bool IsProphetValid() const;

	const map<int, vector<int>>& GetYieldChangesPerLandConnectedCityTimes100() const
	{
		return m_mviYieldChangePerLandConnectedCityTimes100;
	}
	bool HasPositiveYieldChangesPerLandConnectedCity() const;
	int GetYieldChangePerLandConnectedCityTimes100(int iRadius, YieldTypes eYield) const;

	const std::vector<TraitTypes> GetPotentiallyActiveTraits() { return m_vPotentiallyActiveLeaderTraits; }

	const set<PromotionTypes>& GetFreePromotions() const
	{
		return m_seFreePromotions;
	}

	// Serialization
	template<typename PlayerTraits, typename Visitor>
	static void Serialize(PlayerTraits& playerTraits, Visitor& visitor);
	void Read(FDataStream& kStream);
	void Write(FDataStream& kStream) const;

private:
	bool ConvertBarbarianCamp(CvUnit* pByUnit, CvPlot* pPlot);
	bool ConvertBarbarianNavalUnit(CvUnit* pByUnit, CvUnit* pUnit);

	CvTraitXMLEntries* m_pTraits;
	CvPlayer* m_pPlayer;
	std::vector<bool> m_vLeaderHasTrait;
	std::vector<TraitTypes> m_vPotentiallyActiveLeaderTraits;

	bool m_bIsWarmonger;
	bool m_bIsNerd;
	bool m_bIsTourism;
	bool m_bIsDiplomat;
	bool m_bIsExpansionist;
	bool m_bIsSmaller;
	bool m_bIsReligious;

	// Cached data about this player's traits
	int m_iGreatPeopleRateModifier;
	int m_iGreatScientistRateModifier;
	int m_iGreatGeneralRateModifier;
	int m_iGreatGeneralExtraBonus;
	int m_iGreatPersonGiftInfluence;
	int m_iLevelExperienceModifier;
	int m_iMaxGlobalBuildingProductionModifier;
	int m_iMaxTeamBuildingProductionModifier;
	int m_iMaxPlayerBuildingProductionModifier;
	int m_iCityUnhappinessModifier;
	int m_iPopulationUnhappinessModifier;
	int m_iCityStateBonusModifier;
	int m_iCityStateFriendshipModifier;
	int m_iCityStateRecoveryModifier;
	int m_iCityStateCombatModifier;
	int m_iLandBarbarianConversionPercent;
	int m_iLandBarbarianConversionExtraUnits;
	int m_iSeaBarbarianConversionPercent;
	int m_iCapitalBuildingModifier;
	int m_iPlotBuyCostModifier;
	int m_iNationalPopReqModifier;
	int m_iCityWorkingChange;
	int m_iCityAutomatonWorkersChange;
	int m_iPlotCultureCostModifier;
	int m_iCultureFromKills;
	int m_iFaithFromKills;
	int m_iCityCultureBonus;
	int m_iCapitalThemingBonusModifier;
	int m_iPolicyCostModifier;
	int m_iCityConnectionTradeRouteChange;
	int m_iWonderProductionModifier;
	int m_iPlunderModifier;
	int m_iImprovementMaintenanceModifier;
	int m_iRouteBuilderCostModifier;
	int m_iGoldenAgeDurationModifier;
	int m_iGoldenAgeMoveChange;
	int m_iGoldenAgeCombatModifier;
	int m_iGoldenAgeTourismModifier;
	int m_iExtraEmbarkMoves;
	int m_iNaturalWonderFirstFinderGold;
	int m_iNaturalWonderSubsequentFinderGold;
	int m_iNaturalWonderYieldModifier;
	int m_iNaturalWonderHappinessModifier;
	int m_iNearbyImprovementCombatBonus;
	int m_iNearbyImprovementBonusRange;
	int m_iCultureBuildingYieldChange;
	int m_iWarWearinessModifier;
	int m_iEnemyWarWearinessModifier;
	int m_iCombatBonusVsHigherPop;
	bool m_bBuyOwnedTiles;
	bool m_bNewCitiesStartWithCapitalReligion;
	bool m_bNoSpread;
	int m_iXPBonusFromGreatPersonBirth;
	int m_iUnitHealFromGreatPersonBirth;
	int m_iBullyMilitaryStrengthModifier;
	int m_iBullyValueModifier;
	bool m_bIgnoreBullyPenalties;
	bool m_bDiplomaticMarriage;
	bool m_bAdoptionFreeTech;
	bool m_bGPWLTKD;
	bool m_bGreatWorkWLTKD;
	bool m_bExpansionWLTKD;
	bool m_bTradeRouteOnly;
	bool m_bKeepConqueredBuildings;
	bool m_bMountainPass;
	bool m_bWorkersMountainPass; // unused. todo: remove
	bool m_bUniqueBeliefsOnly;
	bool m_bNoNaturalReligionSpread;
	bool m_bNoOpenTrade;
	bool m_bGoldenAgeOnWar;
	bool m_bUnableToCancelRazing;
	int m_iTourismToGAP;
	int m_iGoldToGAP;
	int m_iInfluenceMeetCS;
	int m_iMultipleAttackBonus;
	int m_iCityConquestGWAM;
	int m_iEventTourismBoost;
	int m_iReligionSpreadTourism;
	int m_iWLTKDGPImprovementModifier;
	int m_iGrowthBoon;
	int m_iAllianceCSDefense;
	int m_iAllianceCSStrength;
	int m_iTourismGABonus;
	int m_iEventGP;
	int m_iWLTKDCulture;
	int m_iWLTKDGATimer;
	int m_iWLTKDUnhappinessNeedsMod;
	int m_iStartingSpies;
	int m_iSpyOffensiveStrengthModifier;
	int m_iSpyMoveRateBonus;
	int m_iSpySecurityModifier;
	int m_iSpyExtraRankBonus;
	int m_iQuestYieldModifier;
	int m_iWonderProductionModifierToBuilding;
	int m_iPolicyGEorGM;
	int m_iGAGarrisonCityRangeStrikeModifier;
	bool m_bBestUnitSpawnOnImpDOW;
	ImprovementTypes m_iBestUnitImprovement;
	int m_iGGGARateFromDenunciationsAndWars;
	bool m_bTradeRouteMinorInfluenceAP;
	bool m_bProdModFromNumSpecialists;
	int m_iConquestOfTheWorldCityAttack;
	bool m_bConquestOfTheWorld;
	bool m_bFreeUpgrade;
	bool m_bWarsawPact;
	int m_iEnemyWarSawPactPromotion;
	bool m_bFreeZuluPikemanToImpi;
	bool m_bPermanentYieldsDecreaseEveryEra;
	bool m_bImportsCountTowardsMonopolies;
	bool m_bCanPurchaseNavalUnitsFaith;
	int m_iPuppetYieldAndSupplyModifierChange;
	int m_iSharedReligionTourismModifier;
	int m_iExtraMissionaryStrength;
	bool m_bCanGoldInternalTradeRoutes;
	bool m_bAnnexedCityStatesGiveYields;
	int m_iExtraTradeRoutesPerXOwnedCities;
	int m_iExtraTradeRoutesPerXOwnedVassals;
	int m_iMinorInfluencePerGiftedUnit;
	bool m_bIsCapitalOnly;
	int m_iInvestmentModifier;
	int m_iCombatBonusVsHigherTech;
	int m_iCombatBonusVsLargerCiv;
	int m_iLandUnitMaintenanceModifier;
	int m_iNavalUnitMaintenanceModifier;
	int m_iRazeSpeedModifier;
	int m_iDOFGreatPersonModifier;
	int m_iLuxuryHappinessRetention;
	int m_iExtraSupply;
	int m_iExtraSupplyPerCity;
	int m_iExtraSupplyPerPopulation;
	int m_iExtraSpies;
	int m_iUnresearchedTechBonusFromKills;
	int m_iExtraFoundedCityTerritoryClaimRange;
	int m_iExtraConqueredCityTerritoryClaimRange;
	int m_iExtraTenetsFirstAdoption;
	int m_iMonopolyModFlat;
	int m_iMonopolyModPercent;
	int m_iFreeSocialPoliciesPerEra;
	int m_iNumTradeRoutesModifier;
	int m_iTradeRouteResourceModifier;
	int m_iUniqueLuxuryCities;
	int m_iUniqueLuxuryQuantity;
	int m_iUniqueLuxuryCitiesPlaced;  
	int m_iWorkerSpeedModifier;
	int m_iAfraidMinorPerTurnInfluence; 
	int m_iLandTradeRouteRangeBonus;
	int m_iSeaTradeRouteRangeBonus;
	int m_iTradeReligionModifier;
	int m_iTradeBuildingModifier;
	int m_iNumFreeBuildings;
	// Saved

	bool m_bFightWellDamaged;
	bool m_bWoodlandMovementBonus;
	bool m_bRiverMovementBonus;
	bool m_bFasterInHills;
	bool m_bEmbarkedAllWater;
	bool m_bEmbarkedToLandFlatCost;
	bool m_bNoHillsImprovementMaintenance;
	bool m_bTechBoostFromCapitalScienceBuildings;
	bool m_bArtistGoldenAgeTechBoost;
	bool m_bStaysAliveZeroCities;
	bool m_bFaithFromUnimprovedForest;
	bool m_bAnyBelief;
	bool m_bAlwaysReligion;
	bool m_bNoTradeRouteProximityPenalty;
	bool m_bNoTradeRouteDestinationRestriction;
	bool m_bCanPlunderWithoutWar;
	bool m_bBonusReligiousBelief;
	bool m_bAbleToAnnexCityStates;
	bool m_bCrossesMountainsAfterGreatGeneral;
	bool m_bCrossesIce;
	bool m_bGGFromBarbarians;
	bool m_bMayaCalendarBonuses;
	bool m_bNoAnnexing;
	bool m_bTechFromCityConquer;
	bool m_bUniqueLuxuryRequiresNewArea;
	bool m_bRiverTradeRoad;
	bool m_bAngerFreeIntrusionOfCityStates;
	int m_iBasicNeedsMedianModifier;
	int m_iGoldMedianModifier;
	int m_iScienceMedianModifier;
	int m_iCultureMedianModifier;
	int m_iReligiousUnrestModifier;
	bool m_bNoConnectionUnhappiness;
	bool m_bIsNoReligiousStrife;
	bool m_bIsEraScaling;
	bool m_bIsOddEraScaler;
	int m_iFractionalEraScaler;
	int m_iWonderProductionModGA;

	UnitTypes m_eCampGuardType;
	unsigned int m_uiFreeUnitIndex;
	TechTypes m_eFreeUnitPrereqTech;
	ImprovementTypes m_eCombatBonusImprovement;
	UnitTypes m_eFreeUnitOnConquest;
	bool m_bBullyAnnex;
	int m_iBullyYieldMultiplierAnnex;
	std::vector<bool> m_abTerrainClaimBoost;
	int m_iExtraYieldThreshold[NUM_YIELD_TYPES];
	int m_iFreeCityYield[NUM_YIELD_TYPES];
	int m_iYieldChangeStrategicResources[NUM_YIELD_TYPES];
	int m_iYieldChangeNaturalWonder[NUM_YIELD_TYPES];
	int m_iYieldChangePerTradePartner[NUM_YIELD_TYPES];
	int m_iYieldChangeIncomingTradeRoute[NUM_YIELD_TYPES];
	int m_iYieldRateModifier[NUM_YIELD_TYPES];
	int m_iStrategicResourceQuantityModifier[NUM_TERRAIN_TYPES];
	std::vector<int> m_aiResourceQuantityModifier;
	std::vector<int> m_aiNumFreeResourceOnWorldWonderCompletion;
	std::vector<bool> m_abNoTrain;
	vector<FreeTraitUnit> m_aFreeTraitUnits;
	std::vector<int> m_aUniqueLuxuryAreas;

	// Maya calendar bonus data
	int m_iBaktunPreviousTurn;  // Saved
	int m_iBaktun;	 // Not saved
	int m_iKatun;    // Not saved
	int m_iTun;      // Not saved
	int m_iWinal;    // Not saved
	int m_iKin;      // Not saved
	std::vector<MayaBonusChoice> m_aMayaBonusChoices;  // Saved

	std::vector<int> m_paiMovesChangeUnitCombat;
	std::vector<int> m_paiMaintenanceModifierUnitCombat;
	std::vector<int> m_paiMovesChangeUnitClass;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiYieldFromTileEarnTerrainType;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiYieldFromTilePurchaseTerrainType;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiYieldFromTileConquest;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiYieldFromTileCultureBomb;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiYieldFromTileStealCultureBomb;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiYieldFromTileSettle;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppaaiYieldChangePerImprovementBuilt;
	vector<ImprovementTypes> m_vYieldChangeImprovementTypes; //not serialized, built on the fly
	std::map<int, std::map<bool, int>> m_pbiYieldFromBarbarianCampClear;

	bool m_bHasYieldFromTileCultureBomb;
	bool m_bHasYieldFromTileEarn;
	bool m_bHasYieldFromTilePurchase;

	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppaaiImprovementYieldChange;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiPlotYieldChange;
	int m_iYieldFromLevelUp[NUM_YIELD_TYPES];
	int m_iYieldFromHistoricEvent[NUM_YIELD_TYPES];
	int m_iYieldFromXMilitaryUnits[NUM_YIELD_TYPES];
	int m_iYieldFromOwnPantheon[NUM_YIELD_TYPES];
	std::map<int, int> m_tradeRouteEndYieldDomestic;
	std::map<int, int> m_tradeRouteEndYieldInternational;
	int m_iYieldFromRouteMovement[NUM_YIELD_TYPES];
	int m_iYieldFromExport[NUM_YIELD_TYPES];
	int m_iYieldFromImport[NUM_YIELD_TYPES];
	int m_iYieldFromTilePurchase[NUM_YIELD_TYPES];
	int m_iYieldFromTileEarn[NUM_YIELD_TYPES];
	int m_iYieldFromCSAlly[NUM_YIELD_TYPES];
	int m_iYieldFromCSFriend[NUM_YIELD_TYPES];
	int m_iYieldFromSettle[NUM_YIELD_TYPES];
	int m_iYieldFromConquest[NUM_YIELD_TYPES];
	int m_iYieldFromCityDamageTimes100[NUM_YIELD_TYPES];
	std::map<int, int> m_aiGoldenAgeYieldModifier;
	std::map<int, std::pair<int, bool>> m_aibUnitCombatProductionCostModifier;
	int m_iNonSpecialistFoodChange;
	std::vector<int> m_aiNoBuilds;
	std::map<int, int> m_aiDomainProductionModifiersPerSpecialist;
	int m_iPurchasedUnitsBonusXP;
	int m_iVotePerXCSAlliance;
	int m_iVotePerXCSFollowingFollowingYourReligion;
	int m_iChanceToConvertReligiousUnits;
	int m_iGoldenAgeFromVictory;
	int m_iFreePolicyPerXTechs;
	EraTypes m_eGPFaithPurchaseEra;
	int m_iFaithCostModifier;
	bool m_bFreeGreatWorkOnConquest;
	bool m_bPopulationBoostReligion;
	bool m_bStartsWithPantheon;
	bool m_bProphetFervor;
	bool m_bCombatBoostNearNaturalWonder;
	int m_iCultureBonusModifierConquest;
	int m_iProductionBonusModifierConquest;
	std::map<int, std::map<bool, int>> m_pbiYieldFromRouteMovementInForeignTerritory;
	std::map<bool, TradeRouteProductionSiphon> m_aiiTradeRouteProductionSiphon;
	std::map<int, AlternateResourceTechs> m_aiiAlternateResourceTechs;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiBuildingClassYieldChange;
	int m_iCityYieldChanges[NUM_YIELD_TYPES];
	int m_iPermanentYieldChangeWLTKD[NUM_YIELD_TYPES];
	int m_iCapitalYieldChanges[NUM_YIELD_TYPES];
	int m_iCoastalCityYieldChanges[NUM_YIELD_TYPES];
	int m_iGreatWorkYieldChanges[NUM_YIELD_TYPES];
	int m_iArtifactYieldChanges[NUM_YIELD_TYPES];
	int m_iArtYieldChanges[NUM_YIELD_TYPES];
	int m_iLitYieldChanges[NUM_YIELD_TYPES];
	int m_iMusicYieldChanges[NUM_YIELD_TYPES];
	int m_iSeaPlotYieldChanges[NUM_YIELD_TYPES];
	int m_iGAPToYield[NUM_YIELD_TYPES];
	int m_iMountainRangeYield[NUM_YIELD_TYPES];
	int m_iLuxuryYieldChanges[NUM_YIELD_TYPES];
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiFeatureYieldChange;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiResourceYieldChange;
	std::map<int, std::map<int, int>> m_miResourceYieldChangesFromGoldenAge;
	std::map<int, std::map<int, int>> m_miResourceYieldChangesFromGoldenAgeCap;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiTerrainYieldChange;
	int m_iYieldFromKills[NUM_YIELD_TYPES];
	int m_iYieldFromBarbarianKills[NUM_YIELD_TYPES];
	int m_iYieldFromMinorDemand[NUM_YIELD_TYPES];
	int m_iYieldFromLuxuryResourceGain[NUM_YIELD_TYPES];
	int m_iYieldChangeTradeRoute[NUM_YIELD_TYPES];
	int m_iYieldChangeWorldWonder[NUM_YIELD_TYPES];
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiTradeRouteYieldChange;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppaaiSpecialistYieldChange;
	std::vector<int> m_aiDomainFreeExperienceModifier;
	std::vector<int> m_aiGreatPersonProgressFromPolicyUnlock;
	std::map<int, int> m_aiGreatPersonProgressFromKills;
	std::map<int, int> m_aiRandomGreatPersonProgressFromKills;
	std::vector<int> m_aiGreatPersonCostReduction;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiGreatPersonExpendedYield;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiGreatPersonBornYield;
	std::vector<int> m_aiNumPledgesDomainProdMod;
	std::vector<int> m_aiFreeUnitClassesDOW;
	std::vector<int> m_aiGoldenAgeGreatPersonRateModifier;
	std::vector<int> m_aiPerPuppetGreatPersonRateModifier;
	std::vector<int> m_aiGreatPersonGWAM;
	std::vector<int> m_aiGoldenAgeFromGreatPersonBirth;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiCityYieldFromUnimprovedFeature;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppaaiUnimprovedFeatureYieldChange;

	std::vector<FreeResourceXCities> m_aFreeResourceXCities;

	map<int, vector<int>> m_mviYieldChangePerLandConnectedCityTimes100;
	set<PromotionTypes> m_seFreePromotions;
};

FDataStream& operator>>(FDataStream&, CvPlayerTraits&);
FDataStream& operator<<(FDataStream&, const CvPlayerTraits&);

#endif //CIV5_TRAIT_CLASSES_H
