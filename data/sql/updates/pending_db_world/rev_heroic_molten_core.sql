-- Molten Core build WP H: the raid heroic's hand data (HANDOFF 3.3, 3.4 F8, 4.2 H, s7 #22 A, ORCH-NOTES F-1 QUEUE lines
-- tagged "-> H"). The map, access, encounter and heroic-template rows are dbc-tools' (source/world/dungeons/
-- molten_core.py, written by the deploy's write run); this rev holds what the declaration cannot say: the raid heroic
-- spawn bit on every kept spawn, the two immunity sets the Fire removal needs, and the Fire resistance that replaces
-- the Fire immunity. lib/test_mcore_heroic.py pins every statement against the reports that asked for it.
--
-- Order and re-runs. The file sorts after the write run's generated rev_17... files. Its place among the other
-- rev_*_molten_core.sql does not matter: none touches a column or key written here (checked: no other rev sets
-- spawnMask, CreatureImmunitiesId, creature_template_resistance or creature_immunities 1983 and 1984; the trash cut
-- only deletes and moves spawns by id and guid, and D1's rev only deletes the Protectors, so the bit is set on the
-- survivors).
-- Every statement is safe to run twice: DELETE then INSERT for rows, an UPDATE that names the value it replaces, and
-- `spawnMask | 4`. The write run replays this file, so it emits no spawn UPDATE for a row set here.

-- The raid heroic spawn bit (a raid's Difficulty 2 is bit 4; normal 1, so both modes are 5; never 2). Every creature
-- and gameobject spawn that stays on map 409: the 102 kept trash spawns (T0, the twelve moved ones included), the eight
-- boss spawns, Garr's eight Firesworn, the Flamewakers, the four priests and the Core Ragers, then the 22 objects
-- (seven runes, the Hot Coals, the Cache, two lava objects, ten Dark Iron Deposits). `LoadLinkedRespawn` refuses a link
-- whose slave and master share no bit, and the kept trash spawns link a boss (all but 56585, 56586, 56702, 56716,
-- 56717, 56720 and 56728: pack members, and the script sets a killed pack down for good). Majordomo and Ragnaros have
-- no spawn row: the instance summons them. Both removed Protectors (D1) and the 105 cut trash spawns are not listed.
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 11658 AND `guid` IN (
    56702, 56704, 56705, 56708, 56716, 56717);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 11659 AND `guid` IN (
    56703, 56709, 56712, 56713, 56748);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 11661 AND `guid` IN (
    56738, 56739);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 11662 AND `guid` IN (
    56678, 56679, 56681, 56682);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 11665 AND `guid` IN (
    56733, 56735, 56736, 56778, 56789, 56790, 56796, 91282);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 11666 AND `guid` IN (
    56722, 56750, 56792, 56797, 91257, 91265, 91277, 91286, 91290);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 11667 AND `guid` IN (
    56724, 56794, 56799, 91259, 91263, 91267, 91288, 91292);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 11668 AND `guid` IN (
    56720, 56728, 56777, 56779, 56784, 56787, 91256, 91272, 91274, 91285);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 11669 AND `guid` IN (
    56584, 56585, 56586, 56587, 56588, 56589, 56590, 56591, 56592, 56593, 56594, 56595, 56596, 56597, 56598, 56599,
    56601, 56602, 56603, 56604);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 11671 AND `guid` IN (
    56644, 56646, 56647, 56648, 56649, 56650, 56651, 56652, 56653, 56654);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 11672 AND `guid` IN (
    56685, 56699);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 11673 AND `guid` IN (
    56669, 56670, 56672, 56674, 56675, 56676, 56742, 56743, 56744);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 11982 AND `guid` IN (
    56683);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 11988 AND `guid` IN (
    56684);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 12056 AND `guid` IN (
    56655);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 12057 AND `guid` IN (
    56609);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 12076 AND `guid` IN (
    56751, 56793, 56795, 91258, 91260, 91287, 91289);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 12098 AND `guid` IN (
    56677);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 12099 AND `guid` IN (
    16399, 56610, 56616, 56619, 56620, 56622, 56626, 56628);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 12100 AND `guid` IN (
    56723, 56798, 91266, 91291);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 12101 AND `guid` IN (
    56656, 56657, 56660, 56662, 56664, 56666);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 12118 AND `guid` IN (
    56605);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 12259 AND `guid` IN (
    56737);
UPDATE `creature` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 12264 AND `guid` IN (
    56608);

UPDATE `gameobject` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 165658 AND `guid` IN (
    43166, 43167, 43168, 43169, 43170, 43171, 43172, 43173, 43174, 43175);
UPDATE `gameobject` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 176951 AND `guid` IN (
    56280);
UPDATE `gameobject` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 176952 AND `guid` IN (
    56281);
UPDATE `gameobject` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 176953 AND `guid` IN (
    56282);
UPDATE `gameobject` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 176954 AND `guid` IN (
    56283);
UPDATE `gameobject` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 176955 AND `guid` IN (
    56284);
UPDATE `gameobject` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 176956 AND `guid` IN (
    56285);
UPDATE `gameobject` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 176957 AND `guid` IN (
    56286);
UPDATE `gameobject` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 177000 AND `guid` IN (
    56287);
UPDATE `gameobject` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 178107 AND `guid` IN (
    2135424);
UPDATE `gameobject` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 178108 AND `guid` IN (
    2135423);
UPDATE `gameobject` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 178164 AND `guid` IN (
    247);
UPDATE `gameobject` SET `spawnMask` = `spawnMask` | 4 WHERE `id` = 179703 AND `guid` IN (
    67870);

-- Immunity sets without the Fire school (ruling 51, s7 #22 A: heavy Fire resistance in place of Fire immunity; the
-- control immunities stay). 1983 and 1984 are free: live max 1982 (SELECT 2026-12-23), no pending SQL names them, and
-- HANDOFF 3.3 gives H 1983 on. 9 columns (live).
--  - 1983 Firewalker 11666: -409 (Fire school + charm, disorient, distract, fear, root, silence, sleep, snare, stun,
--    freeze, knockout, polymorph, banish, shackle, turn, horror, daze, discovery, immune shield, sapped) without the
--    Fire school. MechanicsMask 2039905974 as -409.
--  - 1984 Son of Flame 12143: -21 (Fire school + fear) without the Fire school, so fear only. Stun, snare and root
--    land on the Sons (D10: they are the reward). MechanicsMask 32 as -21.
-- Flameguard 11667, Firelord 11668 and Ragnaros 11502 move from -312 to the stock -311, which is -312 without its Fire
-- school (same MechanicsMask 1292271294); Baron Geddon's -311 is geddon.py's own column edit, so not set here. The
-- Majordomo household uses the live set 1981 (-325 without interrupt and silence), set by majordomo.py.
DELETE FROM `creature_immunities` WHERE `ID` IN (1983, 1984);
INSERT INTO `creature_immunities` (`ID`, `SchoolMask`, `DispelTypeMask`, `MechanicsMask`, `Effects`, `Auras`,
    `ImmuneAoE`, `ImmuneChain`, `Comment`) VALUES
(1983, 0, 0, 2039905974, '', '', 0, 0, 'Molten Core Firewalker: -409 without its Fire school, mech=0x3CCB3F5B'),
(1984, 0, 0, 32, '', '', 0, 0, 'Molten Core Son of Flame: -21 without its Fire school, mech=0x10(FEAR)');

UPDATE `creature_template` SET `CreatureImmunitiesId` = -311 WHERE `entry` IN (11502, 11667, 11668) AND
    `CreatureImmunitiesId` = -312;
UPDATE `creature_template` SET `CreatureImmunitiesId` = 1983 WHERE `entry` = 11666 AND `CreatureImmunitiesId` = -409;
UPDATE `creature_template` SET `CreatureImmunitiesId` = 1984 WHERE `entry` = 12143 AND `CreatureImmunitiesId` = -21;

-- Fire resistance 50 (s7 #22 A, "50 on everything in the raid": about 30% less Fire damage, one visible number).
-- School 2 is Fire. The creatures whose Fire immunity leaves or whose reports ask for it, and every other raid creature
-- with a Fire row of its own (93 to 186 until now): Gehennas 12259, Shazzrah 12264, Sulfuron 12098, Majordomo 12018,
-- the Molten Destroyer 11659, the Flamewaker 11661, the Priest 11662, the Flamewaker Elite 11664, the Lava Elemental
-- 12076, the Reaver 12100 and the Surger 12101. Garr 12057
-- and Magmadar 11982 never had a Fire row and get none. The heroic rows copy these rows at the write run.
DELETE FROM `creature_template_resistance` WHERE `School` = 2 AND `CreatureID` IN (11502, 11658, 11665, 11666, 11667);
DELETE FROM `creature_template_resistance` WHERE `School` = 2 AND `CreatureID` IN (11668, 11669, 11671, 11672, 11673);
DELETE FROM `creature_template_resistance` WHERE `School` = 2 AND `CreatureID` IN (11988, 12056, 12099, 12143);
DELETE FROM `creature_template_resistance` WHERE `School` = 2 AND `CreatureID` IN (11661, 11662, 12018, 12076, 12098);
DELETE FROM `creature_template_resistance` WHERE `School` = 2 AND `CreatureID` IN (11659, 11664, 12100, 12101);
DELETE FROM `creature_template_resistance` WHERE `School` = 2 AND `CreatureID` IN (12259, 12264);
INSERT INTO `creature_template_resistance` (`CreatureID`, `School`, `Resistance`, `VerifiedBuild`) VALUES
(11502, 2, 50, 0),
(11658, 2, 50, 0),
(11665, 2, 50, 0),
(11666, 2, 50, 0),
(11667, 2, 50, 0),
(11668, 2, 50, 0),
(11669, 2, 50, 0),
(11671, 2, 50, 0),
(11672, 2, 50, 0),
(11673, 2, 50, 0),
(11988, 2, 50, 0),
(12056, 2, 50, 0),
(12099, 2, 50, 0),
(12143, 2, 50, 0),
(11659, 2, 50, 0),
(11661, 2, 50, 0),
(11662, 2, 50, 0),
(11664, 2, 50, 0),
(12018, 2, 50, 0),
(12076, 2, 50, 0),
(12098, 2, 50, 0),
(12100, 2, 50, 0),
(12101, 2, 50, 0),
(12259, 2, 50, 0),
(12264, 2, 50, 0);
