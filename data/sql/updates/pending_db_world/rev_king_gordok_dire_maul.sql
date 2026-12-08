-- Dire Maul build WP-D15: King Gordok (11501) with Cho'Rush the Observer (14324), North
-- (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D15 digest, s3.7, s3.8; build spec
-- docs/dungeons/dire-maul-3-north.md "King Gordok"). Their template bindings, health, the totem and stalkers
-- 301730-301732 and the spells are apps/dbc-tools rows (source/npcs/dire_maul/king_gordok.py); the fight is
-- modules/mod-dungeon-bosses src/DireMaul/boss_king_gordok_rework.cpp. Live rows read with SELECT on 2026-12-07.

-- The King's stock SmartAI goes (the script replaces it, rule 9): row 0 Berserker Charge 22886, 1 Mortal Strike 15708
-- (the script casts it), 2 Sunder Armor 15572, 3 War Stomp 16727, 4 the aggro say (the script says group 0), 5-7 at
-- his death: data 1 to Cho'Rush (the script's King-dead state), instance data 3 = 3 (the instance raises the North
-- word at his DONE) and Mizzle the Crafty 14353 (the script summons him), 8 Call For Help (rule 29: never).
DELETE FROM `smart_scripts` WHERE `entryorguid` = 11501 AND `source_type` = 0 AND `id` BETWEEN 0 AND 8;

-- Cho'Rush's stock SmartAI goes: rows 0-1 the random form at reset (action lists 1432400-1432402: equipment 1-3 and
-- the event phase; the script picks the form), 2-13 his mage, priest and shaman casts, 14 Call For Help, 15-18 the
-- King-dead say, faction 35 and evade, 19 faction 35 every 5 s once the King is dead, 20 sitting at home (the script
-- keeps 15-20 as its King-dead state), 21 instance data 4 at his death (retired; he is never killed now). The two
-- conditions on rows 19-20 go with them.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 14324 AND `source_type` = 0 AND `id` BETWEEN 0 AND 21;
DELETE FROM `smart_scripts` WHERE `entryorguid` BETWEEN 1432400 AND 1432402 AND `source_type` = 9
    AND `id` BETWEEN 0 AND 1;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceEntry` = 14324 AND `SourceGroup` IN (20, 21);

-- The King's lines (GordokLogic.h KingTexts, 0-based): group 0 is his stock aggro say, kept. Yells type 14, the tag
-- team a boss emote (type 41). Group 7 is HM16's sudden death yell: the line is unruled (designer question), D15H says
-- it.
DELETE FROM `creature_text` WHERE `CreatureID` = 11501 AND `GroupID` BETWEEN 1 AND 7;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(11501, 1, 0, 'Cho''Rush! Da thunder!', 14, 0, 100, 0, 0, 0, 0, 0, 'King Gordok - KG8 Thunder Stomp'),
(11501, 2, 0, 'Light da way!', 14, 0, 100, 0, 0, 0, 0, 0, 'King Gordok - KG9 Burning Path'),
(11501, 3, 0, 'I pick ALL of dem!', 14, 0, 100, 0, 0, 0, 0, 0, 'King Gordok - KG10 No One Spared'),
(11501, 4, 0, 'Get up! Kings not fight alone!', 14, 0, 100, 0, 0, 0, 0, 0, 'King Gordok - KG13 Cho''Rush knocked out'),
(11501, 5, 0, 'I learn dat one from you!', 14, 0, 100, 0, 0, 0, 0, 0, 'King Gordok - HM gaining a move'),
(11501, 6, 0, '%s and Cho''Rush team up!', 41, 0, 100, 0, 0, 0, 0, 0, 'King Gordok - KG8-KG10 the tag team'),
(11501, 7, 0, 'Da king not lose! Da king get ANGRY!', 14, 0, 100, 0, 0, 0, 0, 0,
    'King Gordok - HM16 sudden death (placeholder line, unruled)');

-- Cho'Rush's lines (GordokLogic.h ChoRushTexts, 0-based): group 0 is his stock King-dead yell, kept. Yells type 14.
-- Groups 5-10 are the hard mode's (D15H says 6-10).
DELETE FROM `creature_text` WHERE `CreatureID` = 14324 AND `GroupID` BETWEEN 1 AND 10;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14324, 1, 0, 'Yes, my king!', 14, 0, 100, 0, 0, 0, 0, 0, 'Cho''Rush the Observer - KG8 Thunder Stomp'),
(14324, 2, 0, 'Fire! Fire everywhere, my king!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Cho''Rush the Observer - KG9 Burning Path'),
(14324, 3, 0, 'Dat one, my king! And dat one!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Cho''Rush the Observer - KG10 No One Spared'),
(14324, 4, 0, 'Long live da king!', 14, 0, 100, 0, 0, 0, 0, 0, 'Cho''Rush the Observer - KG12 a tag team hits'),
(14324, 5, 0, 'Da court is watching! No help from Cho''Rush. Fight fair, my king!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Cho''Rush the Observer - hard mode pull'),
(14324, 6, 0, 'Round one! Da Door and da Chase!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Cho''Rush the Observer - Da Court round 1'),
(14324, 7, 0, 'Round two! Da Traps and da Drinks!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Cho''Rush the Observer - Da Court round 2'),
(14324, 8, 0, 'Round three! Da Orders!', 14, 0, 100, 0, 0, 0, 0, 0, 'Cho''Rush the Observer - Da Court round 3'),
(14324, 9, 0, 'Last round! Da Whole Court!', 14, 0, 100, 0, 0, 0, 0, 0, 'Cho''Rush the Observer - Da Court last round'),
(14324, 10, 0, 'Out of da circle! Dat is cheating!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Cho''Rush the Observer - HM1 out of bounds');
