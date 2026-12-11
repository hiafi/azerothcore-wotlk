-- Razorfen Kraul build D7: the Blind Hunter (4425), the 30% rare
-- (.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D7 digest; build spec
-- docs/dungeons/razorfen-kraul-rework.md "Blind Hunter (rare)", S:919-972). His template binding, spells and the
-- immunity set are apps/dbc-tools rows (source/npcs/razorfen_kraul/blind_hunter.py); the S0 rev drops his stock SmartAI
-- (rows 0-1: the despawn at AI init, replaced by the instance's saved 30% roll, and Shock, a C++ copy now); the fight
-- is modules/mod-dungeon-bosses src/RazorfenKraul/boss_blind_hunter_rework.cpp. His spawn stays where the stock core
-- has it (s7 #22 A: guid 87485 at 2200.76 1978.19 56.7228), so this rev moves and hides nothing. Live rows read with
-- SELECT on 2026-12-10: he has no stock creature_text (13 columns).

-- His one text (BlindHunterLogic.h HunterTexts, 0-based; a boss emote, type 41), said as the Screech bar starts.
DELETE FROM `creature_text` WHERE `CreatureID` = 4425 AND `GroupID` = 0;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(4425, 0, 0, '%s screeches and listens...', 41, 0, 100, 0, 0, 0, 0, 0, 'Blind Hunter - Screech');
