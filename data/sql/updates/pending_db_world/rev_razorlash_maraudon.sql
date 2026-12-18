-- Maraudon build D2: Razorlash (12258). (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D2, s10 #16 A;
-- the C++ is mod-dungeon-bosses src/Maraudon/boss_razorlash_rework.cpp; the spells, the binding and the Hedgeroot,
-- hedge body and Lash stalker 302038-302040 are dbc-tools rows in apps/dbc-tools/source/npcs/maraudon/razorlash.py.)
--
-- 1. His two boss emotes (rule 99; rendered by _common.creature_text_sql, lib/test_mara_razorlash.py checks it): group
--    0 the Reap, group 1 the heroic first hedge growth. He had no text (SELECT 2026-12-17).
-- 2. His stock SmartAI row 0 (in combat: Cleave 40504): the script casts the copy 222379 (rule 135; the binding sets
--    AIName ''). No action list, no condition (SELECT 2026-12-17).
-- 3. His template spells 12787, 40504 and 15976 (creature_template_spell slots 0-2): the script casts none of them.
-- 4. His addon aura Puncture 21911 (s10 #16 A): stripped; the rest of the addon row stays.

DELETE FROM `creature_text` WHERE `CreatureID` = 12258 AND `GroupID` IN (0, 1);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12258, 0, 0, '%s rears back, every lash spread wide!', 41, 0, 100, 0, 0, 0, 0, 0, 'Razorlash (Maraudon build D2)'),
(12258, 1, 0, '%s''s hedges are growing.', 41, 0, 100, 0, 0, 0, 0, 0, 'Razorlash (Maraudon build D2)');

DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 12258 AND `id` = 0;

DELETE FROM `creature_template_spell` WHERE `CreatureID` = 12258 AND `Index` IN (0, 1, 2);

UPDATE `creature_template_addon` SET `auras` = '' WHERE `entry` = 12258;
