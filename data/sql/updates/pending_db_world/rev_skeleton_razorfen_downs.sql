-- Razorfen Downs build WP-S0, the skeleton (.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.2
-- "Spawns", s7 #2, #15 A, #16 A, #17 A, #18 A, #19 A, #23 A, #36 A, rule 120). The stock instance is replaced at load
-- by modules/mod-dungeon-bosses src/RazorfenDowns/instance_razorfen_downs_rework.cpp (same script name); the stock
-- files in src/server/scripts/Kalimdor/RazorfenDowns/ stay as they are. The boss bindings (ScriptName, AIName '',
-- health, immunity, flags) and Belnistrasz's controller binding are dbc-tools rows (source/npcs/razorfen_downs/).
-- Gameobject guid 3015900 (the Phylactery's entry x10; 3015900-3015999 free, SELECT 2026-12-12).

-- The stock SmartAI of every boss the rework scripts, so no boss WP deletes them again (37 rows, SELECT 2026-12-12):
-- Ragglesnout 7354 (5, his despawn row among them: the instance rolls him now), Tuten'kash 7355 (4), Plaguemaw the
-- Rotting 7356 (1), Mordresh Fire Eye 7357 (8), Amnennar the Coldbringer 7358 (13), Glutton 8567 (6). None has an
-- action list or a SmartAI condition (SELECT 2026-12-12).
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN (7354, 7355, 7356, 7357, 7358, 8567);

-- The gong 148917 rings once (s7 #15 A). Its ring row 0 (on gossip hello, while instance data 148917 is 0: summon
-- group 1, linked to row 3, which makes the gong not selectable) stays with its condition (group 1). The second and
-- third rings (rows 1 and 2 and their conditions, groups 2 and 3), the counter rows 5 to 7 and the Fiend and Reaver
-- death counters that fed them go. The instance writes data 148917 now: 1 when Tuten'kash is summoned, 3 at his death.
DELETE FROM `smart_scripts` WHERE `source_type` = 1 AND `entryorguid` = 148917 AND `id` IN (1, 2, 5, 6, 7);
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceEntry` = 148917 AND `SourceId` = 1
    AND `SourceGroup` IN (2, 3);
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 7349 AND `id` = 1;
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 7351 AND `id` = 2;

-- The one ring's summon group: four Tomb Fiends and two Tomb Reavers (the stock web points' layout, moved by the same
-- offset) around Tuten'kash at his fight spot in the room west of the gong (RazorfenDownsRework.h kWebFightSpot, the
-- user's GPS, HANDOFF s10 #14 A; z on the mesh floor; his stock group 3 put him on the shelf at (2487.94, 804.22)).
-- The shelf's and the passage's Fiends and Reavers go. Manual despawn (summonType 8), as stock (SELECT 2026-12-12).
DELETE FROM `creature_summon_groups` WHERE `summonerId` = 148917 AND `summonerType` = 1;
INSERT INTO `creature_summon_groups` (`summonerId`, `summonerType`, `groupId`, `entry`, `position_x`, `position_y`,
    `position_z`, `orientation`, `summonType`, `summonTime`, `Comment`) VALUES
(148917, 1, 1, 7349, 2515.93, 857.34, 47.9, 2.02458, 8, 0, 'Razorfen Downs S0: the gong, a web Tomb Fiend'),
(148917, 1, 1, 7349, 2516.17, 861.43, 47.8, 4.81711, 8, 0, 'Razorfen Downs S0: the gong, a web Tomb Fiend'),
(148917, 1, 1, 7349, 2519.37, 863.14, 47.8, 2.1293, 8, 0, 'Razorfen Downs S0: the gong, a web Tomb Fiend'),
(148917, 1, 1, 7349, 2519.38, 857.88, 47.9, 1.6057, 8, 0, 'Razorfen Downs S0: the gong, a web Tomb Fiend'),
(148917, 1, 1, 7351, 2517.5, 855.19, 47.7, 4.64258, 8, 0, 'Razorfen Downs S0: the gong, a web Tomb Reaver'),
(148917, 1, 1, 7351, 2517.97, 861.5, 47.7, 0.680678, 8, 0, 'Razorfen Downs S0: the gong, a web Tomb Reaver'),
(148917, 1, 1, 7355, 2517.68, 859.25, 47.68, 0.636, 8, 0, 'Razorfen Downs S0: the gong, Tuten''kash at his fight spot');

-- Belnistrasz 8516 moves from his hall to the idol room's channel point (s7 #16 A, RazorfenDownsRework.h
-- kChannelPoint), facing the idol's mouth; his controller (D1) starts the event from his gossip. His spawn stands
-- still (MovementType 0, as stock); his template addon's stock escort path 871710 is unused (no waypoint motion).
UPDATE `creature` SET `position_x` = 2575.6, `position_y` = 950.1, `position_z` = 52.8, `orientation` = 5.39
    WHERE `id` = 8516 AND `guid` = 87171;

-- Ambassador Malcin 12865 leaves the Barrens (map 1) for Mordresh's mound (s3.2 "Spawns", RazorfenDownsRework.h
-- kMalcinSpot; Q owns his template's change to a level 37 elite). The same spawn row moves, so his addon row (bytes2
-- 1) follows; normal only (spawnMask 1; HANDOFF s7 #41 A, WP-H), respawn as the bosses (86400). F-Q (the user, R-Q
-- m2): 35.5 yd from the mound's foot and 26.6 from the nearest flock cluster (D), on the B0 mesh, facing the foot.
UPDATE `creature` SET `map` = 129, `zoneId` = 0, `areaId` = 0, `spawnMask` = 1, `position_x` = 2449.3,
    `position_y` = 713.3, `position_z` = 55.9, `orientation` = 5.43, `spawntimesecs` = 86400
    WHERE `id` = 12865 AND `guid` = 13987;

-- Glutton stands in his hall among the corpses (s7 #19 A): his 351 yd patrol (path 872420, 10 points) goes.
UPDATE `creature` SET `MovementType` = 0 WHERE `id` = 8567 AND `guid` = 87242;
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 87242;
DELETE FROM `waypoint_data` WHERE `id` = 872420;

-- The pull neighbors are hidden, never deleted (rule 95; spawnMask 0, so the heroic emitter's `| 2` leaves them
-- hidden). s7 #18 A: the Battle Boar Horrors 31980 (its path crosses the channel point and the web spot) and 42787;
-- the Withered Reaver 31979 and Quilguard 31978 at the web fight spot; Mordresh's 22 Skeletal Servants (his flock
-- replaces them); Glutton's hall patrols that cross the corpses (42678, 42681, 87226, 42709, 42710, 87227) and the
-- Warrior 87224 0.9 yd from corpse 3. s7 #23 A: Ragglesnout's stock 7-pack (87196-87200, 87207, 87208). No formation,
-- pool or game event names any of them (SELECT 2026-12-12).
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 7334 AND `guid` IN (31980, 42787);
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 7328 AND `guid` = 31979;
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 7329 AND `guid` = 31978;
-- HANDOFF s10 #14 A: the live 5-pack within 16.5 yd of Tuten'kash's fight spot in the room west of the gong
-- (SELECT 2026-12-13; no addon path, formation, pool or other rev names them; the Roach 42697 stays).
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 7329 AND `guid` IN (42699, 42711, 42712);
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 7337 AND `guid` = 42713;
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 7328 AND `guid` = 42700;
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 7343 AND `guid` IN (87172, 87173, 87174, 87175, 87177, 87178,
    87179, 87180, 87181, 87182, 87183, 87184, 87185, 87186, 87188, 87189, 87190, 87191, 87192, 87193, 87194, 87195);
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 7352 AND `guid` IN (42678, 87197);
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 7341 AND `guid` IN (42681, 87226);
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 7343 AND `guid` IN (42709, 42710, 87207, 87208);
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 7348 AND `guid` IN (87227, 87196);
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 7344 AND `guid` IN (87224, 87198, 87199);
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 4076 AND `guid` = 87200;
-- HANDOFF s10 #38 B: the Warrior 87221, 2.8 yd from Glutton's corpse cell 2 (SELECT 2026-12-13: no addon path,
-- formation, linked respawn, pool, game event, SAI or condition names it).
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 7344 AND `guid` = 87221;

-- The Coldbringer's Phylactery 301590 (s3.5 D6H, rule 120, s7 #36 A): the stock SC_BloodOrb look (GODI 8365), a
-- goober (type 10: no lock, no spell, no despawn) whose use go_coldbringers_phylactery takes whole (it arms or undoes
-- The Long Cold through the instance's DATA_LONG_COLD_ARMED; bots and players in combat are refused). Upsert:
-- gameobject_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301590, 10, 8365, 'Coldbringer''s Phylactery', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, '', 'go_coldbringers_phylactery', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `Data0` = VALUES(`Data0`), `AIName` = VALUES(`AIName`),
    `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` = 301590;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301590, 0, 0, 0, 0, 0, 0, 0, 0);

-- Its spawn at the climb's second landing (RazorfenDownsRework.h kLanding2, the user's in-game capture):
-- (2349.2146, 962.0936, 42.3216), o 5.348. Heroic only (spawnMask 2: the hard mode is heroic only, as Blackfathom
-- Deeps's Twilight Reliquary); the instance keeps it not selectable while Amnennar fights or once he is DONE.
DELETE FROM `gameobject` WHERE `guid` = 3015900 AND `id` = 301590;
INSERT INTO `gameobject` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `position_x`,
    `position_y`, `position_z`, `orientation`, `rotation0`, `rotation1`, `rotation2`, `rotation3`, `spawntimesecs`,
    `animprogress`, `state`, `ScriptName`, `VerifiedBuild`, `Comment`) VALUES
(3015900, 301590, 129, 0, 0, 2, 1, 2349.2146, 962.0936, 42.3216, 5.348, 0, 0, 0.450739, -0.892656, 300, 255, 1, '',
    0, 'Razorfen Downs S0: the Coldbringer''s Phylactery (The Long Cold, heroic only)');
