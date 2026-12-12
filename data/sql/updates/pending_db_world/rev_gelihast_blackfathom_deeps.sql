-- Blackfathom Deeps build WP-D4, Gelihast (6243): his creature_text (rule 99, no number in any line; build spec
-- docs/dungeons/blackfathom-deeps-rework.md "Gelihast"). Rendered by creature_text_sql of TEXTS in
-- apps/dbc-tools/source/npcs/blackfathom_deeps/gelihast.py (lib/test_blackfathom_deeps_gelihast.py pins the two).
-- Group 0 the aggro yell, 1 the Call the Tribe boss emote, 2 the March boss emote (GelihastLogic.h GelihastTexts).
-- 6243 had no creature_text rows (SELECT 2026-12-11); the S0 rev drops his SmartAI and hides his five neighbors.
DELETE FROM `creature_text` WHERE `CreatureID` = 6243 AND `GroupID` IN (0, 1, 2);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(6243, 0, 0, 'Mrrglglgl! Grrlmmgr!', 14, 0, 100, 0, 0, 0, 0, 0, 'Gelihast'),
(6243, 1, 0, '%s calls his tribe from the water!', 41, 0, 100, 0, 0, 0, 0, 0, 'Gelihast'),
(6243, 2, 0, '%s raises his spear. The murlocs are marching!', 41, 0, 100, 0, 0, 0, 0, 0, 'Gelihast');
