-- Razorfen Kraul build D1: Roogug (6168), the Kraul's alchemist
-- (.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D1 digest; build spec
-- docs/dungeons/razorfen-kraul-rework.md "Roogug"). His binding, spells 220440-220454 and the slick stalker 301880 are
-- apps/dbc-tools rows (source/npcs/razorfen_kraul/roogug.py); the S0 rev drops his stock SmartAI; the fight is
-- modules/mod-dungeon-bosses src/RazorfenKraul/boss_roogug_rework.cpp. Live rows read with SELECT on 2026-12-10: no
-- formations, pools or creature_addon rows for 87346, 87286, 87294 or 87351; 87289 has the path 872890 (left as is,
-- the hidden spawn never walks it); no stock creature_text for 6168 (13 columns).

-- Roogug moves onto the trunk (the S0 report's request to D1; spec "Room": the trunk cave at 2018.5 1508.9, rule 95:
-- z from the Geomancer's DB floor 1.8 yd away, 78.62). Stock spot: 2142.99 1581.57 80.3842, facing 3.08923.
UPDATE `creature` SET `position_x` = 2018.5, `position_y` = 1508.9, `position_z` = 78.62, `orientation` = 1.93
WHERE `id` = 6168 AND `guid` = 87346;

-- The room is his (spec "Room"): he takes the place of the patrolling Geomancer, and the Handler and the two Defenders
-- within 16 yd are hidden. Kept: the Handler 87288 (28 yd), the Warrior 87291 and the Quilguard 87284 (26 yd), and
-- his stock chamber's four (the optional dead end).
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 4520 AND `guid` = 87289;
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 4530 AND `guid` = 87286;
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 4442 AND `guid` IN (87294, 87351);

-- His texts (RoogugLogic.h RoogugTexts, 0-based): aggro, the Pour emote, the Swig yell and emote, death.
DELETE FROM `creature_text` WHERE `CreatureID` = 6168 AND `GroupID` IN (0, 1, 2, 3, 4);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(6168, 0, 0, 'Careful! You will spill it!', 14, 0, 100, 0, 0, 0, 0, 0, 'Roogug (Razorfen Kraul build D1)'),
(6168, 1, 0, '%s splashes phlogiston at $N''s feet!', 41, 0, 100, 0, 0, 0, 0, 0, 'Roogug (Razorfen Kraul build D1)'),
(6168, 2, 0, 'Fine. Roogug drinks the rest!', 14, 0, 100, 0, 0, 0, 0, 0, 'Roogug (Razorfen Kraul build D1)'),
(6168, 3, 0, '%s takes a long swig from the vial.', 41, 0, 100, 0, 0, 0, 0, 0, 'Roogug (Razorfen Kraul build D1)'),
(6168, 4, 0, 'Do not... drop... the vial.', 14, 0, 100, 0, 0, 0, 0, 0, 'Roogug (Razorfen Kraul build D1)');
