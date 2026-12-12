-- Blackfathom Deeps build D8: Aku'mai's texts (creature_text 4829; boss emotes, type 41, rule 99), rendered from
-- apps/dbc-tools source/npcs/blackfathom_deeps/akumai.py TEXTS by _common.creature_text_sql and wrapped to 120
-- columns (the DT test lib/test_blackfathom_deeps_akumai.py checks this file against it, whitespace aside). The live
-- table had no 4829 rows (SELECT 2026-12-11). Groups: 0 each Corrosive Blast mark, 1 a heroic pool goes dark, 2 and 3
-- the hard mode's (D8H calls them through AkumaiFight::Say). Her spawn (guid 27433) and the cavern's Snapjaws stay.
DELETE FROM `creature_text` WHERE `CreatureID` = 4829 AND `GroupID` IN (0, 1, 2, 3);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(4829, 0, 0, '%s rears back and takes aim at $n!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Aku''mai (Blackfathom Deeps build D8)'),
(4829, 1, 0, '%s fouls a Cleansing Pool. It goes dark.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Aku''mai (Blackfathom Deeps build D8)'),
(4829, 2, 0, '%s is wreathed in shadow. The rite is finished.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Aku''mai (Blackfathom Deeps build D8)'),
(4829, 3, 0, '%s draws the darkness around her! The pools stir.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Aku''mai (Blackfathom Deeps build D8)');
