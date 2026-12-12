-- Blackfathom Deeps build WP-D5, Lorgus Jett (12902): his creature_text (rule 99, no number in any line; build spec
-- docs/dungeons/blackfathom-deeps-rework.md "Lorgus Jett" Text table). Rendered by creature_text_sql of TEXTS in
-- apps/dbc-tools/source/npcs/blackfathom_deeps/lorgus_jett.py (lib/test_blackfathom_deeps_lorgus_jett.py pins the
-- two). Group 0 aggro yell, 1 the Overload boss emote, 2 the recast yell, 3 the death yell (LorgusJettLogic.h
-- TEXT_*). 12902 had no creature_text rows (SELECT 2026-12-11); the S0 rev drops his SmartAI.
DELETE FROM `creature_text` WHERE `CreatureID` = 12902 AND `GroupID` IN (0, 1, 2, 3);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12902, 0, 0, 'The Old Gods have no use for you. The storm does.', 14, 0, 100, 0, 0, 0, 0, 0, 'Lorgus Jett'),
(12902, 1, 0, '%s''s Lightning Shield is about to burst!', 41, 0, 100, 0, 0, 0, 0, 0, 'Lorgus Jett'),
(12902, 2, 0, 'Again the storm answers!', 14, 0, 100, 0, 0, 0, 0, 0, 'Lorgus Jett'),
(12902, 3, 0, 'The Hammer... falls...', 14, 0, 100, 0, 0, 0, 0, 0, 'Lorgus Jett');
