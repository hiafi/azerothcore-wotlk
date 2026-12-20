-- Sunken Temple build WP-S0, the trash pass (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s2.3
-- "Trash", s3.2, s7 #10 A and #29 A; the keep list docs/dungeons/tools/sunken-temple-trash-keep.md). Of the 295 trash
-- guids, 106 stay where they are, 10 donors are re-homed to the ring (R1 to R4) and 179 are hidden. Hidden means
-- spawnMask 0, never a delete (rule 95; the heroic emitter's `| 2` leaves 0 hidden). Every guid below is map 109,
-- spawnMask 1, in no formation, pool or game event (SELECT 2026-12-19). No spawn is inserted or deleted here; the
-- bosses' moves are rev_skeleton_sunken_temple.sql.

-- The cut: 179 guids, by entry (the keep list's "cut" pulls; P075, the Hakkari Frostwing 33651, included).
-- Murk Worm 5226: 8
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 5226 AND `guid` IN (33619, 33630, 33675, 33676, 33763, 33835, 34168,
    34173);
-- Saturated Ooze 5228: 6
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 5228 AND `guid` IN (33629, 33728, 33745, 33751, 33836, 34472);
-- Atal'ai Warrior 5256: 11
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 5256 AND `guid` IN (34592, 34593, 34657, 34660, 38077, 39754, 39759,
    39760, 39772, 39778, 39783);
-- Atal'ai Witch Doctor 5259: 20
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 5259 AND `guid` IN (34591, 34602, 34655, 34656, 34757, 35236, 38080,
    38084, 39751, 39752, 39755, 39756, 39761, 39764, 39768, 39773, 39774, 39779, 39784, 39792);
-- Mummified Atal'ai 5263: 3
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 5263 AND `guid` IN (39838, 39839, 39841);
-- Unliving Atal'ai 5267: 5
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 5267 AND `guid` IN (34587, 38075, 38081, 39767, 39771);
-- Atal'ai Corpse Eater 5270: 7
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 5270 AND `guid` IN (34589, 34590, 34652, 39782, 39786, 39787, 39789);
-- Atal'ai Deathwalker 5271: 8
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 5271 AND `guid` IN (39738, 39740, 39741, 39747, 39748, 39749, 39750,
    39837);
-- Atal'ai High Priest 5273: 2
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 5273 AND `guid` IN (39739, 39744);
-- Nightmare Scalebane 5277: 1
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 5277 AND `guid` IN (33659);
-- Hakkari Frostwing 5291: 1
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 5291 AND `guid` IN (33651);
-- Slime Maggot 8311: 39
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 8311 AND `guid` IN (33599, 33603, 33604, 33605, 33606, 33613, 33614,
    33615, 33616, 33623, 33624, 33625, 33626, 33627, 33632, 33633, 33634, 33635, 33636, 33637, 33674, 33724, 33725,
    33726, 33729, 33730, 33731, 33732, 33739, 33742, 33743, 33746, 33747, 33748, 33749, 34174, 34175, 34450, 34451);
-- Atal'ai Slave 8318: 39
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 8318 AND `guid` IN (34584, 34585, 34586, 34588, 34642, 34643, 34644,
    34645, 34653, 34654, 34658, 34659, 38074, 38076, 38078, 38079, 38082, 38085, 38086, 39753, 39757, 39758, 39762,
    39763, 39765, 39766, 39769, 39770, 39775, 39776, 39777, 39780, 39781, 39785, 39788, 39790, 39791, 39793, 39794);
-- Nightmare Whelp 8319: 14
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 8319 AND `guid` IN (33660, 33661, 33662, 33673, 33678, 33715, 33717,
    39042, 39797, 39798, 39800, 39801, 39810, 39811);
-- Deep Lurker 8384: 15
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 8384 AND `guid` IN (33601, 33610, 33611, 33612, 33622, 33631, 33727,
    33733, 33744, 33750, 34165, 34167, 34452, 34453, 34475);

-- The ring re-homes (SunkenTempleRework.h kRingRehomes; each group set around its spot, on the mesh, probed).
-- They stand still in phase 1 (all were MovementType 0, no path, no formation).
-- R1, stair B to Dreamscythe: Nightmare Scalebane 5277 33653 and Nightmare Wyrmkin 5280 33654.
UPDATE `creature` SET `position_x` = -457.1, `position_y` = 6.3, `position_z` = -53.73, `orientation` = 0.31
    WHERE `id` = 5277 AND `guid` = 33653;
UPDATE `creature` SET `position_x` = -457.1, `position_y` = 1.3, `position_z` = -53.3, `orientation` = 0.31
    WHERE `id` = 5280 AND `guid` = 33654;
-- R2, Dreamscythe to the pair: Nightmare Wanderers 5283 33655 and 33656.
UPDATE `creature` SET `position_x` = -547.6, `position_y` = 55.9, `position_z` = -53.4, `orientation` = 5.41
    WHERE `id` = 5283 AND `guid` = 33655;
UPDATE `creature` SET `position_x` = -550.1, `position_y` = 53.4, `position_z` = -53.73, `orientation` = 5.41
    WHERE `id` = 5283 AND `guid` = 33656;
-- R3, the pair to Weaver: Nightmare Wanderers 5283 39796 and 39736.
UPDATE `creature` SET `position_x` = -519.5, `position_y` = 172, `position_z` = -53.89, `orientation` = 4.04
    WHERE `id` = 5283 AND `guid` = 39796;
UPDATE `creature` SET `position_x` = -519.5, `position_y` = 167, `position_z` = -54, `orientation` = 4.04
    WHERE `id` = 5283 AND `guid` = 39736;
-- R4, Weaver's exit: Nightmare Scalebane 5277 39734, Nightmare Wanderer 5283 39812, Nightmare Whelps 8319 39823 and
-- 39824 (a 2.5 yd square).
UPDATE `creature` SET `position_x` = -408.5, `position_y` = 163.5, `position_z` = -53.44, `orientation` = 2.65
    WHERE `id` = 5277 AND `guid` = 39734;
UPDATE `creature` SET `position_x` = -411, `position_y` = 163.5, `position_z` = -53.73, `orientation` = 2.65
    WHERE `id` = 5283 AND `guid` = 39812;
UPDATE `creature` SET `position_x` = -408.5, `position_y` = 166, `position_z` = -53.67, `orientation` = 2.65
    WHERE `id` = 8319 AND `guid` = 39823;
UPDATE `creature` SET `position_x` = -411, `position_y` = 166, `position_z` = -53.73, `orientation` = 2.65
    WHERE `id` = 8319 AND `guid` = 39824;

-- The two kept Atal'ai Witch Doctors 5259 move from phase 3 to phase 1 (s7 #29 A, rule 159; no dreamer gates them).
-- The seven cut ones stay in phase 3, hidden above.
UPDATE `creature` SET `phaseMask` = 1 WHERE `id` = 5259 AND `guid` IN (33644, 34524);

-- P071, the Hakkari Frostwing 5291 33652, joins P072 (33646) 5 yd beside it; P075 (33651) is cut above.
UPDATE `creature` SET `position_x` = -399, `position_y` = 204.4, `position_z` = -90.8, `orientation` = 3.345
    WHERE `id` = 5291 AND `guid` = 33652;
-- P076 and P077, the Hakkari Frostwings 5291 33649 and 33650 inside the Avatar's chamber, step out of it to stand
-- outside the south door (s7 #10 A), facing it.
UPDATE `creature` SET `position_x` = -526.2, `position_y` = 272, `position_z` = -90.8, `orientation` = 0
    WHERE `id` = 5291 AND `guid` = 33649;
UPDATE `creature` SET `position_x` = -526.2, `position_y` = 280, `position_z` = -90.83, `orientation` = 0
    WHERE `id` = 5291 AND `guid` = 33650;
