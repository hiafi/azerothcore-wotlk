-- Maraudon build D7: Landslide (12203). (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D7; the C++ is
-- mod-dungeon-bosses src/Maraudon/boss_landslide_rework.cpp; the spells, the binding and the Theradrim Shardling,
-- Avalanche Boulder and Avalanche Dust 302076-302078 are dbc-tools rows in
-- apps/dbc-tools/source/npcs/maraudon/landslide.py.)
--
-- 1. His four boss emotes (rule 99; rendered by _common.creature_text_sql, lib/test_mara_landslide.py checks it):
--    group 0 the Avalanche, 1 the debris closing a lane, 2 Trample, 3 the heroic first double slide. He had no text
--    (SELECT 2026-12-17).
-- 2. His four stock SmartAI rows (rule 135; the binding sets AIName ''): 0 Landslide 21808, 1 Knock Away 10101, 2
--    Trample 5568 (the script's Avalanche, Knock Away copy 222699 and Trample replace them) and 3 the minions'
--    despawn on death (the script's Cleanup despawns its own Shardlings 302076). No action list, no condition, no
--    template spells, no addon aura (SELECT 2026-12-17).
-- No spawn moves or hides: nothing else stands on the lane frame (the two Primordial Behemoths 54658 and 55098 stand
-- at x 302 and 297, the room's south-west mouth, and are cleared on the way in; STAGE-D7 report, open issues).

DELETE FROM `creature_text` WHERE `CreatureID` = 12203 AND `GroupID` IN (0, 1, 2, 3);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12203, 0, 0, '%s tears at the wall. The cave begins to slide!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Landslide (Maraudon build D7)'),
(12203, 1, 0, '%s drags the debris back into the slide!', 41, 0, 100, 0, 0, 0, 0, 0, 'Landslide (Maraudon build D7)'),
(12203, 2, 0, '%s lowers his head at $n!', 41, 0, 100, 0, 0, 0, 0, 0, 'Landslide (Maraudon build D7)'),
(12203, 3, 0, '%s roars. Every wall is coming down!', 41, 0, 100, 0, 0, 0, 0, 0, 'Landslide (Maraudon build D7)');

DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 12203 AND `id` IN (0, 1, 2, 3);
