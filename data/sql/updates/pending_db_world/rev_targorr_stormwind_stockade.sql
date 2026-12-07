-- Stormwind Stockade build WP-D1: Targorr the Dread (1696), the rows dbc-tools cannot declare
-- (.agents/plans/stormwind-stockade-build/stormwind-stockade-build.HANDOFF.md s3.5 D1 digest; build spec
-- docs/dungeons/stormwind-stockade-rework.md "Targorr the Dread", Text). His template (boss_targorr_rework, AIName '',
-- HealthModifier 56.84, immunity 1972) and the spells 216580-216593 are apps/dbc-tools
-- source/npcs/stormwind_stockade/targorr.py; his SmartAI rows 0-2 go with WP-S0's rev (the script casts Dual Wield 674
-- out of combat and Enrage 8599 at 30% itself). His stock text group 0 ("%s goes into a frenzy!"), his
-- creature_template_addon (Thrash 3417, s7 #30 a), spawn 84027, equipment and loot are untouched.

-- His new lines (groups 1-6, SP 491-503): boss emotes are type 41 (rule 2), yells 14.
DELETE FROM `creature_text` WHERE `CreatureID` = 1696 AND `GroupID` BETWEEN 1 AND 6;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(1696, 1, 0, '%s turns on $n and raises both axes!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Targorr the Dread - Executioner''s Chop (TG1)'),
(1696, 2, 0, 'Your turn, guardsman!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Targorr the Dread - Execution on a guard (TG3)'),
(1696, 3, 0, '%s braces behind his guard. Break it!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Targorr the Dread - Headsman''s Guard (TG2)'),
(1696, 4, 0, 'The Executioner is back at work!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Targorr the Dread - Aggro'),
(1696, 5, 0, 'Next!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Targorr the Dread - a completed Execution (TG3)'),
(1696, 6, 0, '%s drags $n to the block!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Targorr the Dread - Execution on a player (TG3, heroic)');

-- The Captured Stockade Guard's lines in Targorr's room (SP lines 7 and 8), in D1's own groups of the shared hostage
-- entry 301520 (10 and 11), so the other bosses' guard lines never share a group with them.
DELETE FROM `creature_text` WHERE `CreatureID` = 301520 AND `GroupID` IN (10, 11);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(301520, 10, 0, 'The chains are off! For Stormwind!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Captured Stockade Guard - Targorr''s Frenzy frees the guards (TG5)'),
(301520, 11, 0, 'Light bless you, stranger.', 12, 0, 100, 0, 0, 0, 0, 0,
    'Captured Stockade Guard - saved from Targorr''s Execution (TG3)');
