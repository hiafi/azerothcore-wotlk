-- Molten Core build D1: Lucifron (12118): his emotes, his patrol and his Flamewaker Protectors (12119)
-- (docs/dungeons/molten-core-lucifron-rework.md). The bindings, creatures 302265-302268 and spells 224900-224925 are
-- apps/dbc-tools rows (source/npcs/molten_core/lucifron.py). Live rows read with SELECT on 2026-12-23: Lucifron is guid
-- 56605, his Protectors 56606 and 56607 (every spawn of 12119); 12118 has no creature_text; only 56605 walks path
-- 566050.

-- His lines. lib/test_mcore_lucifron.py renders the same text.
DELETE FROM `creature_text` WHERE `CreatureID` = 12118 AND `GroupID` IN (0, 1, 2, 3);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12118, 0, 0, '%s begins to weave a curse over the raid!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D1: Lucifron'),
(12118, 1, 0, '%s begins to send his captives against the raid!',
    41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D1: Lucifron'),
(12118, 2, 0, '%s begins to bind his captives anew!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D1: Lucifron'),
(12118, 3, 0, '%s begins to loose a hunter on the cursed!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D1: Lucifron');

-- The Protectors leave the map: the captives are his guard now.
DELETE FROM `creature` WHERE `guid` IN (56606, 56607) AND `id` = 12119;
DELETE FROM `creature_addon` WHERE `guid` IN (56606, 56607);
DELETE FROM `linked_respawn` WHERE `guid` IN (56606, 56607) AND `linkedGuid` = 56605 AND `linkType` = 0;
DELETE FROM `smart_scripts` WHERE `entryorguid` = 12119 AND `source_type` = 0;

-- He walked his path at the head of a formation of three. He stands at his spawn, among his captives.
DELETE FROM `creature_formations` WHERE `leaderGUID` = 56605 AND `memberGUID` IN (56605, 56606, 56607);
UPDATE `creature` SET `MovementType` = 0, `wander_distance` = 0 WHERE `guid` = 56605 AND `id` = 12118;
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 56605;
DELETE FROM `waypoint_data` WHERE `id` = 566050;
