-- Blackfathom Deeps build WP-D6, Twilight Lord Kelris (4832): his new creature_text and the Waking Light's (rule 99,
-- no number in any line; build spec docs/dungeons/blackfathom-deeps-rework.md "Twilight Lord Kelris"). Rendered by
-- creature_text_sql of TEXTS and LIGHT_TEXTS in apps/dbc-tools/source/npcs/blackfathom_deeps/twilight_lord_kelris.py
-- (lib/test_blackfathom_deeps_kelris.py pins the two). 4832 group 3 is the Dream's boss emote naming each dreamer
-- (KelrisLogic.h TEXT_DREAM); his stock groups 0-2 (the aggro yell, "Sleep..." and the death yell, with their sounds
-- and broadcast texts; SELECT 2026-12-11) are kept and not touched here. 301943 group 0 is the heroic awake light
-- naming its dreamer (LIGHT_TEXT_MARK). 301943 had no rows (SELECT 2026-12-11). No spawn changes: the S0 rev drops
-- his SmartAI and the heroic emitter widens his spawn.
DELETE FROM `creature_text` WHERE `CreatureID` = 4832 AND `GroupID` = 3;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(4832, 3, 0, '%s draws $n into his meditation!', 41, 0, 100, 0, 0, 0, 0, 0, 'Twilight Lord Kelris');
DELETE FROM `creature_text` WHERE `CreatureID` = 301943 AND `GroupID` = 0;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(301943, 0, 0, 'The light of $n''s dream.', 12, 0, 100, 0, 0, 0, 0, 0, 'Waking Light (Kelris)');
