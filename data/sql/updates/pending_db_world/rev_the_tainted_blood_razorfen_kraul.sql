-- Razorfen Kraul build D9: The Tainted Blood (301898), his Clots (301899) and the tainted puddle stalker (301900)
-- (.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D9 digest, s7 #15, #16, #23 A; build spec
-- docs/dungeons/razorfen-kraul-rework.md "The Tainted Blood"). The three creature_template rows, their models and
-- spells 220850-220853 are apps/dbc-tools rows (source/npcs/razorfen_kraul/the_tainted_blood.py); the fight is
-- modules/mod-dungeon-bosses src/RazorfenKraul/boss_the_tainted_blood_rework.cpp. Live rows read with SELECT on
-- 2026-12-10: no creature row for guid 3018980 or for any of 301898-301900, no creature_text for 301898-301900, the two
-- hidden guids below exist with spawnMask 1 (87319 Raging Agam'ar 4514, 87429 Blood of Agamaggan 4541).

-- His spawn (ruling 32: the second spot the designer gave with `.gps`, 2026-12-08), normal and heroic (spawnMask 3),
-- facing -1.31 (4.973185). Guid 3018980 = entry x 10 (the hand-SQL convention; RazorfenKraulRework.h
-- kTaintedBloodSpawnGuid, the instance's respawn veto key). The z is the designer's `.gps` height (60.4; inside the
-- room's z band 50.5-66.1; NAVMESH-REPORT section 10 item 7 asks for the in-game confirm). A boss's 86400 s respawn.
-- No wander, no path, no equipment (the stock Blood has none).
DELETE FROM `creature` WHERE `id` = 301898 AND `guid` = 3018980;
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
    `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `MovementType`, `VerifiedBuild`,
    `CreateObject`, `Comment`) VALUES
(3018980, 301898, 47, 0, 0, 3, 1, 0, 2038.2, 1740.6, 60.4, 4.973185, 86400, 0, 0, 0,
    'Razorfen Kraul D9: The Tainted Blood, the lower caves');

-- Rule 95 / s7 #15 and #16: hide the trash that would stand in his room. #15: the Blood of Agamaggan 87429, whose path
-- crosses his spot at 0.1 yd. #16: the Raging Agam'ar 87319, 13.8 yd away (inside the Clot ring). Kept: 87427, 87320,
-- the Agam'ar 87423 and the upper tier as the approach.
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 4541 AND `guid` = 87429;
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 4514 AND `guid` = 87319;

-- His texts (TaintedBloodLogic.h TaintedBloodTexts, 0-based): the shed, the heroic double shed, a Clot taken back in.
DELETE FROM `creature_text` WHERE `CreatureID` = 301898 AND `GroupID` IN (0, 1, 2);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(301898, 0, 0, '%s sheds a Clot!', 41, 0, 100, 0, 0, 0, 0, 0, 'The Tainted Blood (Razorfen Kraul build D9)'),
(301898, 1, 0, '%s sheds two Clots!', 41, 0, 100, 0, 0, 0, 0, 0, 'The Tainted Blood (Razorfen Kraul build D9)'),
(301898, 2, 0, '%s takes the Clot back into itself and mends.', 41, 0, 100, 0, 0, 0, 0, 0,
    'The Tainted Blood (Razorfen Kraul build D9)');
