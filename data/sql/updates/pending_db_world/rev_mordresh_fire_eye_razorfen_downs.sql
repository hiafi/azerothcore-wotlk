-- Razorfen Downs build D3: Mordresh Fire Eye (7357)
-- (.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.5 D3 digest; build spec
-- docs/dungeons/razorfen-downs-rework.md S:464-600). His template columns, the flock's templates (301979-301981) and
-- spells 221760-221770 are apps/dbc-tools rows (source/npcs/razorfen_downs/mordresh_fire_eye.py); the fight is
-- modules/mod-dungeon-bosses src/RazorfenDowns/boss_mordresh_fire_eye_rework.cpp. Live rows read with SELECT on
-- 2026-12-12: creature_text 7357 holds groups 0-3 (the three sermon says, sounds 5819-5821, and the aggro yell, sound
-- 5822), which the script keeps; no rows for 301980. The 22 stock Splinterbone Skeletons around the mound (guids
-- 87172-87195) are hidden by the S0 rev (rev_skeleton_razorfen_downs.sql): the script summons the flock in their
-- place, so this rev touches no template, spawn, path or SmartAI.

-- His death line (MordreshLogic.h YELL_MO_DEATH, group 4; text approval, N20).
DELETE FROM `creature_text` WHERE `CreatureID` = 7357 AND `GroupID` = 4;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(7357, 4, 0, 'The Scourge... will rise... again...', 14, 0, 100, 0, 0, 0, 0, 0,
    'Mordresh Fire Eye (Razorfen Downs build D3)');

-- The Flaming Skeleton's emote as a batch catches fire (MordreshLogic.h EMOTE_FS_LIT, group 0; the first of a batch).
DELETE FROM `creature_text` WHERE `CreatureID` = 301980 AND `GroupID` = 0;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(301980, 0, 0, '%s catches fire!', 16, 0, 100, 0, 0, 0, 0, 0,
    'Flaming Skeleton (Razorfen Downs build D3)');
