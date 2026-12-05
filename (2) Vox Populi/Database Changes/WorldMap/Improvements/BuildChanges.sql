-- Worker build actions
UPDATE Builds
SET Help = 'TXT_KEY_BUILD_FARM_HELP', Recommendation = 'TXT_KEY_BUILD_FARM_REC'
WHERE Type = 'BUILD_FARM';

UPDATE Builds
SET PrereqTech = 'TECH_CURRENCY', Help = 'TXT_KEY_BUILD_TRADING_POST_HELP'
WHERE Type = 'BUILD_TRADING_POST';

UPDATE Builds
SET PrereqTech = 'TECH_METAL_CASTING', Help = 'TXT_KEY_BUILD_LUMBERMILL_HELP'
WHERE Type = 'BUILD_LUMBERMILL';

UPDATE Builds
SET Time = 300
WHERE Type = 'BUILD_FORT';

UPDATE Builds
SET PrereqTech = 'TECH_DYNAMITE'
WHERE Type = 'BUILD_WELL';

INSERT INTO Unit_Builds
	(UnitType, BuildType)
SELECT
	Type, 'BUILD_FISHING_BOATS_NO_KILL'
FROM Units
WHERE Class = 'UNITCLASS_WORKER';

UPDATE Builds
SET
	Time = 400,
	SeaOnly = 1,
	ShowInPedia = 1,
	ShowInTechTree = 1
WHERE Type = 'BUILD_FISHING_BOATS_NO_KILL';

-- Only the Work Boat had this, and it's deleted; a modded Work Boat can use the worker builds
DELETE FROM Builds WHERE Type = 'BUILD_FISHING_BOATS';

-- Lake resources use a slower build
INSERT INTO Unit_Builds
	(UnitType, BuildType)
SELECT
	Type, 'BUILD_FISHING_BOATS_LAKE'
FROM Units
WHERE Class = 'UNITCLASS_WORKER';

INSERT INTO Unit_Builds
	(UnitType, BuildType)
SELECT
	Type, 'BUILD_SALTWORKS'
FROM Units
WHERE Class = 'UNITCLASS_WORKER';

INSERT INTO Unit_Builds
	(UnitType, BuildType)
SELECT
	Type, 'BUILD_OFFSHORE_PLATFORM'
FROM Units
WHERE Class = 'UNITCLASS_WORKER';

UPDATE Builds
SET
	Help = NULL,
	Kill = 0,
	Time = 800,
	CanBeEmbarked = 1
WHERE Type = 'BUILD_OFFSHORE_PLATFORM';

-- Worker repair actions
UPDATE Builds
SET
	Water = 1,
	CanBeEmbarked = 1
WHERE Type = 'BUILD_REPAIR';

-- Great People build actions
INSERT INTO Unit_Builds
	(UnitType, BuildType)
VALUES
	('UNIT_GREAT_DIPLOMAT', 'BUILD_EMBASSY');

UPDATE Builds
SET Help = 'TXT_KEY_BUILD_CONSUMED_HELP_CUSTOMS_HOUSE'
WHERE Type = 'BUILD_CUSTOMS_HOUSE';

UPDATE Builds
SET Help = 'TXT_KEY_BUILD_CONSUMED_HELP_MANUFACTORY'
WHERE Type = 'BUILD_MANUFACTORY';

UPDATE Builds
SET Help = 'TXT_KEY_BUILD_CONSUMED_HELP_ACADEMY'
WHERE Type = 'BUILD_ACADEMY';

-- Remove Features
UPDATE Builds
SET PrereqTech = 'TECH_MINING'
WHERE Type = 'BUILD_REMOVE_FOREST';

UPDATE Builds
SET PrereqTech = 'TECH_TRAPPING'
WHERE Type = 'BUILD_REMOVE_JUNGLE';

UPDATE Builds
SET PrereqTech = 'TECH_MASONRY'
WHERE Type = 'BUILD_REMOVE_MARSH';

UPDATE Builds
SET Time = 300
WHERE Type = 'BUILD_SCRUB_FALLOUT';

-- Village and Fort need to remove features
UPDATE BuildFeatures
SET Remove = 1
WHERE BuildType IN ('BUILD_TRADING_POST', 'BUILD_FORT');

INSERT INTO BuildFeatures
	(BuildType, FeatureType, Time, Remove)
VALUES
	('BUILD_EMBASSY', 'FEATURE_FOREST', NULL, 1),
	('BUILD_EMBASSY', 'FEATURE_JUNGLE', NULL, 1),
	('BUILD_EMBASSY', 'FEATURE_MARSH', NULL, 1);
