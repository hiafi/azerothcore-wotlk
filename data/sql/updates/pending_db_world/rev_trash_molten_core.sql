-- Molten Core build WP T0: the trash cut (HANDOFF 3.13, rulings #7, #8 and the build default n). 108 stock pulls of 207
-- creatures become the 33 pulls of the design: 105 trash spawns go, 102 stay, and twelve of those stand somewhere new.
-- Bosses, their adds and everything a quest, the instance script, a pool, an event or a script points to are not
-- touched: no row outside the ones deleted here names a removed guid (checked live 2026-12-23). Every spawn is on
-- normal (spawnMask 1) as it stands: the raid heroic bit is the H work package's, and it covers all 102 kept rows,
-- the moved ones included.
-- The pack table (pull to guid) is src/MoltenCore/TrashPacks.cpp, pinned to this file by lib/test_mcore_trash_packs.py.

-- The cut: the rows that hang on a removed spawn first, then the spawns (by entry and guid).
DELETE FROM `creature_formations` WHERE `memberGUID` IN (
    56549, 56555, 56556, 56557, 56558, 56559, 56560, 56561, 56562, 56563, 56564, 56565, 56566, 56567, 56568, 56569,
    56570, 56571, 56572, 56573, 56574, 56575, 56576, 56577, 56578, 56579, 56580, 56581, 56582, 56583, 56629, 56630,
    56631, 56632, 56633, 56634, 56635, 56636, 56637, 56638, 56639, 56640, 56641, 56642, 56643, 56700, 56701, 56706,
    56707, 56710, 56711, 56714, 56715, 56718, 56719, 56747);
DELETE FROM `linked_respawn` WHERE `linkType` = 0 AND `guid` IN (
    56549, 56555, 56556, 56557, 56558, 56559, 56560, 56562, 56563, 56564, 56565, 56566, 56567, 56568, 56569, 56570,
    56571, 56572, 56573, 56574, 56575, 56576, 56577, 56578, 56579, 56580, 56581, 56582, 56583, 56629, 56630, 56631,
    56632, 56633, 56634, 56635, 56636, 56637, 56638, 56639, 56640, 56641, 56642, 56643, 56658, 56659, 56661, 56665,
    56667, 56668, 56671, 56673, 56700, 56701, 56706, 56707, 56710, 56711, 56714, 56715, 56718, 56719, 56721, 56727,
    56729, 56730, 56731, 56732, 56734, 56740, 56741, 56745, 56746, 56749, 56775, 56776, 56780, 56781, 56782, 56783,
    56785, 56786, 56788, 56791, 56800, 91261, 91262, 91264, 91268, 91269, 91270, 91271, 91273, 91275, 91276, 91278,
    91279, 91280, 91281, 91283, 91284, 91293);
DELETE FROM `creature_addon` WHERE `guid` IN (
    56658, 56659, 56661, 56665, 56667, 56668, 56671, 56673, 56727, 56734, 56740, 56741, 56745, 56746, 56780, 56786,
    56788, 56791, 56800, 91273, 91276, 91281, 91283);
DELETE FROM `creature` WHERE `id` = 11658 AND `guid` IN (
    56706, 56707, 56710, 56714, 56715, 56718, 56747);
DELETE FROM `creature` WHERE `id` = 11659 AND `guid` IN (
    56700, 56701, 56711, 56719);
DELETE FROM `creature` WHERE `id` = 11665 AND `guid` IN (
    56727, 56734, 56780, 56786, 56788, 56791, 56800, 91273, 91276, 91281, 91283);
DELETE FROM `creature` WHERE `id` = 11666 AND `guid` IN (
    56729, 56781, 91261, 91268);
DELETE FROM `creature` WHERE `id` = 11667 AND `guid` IN (
    56731, 56775, 56783, 91270, 91279);
DELETE FROM `creature` WHERE `id` = 11668 AND `guid` IN (
    56721, 56749, 56785, 56801, 91275, 91280, 91284, 91293);
DELETE FROM `creature` WHERE `id` = 11669 AND `guid` IN (
    56549, 56555, 56556, 56557, 56558, 56559, 56560, 56561, 56562, 56563, 56564, 56565, 56566, 56567, 56568, 56569,
    56570, 56571, 56572, 56573, 56574, 56575, 56576, 56577, 56578, 56579, 56580, 56581, 56582, 56583);
DELETE FROM `creature` WHERE `id` = 11671 AND `guid` IN (
    56629, 56630, 56631, 56632, 56633, 56634, 56635, 56636, 56637, 56638, 56639, 56640, 56641, 56642, 56643);
DELETE FROM `creature` WHERE `id` = 11673 AND `guid` IN (
    56667, 56668, 56671, 56673, 56745, 56746);
DELETE FROM `creature` WHERE `id` = 12076 AND `guid` IN (
    56730, 56732, 56776, 91262, 91264, 91269, 91271);
DELETE FROM `creature` WHERE `id` = 12100 AND `guid` IN (
    56782, 91278);
DELETE FROM `creature` WHERE `id` = 12101 AND `guid` IN (
    56658, 56659, 56661, 56665, 56740, 56741);

-- Patrols no creature walks any more: the removed spawns' own, and the six kept ones that lost theirs below (a moved
-- creature stands with its new pack, a joined patrol walks the leader's path; ruling #8 A). The waypoint paths are
-- guid x 10 and are referenced by nothing else.
DELETE FROM `waypoint_data` WHERE `id` IN (
    566580, 566590, 566610, 566620, 566640, 566650, 566670, 566680, 566700, 566710, 566730, 566740, 566750, 566760,
    567400, 567410, 567450, 567460);

-- Eight creatures move into the pack they fight with (HANDOFF 3.13; #7: Firelord 91256 to the swarm; default n: the
-- Annihilator 56796 to its Firelord; #8 A: 56675, 56662, 56748, 91282 and 91263, and 56670 below). Each stands 4.5 to
-- 8.5 yd from its pack on dry floor, with the pack's facing. The three that patrolled (56662, 56670, 56675) lose the
-- patrol and stand still.
UPDATE `creature` SET `position_x` = 901.22, `position_y` = -631.05, `position_z` = -199.97,
    `orientation` = 4.0833, `MovementType` = 0, `wander_distance` = 0
WHERE `id` = 12101 AND `guid` = 56662;
UPDATE `creature` SET `position_x` = 650.85, `position_y` = -857.3, `position_z` = -208.26,
    `orientation` = 6.00393, `MovementType` = 0, `wander_distance` = 0
WHERE `id` = 11673 AND `guid` = 56670;
UPDATE `creature` SET `position_x` = 1112.75, `position_y` = -991.33, `position_z` = -185.59,
    `orientation` = 0.601598, `MovementType` = 0, `wander_distance` = 0
WHERE `id` = 11673 AND `guid` = 56675;
UPDATE `creature` SET `position_x` = 876.46, `position_y` = -545.84, `position_z` = -203.08,
    `orientation` = 5.67232
WHERE `id` = 11659 AND `guid` = 56748;
UPDATE `creature` SET `position_x` = 1140.03, `position_y` = -587.83, `position_z` = -114.35,
    `orientation` = 0.156878
WHERE `id` = 11665 AND `guid` = 56796;
UPDATE `creature` SET `position_x` = 966.59, `position_y` = -893.91, `position_z` = -173.79,
    `orientation` = 2.30473
WHERE `id` = 11668 AND `guid` = 91256;
UPDATE `creature` SET `position_x` = 679.89, `position_y` = -805.79, `position_z` = -208.93,
    `orientation` = 5.0091
WHERE `id` = 11667 AND `guid` = 91263;
UPDATE `creature` SET `position_x` = 863.06, `position_y` = -583.75, `position_z` = -203.69,
    `orientation` = 5.53269
WHERE `id` = 11665 AND `guid` = 91282;

-- Joined patrols walk one path, the second creature 8 yd behind the first (#8 A): 56669 leads 56674 (paths 566690 +
-- 566740; 566690 reaches 18 yd of Gehennas), 56657 leads 56664 (566570 + 566640), 56744 leads 56676 (567440 + 566760;
-- 567440 reaches 18 yd of Golemagg). The moved Annihilator 56778 joins the hound 56672's patrol 566720 the same way.
-- The follower spawns on the spot 8 yd behind the leader's first step, standing still until the leader moves.
UPDATE `creature` SET `position_x` = 750.32, `position_y` = -717.63, `position_z` = -211.54,
    `orientation` = 4.4851, `MovementType` = 0, `wander_distance` = 0
WHERE `id` = 12101 AND `guid` = 56664;
UPDATE `creature` SET `position_x` = 811.9, `position_y` = -634.95, `position_z` = -202.73,
    `orientation` = 0.4494, `MovementType` = 0, `wander_distance` = 0
WHERE `id` = 11673 AND `guid` = 56674;
UPDATE `creature` SET `position_x` = 868.72, `position_y` = -1030.4, `position_z` = -192.45,
    `orientation` = 2.465, `MovementType` = 0, `wander_distance` = 0
WHERE `id` = 11673 AND `guid` = 56676;
UPDATE `creature` SET `position_x` = 709.5, `position_y` = -486.52, `position_z` = -212.8,
    `orientation` = 4.6189, `MovementType` = 0, `wander_distance` = 0
WHERE `id` = 11665 AND `guid` = 56778;
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` IN (56662, 56670, 56674, 56664, 56675, 56676);

-- Pull 25: the Surger 56666 is linked to the Annihilators 56735 and 56789, who stand still, and its stock patrol led
-- up to 190 yd from them, past pulls 21 and 26. It keeps the stretch beside them, on stock points only, and walks the
-- same way back: 31 yd from either of them at most.
DELETE FROM `waypoint_data` WHERE `id` = 566660;
INSERT INTO `waypoint_data` (`id`, `point`, `position_x`, `position_y`, `position_z`, `orientation`, `velocity`,
    `delay`, `smoothTransition`, `move_type`, `action`, `action_chance`, `wpguid`) VALUES
(566660, 1, 679.195, -847.384, -208.248, NULL, 0, 0, 0, 1, 0, 100, 0),
(566660, 2, 676.705, -829.851, -208.835, NULL, 0, 0, 0, 1, 0, 100, 0),
(566660, 3, 679.195, -847.384, -208.248, NULL, 0, 0, 0, 1, 0, 100, 0),
(566660, 4, 696.548, -855.461, -206.095, NULL, 0, 0, 0, 1, 0, 100, 0),
(566660, 5, 697.054, -866.182, -204.085, NULL, 0, 0, 0, 1, 0, 100, 0),
(566660, 6, 696.548, -855.461, -206.095, NULL, 0, 0, 0, 1, 0, 100, 0);

-- Formations. The stock rows of kept creatures stay (the imp swarms, hound packs, Giant and Destroyer pairs: assist
-- rows with no follow offsets, flag 3). Four moved creatures join their pack's row; the four followers walk behind
-- their leader (flags: 0x200 follow, 0x4 evade together, 0x3 assist; the leader's own row carries the same assist
-- and evade bits). The row of the Giant 56747, cut, goes with the delete above.
DELETE FROM `creature_formations` WHERE `memberGUID` IN (91256, 56675, 91282, 91285);
DELETE FROM `creature_formations` WHERE `leaderGUID` IN (56669, 56657, 56744, 56672);
INSERT INTO `creature_formations` (`leaderGUID`, `memberGUID`, `dist`, `angle`, `groupAI`, `point_1`, `point_2`) VALUES
(56604, 91256, 0, 0, 3, 0, 0),
(56648, 56675, 0, 0, 3, 0, 0),
(56708, 91282, 0, 0, 3, 0, 0),
(56748, 91285, 0, 0, 3, 0, 0),
(56669, 56669, 0, 0, 7, 0, 0),
(56669, 56674, 8, 180, 519, 0, 0),
(56657, 56657, 0, 0, 7, 0, 0),
(56657, 56664, 8, 180, 519, 0, 0),
(56744, 56744, 0, 0, 7, 0, 0),
(56744, 56676, 8, 180, 519, 0, 0),
(56672, 56672, 0, 0, 7, 0, 0),
(56672, 56778, 8, 180, 519, 0, 0);

-- Respawn links: a moved creature answers to the boss its pack answers to, so the pack lives and dies as one.
DELETE FROM `linked_respawn` WHERE `linkType` = 0 AND `guid` IN (56662, 56670, 56748, 56778, 91256);
INSERT INTO `linked_respawn` (`guid`, `linkedGuid`, `linkType`) VALUES
(56662, 56737, 0),
(56670, 56655, 0),
(56748, 56737, 0),
(56778, 56683, 0),
(91256, 56605, 0);
