-- Stormwind Stockade build WP-D3: Dextren Ward 1663 (.agents/plans/stormwind-stockade-build/
-- stormwind-stockade-build.HANDOFF.md s3.5 D3 digest, rule 33; build spec docs/dungeons/stormwind-stockade-rework.md
-- "Dextren Ward", Text). He has no stock lines (SELECT 2026-12-06: no creature_text row for 1663); all are new. His
-- lines are 1663 groups 0-4 (yells type 14, the Grave Dust emote type 41, rule 33). The guards' two lines live on the
-- shared Captured Stockade Guard 301520 in Dextren's band, groups 20-29 (orchestrator ruling: Targorr 10-19, Dextren
-- 20-29, Kam 30-39, Hamhock 40-49), so this rev never touches another boss's lines. Language 0: Horde players reach him
-- through the Finder. The binding, the spells and the Risen are apps/dbc-tools rows
-- (source/npcs/stormwind_stockade/dextren_ward.py); his stock SmartAI (rows 0-2) is dropped by the S0 rev.
DELETE FROM `creature_text` WHERE `CreatureID` = 1663;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(1663, 0, 0, 'More stock, walking right in!', 14, 0, 100, 0, 0, 0, 0, 0, 'Dextren Ward - aggro'),
(1663, 1, 0, 'Up! Morbent paid good coin for that bottle!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Dextren Ward - Morbent''s Draught (DW1)'),
(1663, 2, 0, '%s turns to $n and draws a breath of grave dust!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Dextren Ward - Grave Dust (DW4)'),
(1663, 3, 0, 'One less guardsman. One more of mine.', 14, 0, 100, 0, 0, 0, 0, 0, 'Dextren Ward - a guard dies'),
(1663, 4, 0, 'No guards left? Then eat them!', 14, 0, 100, 0, 0, 0, 0, 0, 'Dextren Ward - the Risen turn (DW5)');

DELETE FROM `creature_text` WHERE `CreatureID` = 301520 AND `GroupID` BETWEEN 20 AND 29;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(301520, 20, 0, 'Get it off him! Get it off!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Captured Stockade Guard (Dextren) - the first Gnaw of a raise'),
(301520, 21, 0, 'We owe you our lives.', 12, 0, 100, 0, 0, 0, 0, 0,
    'Captured Stockade Guard (Dextren) - his death, guards alive');
