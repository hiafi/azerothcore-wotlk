-- Sunken Temple build F-1a (R-1 ruling 3 C, .agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s10): the
-- side rows of the map-109 copies of the Mummified Atal'ai 5263 (302225) and the Atal'ai Priest 5269 (302226) that
-- dbc-tools does not declare. The templates, models and creature spells are dbc-tools rows
-- (source/npcs/sunken_temple/heroic_clones.py); rev_skeleton_sunken_temple.sql points the four kept lair spawns at
-- them. Each row copies the stock one (SELECT 2026-12-19): the resistances (nature 30, shadow 70), the Mummified's
-- template addon (bytes2 1), the Priest's equipment 1 (item 3361), both entry SmartAI scripts (the Mummified's
-- Fevered Plague; the Priest's heal and Shadow Bolt, which his spawn 39745's own guid rows 0 and 1 override) and both
-- creature_questitem rows (item 6181, the client's quest-item loot hint; RF-1A NT-2). Nothing of 5263 or 5269 changes
-- (map 0 keeps them). 302225-302226 are free (no live row, no other file names them).
DELETE FROM `creature_template_resistance` WHERE `CreatureID` IN (302225, 302226);
INSERT INTO `creature_template_resistance` (`CreatureID`, `School`, `Resistance`, `VerifiedBuild`) VALUES
(302225, 3, 30, 0),
(302225, 6, 70, 0),
(302226, 3, 30, 0),
(302226, 6, 70, 0);

DELETE FROM `creature_template_addon` WHERE `entry` = 302225;
INSERT INTO `creature_template_addon` (`entry`, `path_id`, `mount`, `bytes1`, `bytes2`, `emote`,
    `visibilityDistanceType`, `auras`) VALUES
(302225, 0, 0, 0, 1, 0, 0, '');

DELETE FROM `creature_equip_template` WHERE `CreatureID` = 302226;
INSERT INTO `creature_equip_template` (`CreatureID`, `ID`, `ItemID1`, `ItemID2`, `ItemID3`, `VerifiedBuild`) VALUES
(302226, 1, 3361, 0, 0, 0);

DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN (302225, 302226);
INSERT INTO `smart_scripts` (`entryorguid`, `source_type`, `id`, `link`, `event_type`, `event_phase_mask`,
    `event_chance`, `event_flags`, `event_param1`, `event_param2`, `event_param3`, `event_param4`, `event_param5`,
    `event_param6`, `action_type`, `action_param1`, `action_param2`, `action_param3`, `action_param4`,
    `action_param5`, `action_param6`, `target_type`, `target_param1`, `target_param2`, `target_param3`,
    `target_param4`, `target_x`, `target_y`, `target_z`, `target_o`, `comment`) VALUES
(302225, 0, 0, 0, 0, 0, 100, 0, 0, 6000, 7000, 11000, 0, 0, 11, 16186, 0, 0, 0, 0, 0, 5, 30, 0, 0, 0, 0, 0, 0, 0,
    'Mummified Atal\'ai - In Combat - Cast Fevered Plague'),
(302226, 0, 0, 0, 14, 0, 100, 0, 1000, 40, 4000, 6000, 0, 0, 11, 11642, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0,
    'Atal\'ai Priest - Friendly Missing Health - Cast Heal'),
(302226, 0, 1, 0, 0, 0, 100, 0, 0, 3000, 3000, 5000, 0, 0, 11, 9613, 64, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0,
    'Atal\'ai Priest - In Combat - Cast Shadow Bolt');

DELETE FROM `creature_questitem` WHERE `CreatureEntry` IN (302225, 302226);
INSERT INTO `creature_questitem` (`CreatureEntry`, `Idx`, `ItemId`, `VerifiedBuild`) VALUES
(302225, 0, 6181, 0),
(302226, 0, 6181, 0);
