-- Razorfen Downs build D2: Tuten'kash (7355) and the web's Tomb Fiends (7349) and Tomb Reavers (7351).
-- (.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.5 D2; the C++ is mod-dungeon-bosses
-- src/RazorfenDowns/boss_tutenkash_rework.cpp; the spells, the bindings and the strand anchor 301976 are dbc-tools rows
-- in apps/dbc-tools/source/npcs/razorfen_downs/tutenkash.py.)
--
-- 1. His three boss emotes (rule 99; rendered by _common.creature_text_sql, lib/test_razorfen_downs_tutenkash.py checks
--    it): group 0 the gong's ring, group 1 the Pounce, group 2 the Web Spray naming the marked player.
-- 2. The stock proc auras the script replaces: Virulent Poison's proc 12254 on 7355 (the scripted copy 221712 lands on
--    15% of his melee hits) and Poison Proc 3616 on 7349 (the Fiends' bites carry 221712). Thrash 8876 on 7355 and the
--    Reavers' 3616 stay.

DELETE FROM `creature_text` WHERE `CreatureID` = 7355 AND `GroupID` IN (0, 1, 2);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(7355, 0, 0, '%s stirs in the web. The tomb answers.', 41, 0, 100, 0, 0, 0, 0, 0, 'Tuten''kash (RFD build D2)'),
(7355, 1, 0, '%s feels the web tremble.', 41, 0, 100, 0, 0, 0, 0, 0, 'Tuten''kash (RFD build D2)'),
(7355, 2, 0, '%s rears back to spray $n with webbing!', 41, 0, 100, 0, 0, 0, 0, 0, 'Tuten''kash (RFD build D2)');

UPDATE `creature_template_addon` SET `auras` = '8876' WHERE `entry` = 7355;
UPDATE `creature_template_addon` SET `auras` = '' WHERE `entry` = 7349;
