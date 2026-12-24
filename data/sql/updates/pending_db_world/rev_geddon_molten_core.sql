-- Molten Core build D6: Baron Geddon (12056): his new emotes and the end of his patrol
-- (docs/dungeons/molten-core-baron-geddon-rework.md; .agents/plans/molten-core-build/molten-core-build.HANDOFF.md
-- s3.7). The binding, his immunity row and the spells 225320-225338 are apps/dbc-tools rows
-- (source/npcs/molten_core/geddon.py). Live rows read with SELECT on 2026-12-23: he is guid 56655, 12056 has text group
-- 0 alone, he alone walks path 566550 (17 points), and nothing else (smart_scripts, formations) names him.

-- The bomb, Inferno and the wave. Group 0 stays the stock emote ("performs one last service for Ragnaros"): it is said
-- as Armageddon begins. lib/test_mcore_geddon.py renders the same text.
DELETE FROM `creature_text` WHERE `CreatureID` = 12056 AND `GroupID` IN (1, 2, 3);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12056, 1, 0, '%s begins to light another fuse!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D6: Baron Geddon'),
(12056, 2, 0, '%s begins to burn with a rising fire!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D6: Baron Geddon'),
(12056, 3, 0, '%s begins to call a wave of lava!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D6: Baron Geddon');

-- He patrolled the whole ramp. He stands at his spawn; when Shazzrah is dead the script walks him to that room.
UPDATE `creature` SET `MovementType` = 0, `wander_distance` = 0 WHERE `guid` = 56655 AND `id` = 12056;
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 56655;
DELETE FROM `waypoint_data` WHERE `id` = 566550;
