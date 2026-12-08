-- Dire Maul build WP-D3: Lethtendris (14327) with Pimgib (14349), East (.agents/plans/dire-maul-build/
-- dire-maul-build.HANDOFF.md s3.5 D3 digest, s3.8, s7 #12; build spec docs/dungeons/dire-maul-1-east.md "Lethtendris
-- with Pimgib"). Their template bindings, health and spells are apps/dbc-tools rows (source/npcs/dire_maul/
-- lethtendris.py); the fight is modules/mod-dungeon-bosses src/DireMaul/boss_lethtendris_rework.cpp. Live rows read
-- with SELECT on 2026-12-07.

-- Their stock SmartAI goes (the script replaces it): her rows 0-5 (Void Bolt, Shadow Bolt Volley, Immolate, Enlarge on
-- Pimgib, the two curses) and his rows 0-2 (Fireball, Flame Buffet, Blast Wave). Her row 3's condition (type 22,
-- group 4: Pimgib within 25 yd for Enlarge) goes with it. The type 13 condition of the stock Enlarge 22710 (its target
-- entry 14349) stays: a stock spell row, no longer cast.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 14327 AND `source_type` = 0 AND `id` BETWEEN 0 AND 5;
DELETE FROM `smart_scripts` WHERE `entryorguid` = 14349 AND `source_type` = 0 AND `id` BETWEEN 0 AND 2;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 4 AND `SourceEntry` = 14327
    AND `SourceId` = 0;

-- Section 7 #12: her patrol 2482990 (8 points) and Pimgib's follower row (group 514 behind her) go. She stands at her
-- spawn (-5.45, -441.13) [DB]; her addon keeps its other columns (bytes2 1).
UPDATE `creature` SET `MovementType` = 0 WHERE `guid` = 248299 AND `id` = 14327;
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 248299;
DELETE FROM `waypoint_data` WHERE `id` = 2482990;
DELETE FROM `creature_formations` WHERE `leaderGUID` = 248299 AND `memberGUID` IN (248299, 248300);

-- Pimgib channels at the Web (LT1): his spawn moves from her side to the Web's east face at the south end of the room
-- (NAVMESH east_leth: clearance 8.9 yd, 312 of 314 sq yd of the 10 yd circle on floor; z the floor's), facing her.
-- He stands still (MovementType 0, as before); the script calls him back to this spot (LethtendrisLogic.h
-- kPimgibSpot holds the same numbers).
UPDATE `creature` SET `position_x` = -47, `position_y` = -450, `position_z` = 16.41, `orientation` = 0.211
    WHERE `guid` = 248300 AND `id` = 14349;

-- The Web (LT1, hub gap 7): a new object at the south end, GODI 6688 (Lethtendris's web) at 0.35, 3 yd behind
-- Pimgib, facing north. Type 5 (generic): no use, no loot. The Flow's source stalker 301640 (a kit helper declared by
-- lethtendris.py) stands on it: it channels the beam into Pimgib and carries the floor patch.
-- Upsert: gameobject_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301499, 5, 6688, 'The Web', '', '', '', 0.35, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);

DELETE FROM `gameobject_template_addon` WHERE `entry` = 301499;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301499, 0, 0, 0, 0, 0, 0, 0, 0);

-- Both spawns carry spawnMask 3 here (rule 21): the generated heroic rev sorts before this file, so its
-- `spawnMask | 2` UPDATE would find no row yet (docs/bugs-and-fixes.md, Blackrock Spire 2026-11-16).
DELETE FROM `gameobject` WHERE `guid` = 3014990 AND `id` = 301499;
INSERT INTO `gameobject` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `position_x`,
    `position_y`, `position_z`, `orientation`, `rotation0`, `rotation1`, `rotation2`, `rotation3`, `spawntimesecs`,
    `animprogress`, `state`, `ScriptName`, `VerifiedBuild`, `Comment`) VALUES
(3014990, 301499, 429, 0, 0, 3, 1, -50, -450, 16.41, 1.5708, 0, 0, 0.707108, 0.707106, 7200, 255, 1, '', 0,
    'Dire Maul D3: The Web (Lethtendris, the Flow''s source)');

DELETE FROM `creature` WHERE `guid` = 3016400 AND `id` = 301640;
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
    `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `MovementType`, `VerifiedBuild`,
    `CreateObject`, `Comment`) VALUES
(3016400, 301640, 429, 0, 0, 3, 1, 0, -50, -450, 16.41, 0, 300, 0, 12340, 0,
    'Dire Maul D3: Web Flow (the Flow''s source on the Web)');

-- Her lines (no stock rows; SP "Lines", hub ruling 130). Group 1 (each Gorged stack) is a plain monster emote so the
-- 5 s stacks stay in the chat frame, not the raid warning frame.
DELETE FROM `creature_text` WHERE `CreatureID` = 14327;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14327, 0, 0, 'Mine. It is all mine. Pimgib, more!', 14, 0, 100, 0, 0, 0, 0, 0, 'Lethtendris - aggro'),
(14327, 1, 0, '%s swells with stolen magic.', 16, 0, 100, 0, 0, 0, 0, 0, 'Lethtendris - LT1 a Gorged stack'),
(14327, 2, 0, 'No! No, no, I need it!', 14, 0, 100, 0, 0, 0, 0, 0, 'Lethtendris - LT7 Pimgib dies'),
(14327, 3, 0, 'Come back, Pimgib. Feed me.', 14, 0, 100, 0, 0, 0, 0, 0, 'Lethtendris - LT9 the summon'),
(14327, 4, 0, 'Empty... then I will drink you instead.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Lethtendris - LT10 Starved (heroic)'),
(14327, 5, 0, 'So... hungry...', 14, 0, 100, 0, 0, 0, 0, 0, 'Lethtendris - death');
