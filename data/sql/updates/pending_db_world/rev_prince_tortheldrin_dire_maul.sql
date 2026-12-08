-- Dire Maul build WP-D8: Prince Tortheldrin (11486), West (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md
-- s3.5 D8 digest; build spec docs/dungeons/dire-maul-2-west.md "Prince Tortheldrin"). His template binding, health
-- and spells, and the Stream Source (301675, summoned by the script), are apps/dbc-tools rows (source/npcs/dire_maul/
-- prince_tortheldrin.py); the fight is modules/mod-dungeon-bosses src/DireMaul/boss_prince_tortheldrin_rework.cpp.
-- Live rows read with SELECT on 2026-12-07. S0's rev already made him hostile (faction 14, npcflag 0), took his
-- SmartAI rows 0-1 (the gossip gate) and their condition.

-- His remaining stock SmartAI goes (the script replaces it): rows 2-7 (Dual Wield 674 and Thrash 3417 on reset, the
-- script keeps both; Arcane Blast 22920, Whirlwind 13736, Counterspell 20537; the death row's instance data 1, which
-- the instance's BOSS_PRINCE state replaces, ruling 47). No conditions reference these rows.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 11486 AND `source_type` = 0 AND `id` BETWEEN 2 AND 7;

-- His lines 1-8 (SP "Text", hub ruling 130). Line 0, the stock aggro yell with its sound, is kept.
DELETE FROM `creature_text` WHERE `CreatureID` = 11486 AND `GroupID` BETWEEN 1 AND 8;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(11486, 1, 0, '%s''s blades burn.', 41, 0, 100, 0, 0, 0, 0, 0, 'Prince Tortheldrin - PT1 fire enchant'),
(11486, 2, 0, '%s''s blades frost over.', 41, 0, 100, 0, 0, 0, 0, 0, 'Prince Tortheldrin - PT1 frost enchant'),
(11486, 3, 0, '%s''s blades hum with arcane force.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Prince Tortheldrin - PT1 arcane enchant'),
(11486, 4, 0, 'Immol''thar! Your prince thirsts!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Prince Tortheldrin - PT5 Draught of the Demon'),
(11486, 5, 0, 'Thief! That power is mine by right!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Prince Tortheldrin - PT6 a stream stolen'),
(11486, 6, 0, 'Yes... ten thousand years, and it is still sweet.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Prince Tortheldrin - PT5 Borrowed Power gained'),
(11486, 7, 0, 'Your little spells bore me.', 14, 0, 100, 0, 0, 0, 0, 0, 'Prince Tortheldrin - PT7 Counterspell'),
(11486, 8, 0, 'Without me... the chains... will not hold...', 14, 0, 100, 0, 0, 0, 0, 0,
    'Prince Tortheldrin - death');
