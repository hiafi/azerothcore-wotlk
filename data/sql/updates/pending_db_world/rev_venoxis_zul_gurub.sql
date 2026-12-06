-- Zul'Gurub build WP-D2: High Priest Venoxis (14507), the rows dbc-tools cannot declare
-- (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.2, Df-30, s3.5 rules 2 and 35; build spec
-- docs/dungeons/zul-gurub-rework.md "## High Priest Venoxis", Lines). His template (boss_venoxis_rework, AIName ''),
-- the cobra, serpent and stalker templates 301410-301412 and the spells 215500-215519 are apps/dbc-tools
-- source/npcs/zul_gurub/venoxis.py.

-- Df-30: the four stock Razzashi Cobras beside him go (the script summons 1 per 5 players at the pull). Their
-- links to him (linked_respawn) and his formation rows (creature_formations, leader 49194) go with them; they have
-- no addon, pool or game event rows (SELECT 2026-12-03).
DELETE FROM `creature_formations` WHERE `leaderGUID` = 49194 AND `memberGUID` IN (52323, 52324, 52325, 52326);
DELETE FROM `linked_respawn` WHERE `guid` IN (52323, 52324, 52325, 52326);
DELETE FROM `creature_addon` WHERE `guid` IN (52323, 52324, 52325, 52326);
DELETE FROM `creature` WHERE `id` = 11373 AND `guid` IN (52323, 52324, 52325, 52326);

-- His lines (SPEC "Lines"): yells (type 14) and raid boss emotes (type 41) reaching the whole instance (TextRange 3,
-- Df-27). The stock groups 1 and 2 stay at Probability 0 (rule 35); groups 6 and 7 reuse their broadcast texts
-- (10026 with sound 8421, 10460).
DELETE FROM `creature_text` WHERE `CreatureID` = 14507 AND `GroupID` BETWEEN 3 AND 8;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14507, 3, 0, 'The Light will not save you. It could not save me.', 14, 0, 100, 0, 0, 0, 0, 3,
    'High Priest Venoxis - Pull'),
(14507, 4, 0, '%s gathers the Light around him!', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priest Venoxis - Holy Nova (VX3)'),
(14507, 5, 0, '%s calls down Holy Fire on $n!', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priest Venoxis - Holy Fire (VX5)'),
(14507, 6, 0, 'Let the coils of hate unfurl!', 14, 0, 100, 0, 0, 8421, 10026, 3,
    'High Priest Venoxis - Snake form (VX6, stock group 1)'),
(14507, 7, 0, 'Ssserenity...at lassst!', 14, 0, 100, 0, 0, 0, 10460, 3,
    'High Priest Venoxis - Death (stock group 2; the hard mode Molt)'),
(14507, 8, 0, '%s is lost to Hethiss!', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priest Venoxis - Hard enrage (VX14)');
