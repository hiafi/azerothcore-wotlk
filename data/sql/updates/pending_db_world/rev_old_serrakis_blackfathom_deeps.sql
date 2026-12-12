-- Blackfathom Deeps build WP-D7, Old Serra'kis (4830): his creature_text (rule 99, no number in any line; build spec
-- docs/dungeons/blackfathom-deeps-rework.md "Old Serra'kis" Text table). Rendered by creature_text_sql of TEXTS in
-- apps/dbc-tools/source/npcs/blackfathom_deeps/old_serrakis.py (lib/test_blackfathom_deeps_old_serrakis.py pins the
-- two). Group 0 the Into the Murk boss emote, 1 the heroic Blood in the Water boss emote (OldSerrakisLogic.h TEXT_*).
-- 4830 had no creature_text rows (SELECT 2026-12-11). No spawn moves: his patrol stays (path 274020) and the
-- Threshfin 27416 is hidden by the S0 rev.
DELETE FROM `creature_text` WHERE `CreatureID` = 4830 AND `GroupID` IN (0, 1);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(4830, 0, 0, '%s slips away into the dark water!', 41, 0, 100, 0, 0, 0, 0, 0, 'Old Serra''kis'),
(4830, 1, 0, '%s tastes blood in the water!', 41, 0, 100, 0, 0, 0, 0, 0, 'Old Serra''kis');
