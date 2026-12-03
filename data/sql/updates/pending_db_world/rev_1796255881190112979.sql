-- T1 world bosses build WP-W2: Lord Kazzak (12397), the rows dbc-tools cannot declare
-- (.agents/plans/world-bosses-t1-build/world-bosses-t1-build.HANDOFF.md s3.7.2, s3.5 rules 2, 8, 20 and 30, s7 #26 A;
-- build spec docs/dungeons/world-bosses-t1-rework.md "## Lord Kazzak", Lines). His template (boss_lord_kazzak_rework,
-- AIName '', immunity 1975), his units 301315-301318 and the spells 215290-215319 are apps/dbc-tools
-- source/npcs/world_bosses_t1/lord_kazzak.py; his ScriptName and the 3 day respawn are the WS0 rev's.

-- His SmartAI (RB-6): 17 rows (stock 30354, 31779, 36706, 21066, 21056, 21063, 32964 and his lines; FACTS-STOCK
-- 4.2). The C++ script says the lines and casts the reworked copies; Cleave 31779 stays a cast of his. AIName '' turns
-- the rows off; the rows go so nothing reads them again.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 12397;
UPDATE `creature_template` SET `AIName` = '' WHERE `entry` = 12397 AND `AIName` = 'SmartAI';

-- Section 7 #26 A: the stock set -346 plus GRIP (a Death Grip no longer drags him against the leash), a new positive
-- id; the negative set stays as it is (sql-guidelines). lord_kazzak.py points him at it.
DELETE FROM `creature_immunities` WHERE `ID` = 1975;
INSERT INTO `creature_immunities` (`ID`, `SchoolMask`, `DispelTypeMask`, `MechanicsMask`, `Effects`, `Auras`,
    `ImmuneAoE`, `ImmuneChain`, `Comment`) VALUES
(1975, 0, 0, 1301708534, '', '', 0, 0,
    'Lord Kazzak (T1 world bosses W2): -346 + GRIP, mech=0x26CB3F7B');

-- His new lines, groups 8-13 (the stock groups 0-7 stay as they are, s3.5 rule 30). Raid boss emotes are type 41 with
-- TextRange 2 (the zone: a type 41 emote otherwise reaches only 40 yd, s7 #27 A). The moved stock lines keep their
-- BroadcastTextId and sound.
DELETE FROM `creature_text` WHERE `CreatureID` = 12397 AND `GroupID` BETWEEN 8 AND 13;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12397, 8, 0, '%s tears the souls from the living!', 41, 0, 100, 0, 0, 0, 0, 2,
    'Lord Kazzak - Soul Harvest (KZ11)'),
(12397, 9, 0, '%s brands the unworthy!', 41, 0, 100, 0, 0, 0, 0, 2,
    'Lord Kazzak - Mark of Kazzak and Brand of the Legion (KZ5, KZ6)'),
(12397, 10, 0, 'Your time is spent.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Lord Kazzak - the Doom Clock at zero (KZ1)'),
(12397, 11, 0, 'Kirel narak!', 14, 0, 100, 0, 0, 11337, 20081, 0,
    'Lord Kazzak - a soul reaches him (KZ2; stock group 2 line moved)'),
(12397, 12, 0, 'All life must be eradicated!', 14, 0, 100, 0, 0, 11335, 20079, 0,
    'Lord Kazzak - Frenzy, the fel rifts (KZ8, KZ9; stock group 4 line moved)'),
(12397, 13, 0, 'Contemptible wretch!', 14, 0, 100, 0, 0, 11338, 20082, 0,
    'Lord Kazzak - player kill (stock group 2 line)');
