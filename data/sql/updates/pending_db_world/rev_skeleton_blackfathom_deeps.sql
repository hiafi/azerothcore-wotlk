-- Blackfathom Deeps build WP-S0, the skeleton (.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md
-- s3.2 "Spawns" and "Fires", s7 #2, #17 A, #18 A, #19, rulings 1-3). The stock instance is replaced at load by
-- modules/mod-dungeon-bosses src/BlackfathomDeeps/instance_blackfathom_deeps_rework.cpp (same script name); the stock
-- file in src/server/scripts/Kalimdor/BlackfathomDeeps/ stays as it is. The boss bindings (ScriptName, AIName '',
-- health, immunity, flags) and the two wave copies' templates are dbc-tools rows (source/npcs/blackfathom_deeps/).
-- Guids: creature 3019580 (Baron; 3019200-3019699 free) and gameobject 3015800 (3015800-3015899 free), checked
-- 2026-12-11.

-- The stock SmartAI of every boss the rework scripts, so no boss WP deletes them again (25 rows, SELECT 2026-12-11):
-- Baron Aquanis 12876 (3), Ghamoo-ra 4887 (1), Lady Sarevess 4831 (6), Gelihast 6243 (3: his death wrote data 0, the
-- instance now writes it at his slot's DONE), Lorgus Jett 12902 (2), Twilight Lord Kelris 4832 (6), Aku'mai 4829 (4:
-- her death wrote data 5, the instance now writes it). Old Serra'kis 4830 had none. None has an action list or a
-- SmartAI condition (SELECT 2026-12-11).
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN (12876, 4887, 4831, 6243, 12902, 4832, 4829);

-- Baron Aquanis is no longer summoned by the Fathom Stone 177964 (its one row: on deactivate, summon 12876 for 30 s);
-- he is a placed boss (ruling 3). The stone stays as scenery with no SmartAI.
DELETE FROM `smart_scripts` WHERE `source_type` = 1 AND `entryorguid` = 177964;
UPDATE `gameobject_template` SET `AIName` = '' WHERE `entry` = 177964;

-- Baron's spawn (ruling 3, s3.5 D1): the first pool, (-328.73, 43.61, -56.11), o 3.152, 2.2 yd over the surface (rule
-- 95's hover exception; D1 sets his hover). Both difficulties (spawnMask 3), respawn as the other bosses (86400), no
-- movement.
DELETE FROM `creature` WHERE `guid` = 3019580 AND `id` = 12876;
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
    `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `currentwaypoint`,
    `curhealth`, `curmana`, `MovementType`, `npcflag`, `unit_flags`, `dynamicflags`, `ScriptName`, `VerifiedBuild`,
    `CreateObject`, `Comment`) VALUES
(3019580, 12876, 48, 0, 0, 3, 1, 0, -328.73, 43.61, -56.11, 3.152, 86400, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
    'Blackfathom Deeps S0: Baron Aquanis, the first boss (ruling 3)');

-- Lady Sarevess moves to the island's main body (ruling 2): (-294.27, 345.15, -52.75), o 3.858 (NAVMESH 5.3).
UPDATE `creature` SET `position_x` = -294.27, `position_y` = 345.15, `position_z` = -52.75, `orientation` = 3.858
    WHERE `id` = 4831 AND `guid` = 26129;

-- The pull neighbors are hidden, never deleted (s7 #18 A, rule 95; spawnMask 0, so the heroic emitter's `| 2` leaves
-- them hidden): the Sea Witches 26120 and 26119 (Sarevess), the Blindlight murlocs 18740, 18742, 18745 (Muckdwellers)
-- and 18741, 18748 (Oracles) (Gelihast), the Hellcaller 26288 and the Myrmidon 26287 (Lorgus), the Threshfin 27416
-- (Serra'kis). No formation names them (SELECT 2026-12-11).
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 4805 AND `guid` IN (26120, 26119);
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 4819 AND `guid` IN (18740, 18742, 18745);
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 4820 AND `guid` IN (18741, 18748);
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 4799 AND `guid` = 26288;
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 4807 AND `guid` = 26287;
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 4827 AND `guid` = 27416;

-- The Fires of Aku'mai (s3.2 "Fires", s7 #17 A, ruling 42): the four GO SmartAI rows stay (on gossip hello: set data N
-- to 3, linked: summon group 1) and each gains a condition so it fires only while its own fire is unlit: instance data
-- N (1-4) is not DONE (3). Source type 22 (SmartAI event), group = event id 0 + 1, source id 1 (a game object). A lit
-- fire's click summons nothing again.
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceEntry` BETWEEN 21118 AND 21121;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`, `SourceGroup`, `SourceEntry`, `SourceId`, `ElseGroup`,
    `ConditionTypeOrReference`, `ConditionTarget`, `ConditionValue1`, `ConditionValue2`, `ConditionValue3`,
    `NegativeCondition`, `ErrorType`, `ErrorTextId`, `ScriptName`, `Comment`) VALUES
(22, 1, 21118, 1, 0, 13, 0, 1, 3, 0, 1, 0, 0, '', 'Fire of Aku''mai 21118 - lights while instance data 1 is not DONE'),
(22, 1, 21119, 1, 0, 13, 0, 2, 3, 0, 1, 0, 0, '', 'Fire of Aku''mai 21119 - lights while instance data 2 is not DONE'),
(22, 1, 21120, 1, 0, 13, 0, 3, 3, 0, 1, 0, 0, '', 'Fire of Aku''mai 21120 - lights while instance data 3 is not DONE'),
(22, 1, 21121, 1, 0, 13, 0, 4, 3, 0, 1, 0, 0, '', 'Fire of Aku''mai 21121 - lights while instance data 4 is not DONE');

-- The waves of fires 21118 and 21120 summon the copies 301920 (Aku'mai Snapjaw, of 4825) and 301921 (Barbed
-- Crustacean, of 4823) so the portal count never counts the placed Snapjaws and Crustaceans (s7 #17 A). The groups of
-- 21119 (4977) and 21121 (4978) stay: those entries are only ever summoned.
UPDATE `creature_summon_groups` SET `entry` = 301920
    WHERE `summonerId` = 21118 AND `summonerType` = 1 AND `groupId` = 1 AND `entry` = 4825;
UPDATE `creature_summon_groups` SET `entry` = 301921
    WHERE `summonerId` = 21120 AND `summonerType` = 1 AND `groupId` = 1 AND `entry` = 4823;

-- The copies' SmartAI, as the stock rows of 4825 (Ravage on the victim every 7-11 s / 11-18 s from 1.9-7 s; set in
-- combat with the zone on summon) and 4823 (set in combat with the zone on summon), SELECT 2026-12-11.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN (301920, 301921);
INSERT INTO `smart_scripts` (`entryorguid`, `source_type`, `id`, `link`, `event_type`, `event_phase_mask`,
    `event_chance`, `event_flags`, `event_param1`, `event_param2`, `event_param3`, `event_param4`, `event_param5`,
    `event_param6`, `action_type`, `action_param1`, `action_param2`, `action_param3`, `action_param4`, `action_param5`,
    `action_param6`, `target_type`, `target_param1`, `target_param2`, `target_param3`, `target_param4`, `target_x`,
    `target_y`, `target_z`, `target_o`, `comment`) VALUES
(301920, 0, 0, 0, 0, 0, 100, 0, 1900, 7000, 11000, 18000, 0, 0, 11, 8391, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0,
    'Aku''mai Snapjaw (fire wave) - In Combat - Cast Ravage'),
(301920, 0, 1, 0, 54, 0, 100, 512, 0, 0, 0, 0, 0, 0, 38, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0,
    'Aku''mai Snapjaw (fire wave) - Is Summoned - Set In Combat With Zone'),
(301921, 0, 0, 0, 54, 0, 100, 512, 0, 0, 0, 0, 0, 0, 38, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0,
    'Barbed Crustacean (fire wave) - Is Summoned - Set In Combat With Zone');

-- The copies' addon rows, as 4825's and 4823's (bytes2 1; the Crustacean's aura 9464), SELECT 2026-12-11.
DELETE FROM `creature_template_addon` WHERE `entry` IN (301920, 301921);
INSERT INTO `creature_template_addon` (`entry`, `path_id`, `mount`, `bytes1`, `bytes2`, `emote`,
    `visibilityDistanceType`, `auras`) VALUES
(301920, 0, 0, 0, 1, 0, 0, NULL),
(301921, 0, 0, 0, 1, 0, 0, '9464');

-- The Twilight Reliquary 301580 (s3.5 D8H, rulings 51, 53, 54): the stock Twilight Tablet look (GODI 6419, ruling
-- #28 A), a goober (type 10: no lock, no spell, no despawn) whose use go_twilight_reliquary takes whole (it arms or
-- disarms The Void through the instance's DATA_VOID_ARMED; bots and players in combat are refused). Upsert:
-- gameobject_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301580, 10, 6419, 'Twilight Reliquary', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, '', 'go_twilight_reliquary', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `Data0` = VALUES(`Data0`), `AIName` = VALUES(`AIName`),
    `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` = 301580;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301580, 0, 0, 0, 0, 0, 0, 0, 0);

-- Its spawn on Kelris's dais at the user's in-game capture (2026-12-11 GPS (d), superseding s7 #19's estimate):
-- (-801.834, -198.102, -25.873), o 2.559. Heroic only (spawnMask 2: the hard mode is heroic only, as Ragefire Chasm's
-- Blood Shrine); the instance keeps it not selectable until Kelris is dead and before Aku'mai is.
DELETE FROM `gameobject` WHERE `guid` = 3015800 AND `id` = 301580;
INSERT INTO `gameobject` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `position_x`,
    `position_y`, `position_z`, `orientation`, `rotation0`, `rotation1`, `rotation2`, `rotation3`, `spawntimesecs`,
    `animprogress`, `state`, `ScriptName`, `VerifiedBuild`, `Comment`) VALUES
(3015800, 301580, 48, 0, 0, 2, 1, -801.834, -198.102, -25.873, 2.559, 0, 0, 0.957872, 0.287194, 300, 255, 1, '', 0,
    'Blackfathom Deeps S0: the Twilight Reliquary (The Void, heroic only)');
