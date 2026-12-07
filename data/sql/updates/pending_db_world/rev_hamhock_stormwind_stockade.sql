-- Stormwind Stockade build WP-D5: Hamhock's texts (.agents/plans/stormwind-stockade-build/
-- stormwind-stockade-build.HANDOFF.md s3.5 D5 digest, rule 33; build spec docs/dungeons/stormwind-stockade-rework.md
-- "Hamhock", Text table). His script is modules/mod-dungeon-bosses src/Stockade/boss_hamhock_rework.cpp (groups in
-- HamhockLogic.h); his binding, spells 216810-216826 and the Dead Inmate prop 301525 are apps/dbc-tools rows
-- (source/npcs/stormwind_stockade/hamhock.py). His stock SmartAI is dropped by the S0 rev.
-- Hamhock 1717: group 0 is the stock line "I'll crush you!" (kept: the aggro and HH4); groups 1-5 are new (SP lines
-- 1-5; emotes type 41, yells 14, Language 0: Horde players reach him through the Finder).
DELETE FROM `creature_text` WHERE `CreatureID` = 1717 AND `GroupID` BETWEEN 1 AND 5;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(1717, 1, 0, '%s grabs a guard off the pile and throws him!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Hamhock - HH1 Guard Toss (the scoop)'),
(1717, 2, 0, '%s calls lightning down on $n!', 41, 0, 100, 0, 0, 0, 0, 0, 'Hamhock - HH3 Chain Lightning'),
(1717, 3, 0, '%s roars with bloodlust!', 41, 0, 100, 0, 0, 0, 0, 0, 'Hamhock - HH5 Bloodlust'),
(1717, 4, 0, 'Hah! Little man go splat!', 14, 0, 100, 0, 0, 0, 0, 0, 'Hamhock - a dropped guard'),
(1717, 5, 0, 'Me throw ALL of them!', 14, 0, 100, 0, 0, 0, 0, 0, 'Hamhock - heroic, the third volley');
-- The Captured Stockade Guard 301520 is shared by the four trios: each boss owns its band of groups (the orchestrator's
-- ruling 2026-12-06: Targorr 10-19, Dextren 20-29, Kam 30-39, Hamhock 40-49), so this rev touches 40-49 only. SP's
-- guard lines 6 and 7 are groups 40 and 41.
DELETE FROM `creature_text` WHERE `CreatureID` = 301520 AND `GroupID` BETWEEN 40 AND 49;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(301520, 40, 0, 'Catch me! Somebody catch me!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Captured Stockade Guard - Hamhock HH1, thrown (in the air)'),
(301520, 41, 0, 'Never again. Never.', 12, 0, 100, 0, 0, 0, 0, 0,
    'Captured Stockade Guard - Hamhock HH1, caught');
