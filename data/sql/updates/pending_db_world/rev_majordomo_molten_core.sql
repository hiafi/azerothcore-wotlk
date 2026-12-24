-- Molten Core build D9: Majordomo Executus (12018): his new emotes, the stock household's rows and the Hot Coal's burn
-- (docs/dungeons/molten-core-majordomo-rework.md). The bindings, creatures 302340 and 302341 and spells 225560-225601
-- are apps/dbc-tools rows (source/npcs/molten_core/majordomo.py). Live rows read with SELECT on 2026-12-23: his
-- creature_text groups are 0 to 11 (all kept); summon group 1 holds the eight stock guards; 11663 and 11664 have no
-- spawn of their own; the one Hot Coal is gameobject 247 (178164).

-- His lines. lib/test_mcore_majordomo.py renders the same text.
DELETE FROM `creature_text` WHERE `CreatureID` = 12018 AND `GroupID` IN (12, 13, 14);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12018, 12, 0, '%s begins to trade the wing shields!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D9: Majordomo Executus'),
(12018, 13, 0, '%s begins to hurl a mortal into the coals!',
    41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D9: Majordomo Executus'),
(12018, 14, 0, '%s begins to pass a fallen guard''s duty to the living!',
    41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D9: Majordomo Executus');

-- The guards are scripted (npc_mcore_majordomo_guard), and his script summons them: two of each of the four kinds.
DELETE FROM `smart_scripts` WHERE `entryorguid` IN (11663, 11664) AND `source_type` = 0;
DELETE FROM `creature_summon_groups` WHERE `summonerId` = 12018 AND `summonerType` = 0 AND `groupId` = 1;

-- The Hot Coal keeps its look; its trap (20533, a flat amount) casts nothing: the fight's script burns by percent.
UPDATE `gameobject_template` SET `Data3` = 0 WHERE `entry` = 178164;
