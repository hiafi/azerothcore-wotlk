-- Razorfen Downs build D5: Ragglesnout (7354), the rare
-- (.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.5 D5 digest, s7 #23 A; build spec
-- docs/dungeons/razorfen-downs-rework.md "Ragglesnout (rare)", ruling 21). His template columns and spells
-- 221880-221886 are apps/dbc-tools rows (source/npcs/razorfen_downs/ragglesnout.py); the fight is modules/
-- mod-dungeon-bosses src/RazorfenDowns/boss_ragglesnout_rework.cpp. Live rows read with SELECT on 2026-12-12: no
-- creature_text for 7354 (or 301988); his spawn guid 247108 has spawnMask 1 (H adds the heroic copy through its roles).
-- His SmartAI rows and the 7-pack's hiding (guids 87196-87200, 87207, 87208, s7 #23 A) are the S0 rev's
-- (rev_skeleton_razorfen_downs.sql), so this rev touches no template, spawn, path or SmartAI.

-- His one text (RagglesnoutLogic.h RagglesnoutTexts, 0-based): the boss emote as Dominate Mind marks a player.
DELETE FROM `creature_text` WHERE `CreatureID` = 7354 AND `GroupID` = 0;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(7354, 0, 0, '%s reaches into $N''s mind!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ragglesnout (Razorfen Downs build D5)');
