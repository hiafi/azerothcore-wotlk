-- Maraudon: seven "reached only" checkpoint spots (Maraudon build CP-MAR, handoff section 3.8). Map 349 has one
-- entrance row today (location index 0, order 0, areatrigger_teleport 3133, the Orange wing,
-- u_dungeon_checkpoint_2026_10_11_01.sql), so a Purple or Pristine Finder group would respawn at the Orange landing.
-- The reworked bosses have no kill credit the module can see, so there are no boss rows: every new row is order 0,
-- "reached only" (reach_radius > 0, reach_advances 0), location index 1 to 7. A spot becomes a respawn candidate once a
-- living member of the instance has come within reach_radius (3D) of it; among the reached order-0 spots (row 0 always
-- counts) a death respawns at the nearest (3D) to where it died.
-- Every spot is dry floor (not a water poly), on the mesh's main component, within 12 yd of the section's required walk
-- (navmesh route legs, NAVMESH-REPORT), and at least 28 yd (3D, less the spawn's wander radius) from every hostile
-- spawn and every patrol path, measured against the live creature table (SELECT, 2026-12-17; 604 rows on map 349);
-- the one exception (a neutral Snapjaw, index 3) is named. Reach 25 stays under each spot's clear figure. The z and
-- orientation (facing along the walk) are [navmesh estimate]; confirm with .gps at the playtest.
--   index 1  Purple start: (752.91, -616.53, -33.11), the Finder start (lfg_dungeon_template 272). A Finder group is
--            teleported onto it, so it counts as reached at once. Nearest hostile Poison Sprite 55091 58.2 yd (aggro 12
--            to 16), nearest patrol path 550870 56.5 yd. Reach 25.
--   index 2  Purple, the Lord Vyletongue approach: (693.5, -232.5, -47.4), 56.8 yd from his spot, on the walk from
--            the start (11 yd off it). Nearest spawns: Putridus Shadowstalker 54586 28.6 yd, Corruptor 54618 29.0 yd
--            (wander 1), Deeprot Tangler 54589 33.6 yd (wander 5); nearest patrol path 546840 93.7 yd. Reach 25. Row 0
--            is nearer to Vyletongue (361 yd) than the start (397 yd), to Meshlok (444 vs 521) and to Celebras (611 vs
--            695), so without this row the start row never wins a Purple wipe; with it, a wipe at Meshlok respawns 153
--            yd away and at Celebras about 310 yd, instead of at the Orange landing.
--   index 3  Pristine, dry floor on the first leg: (495.5, 86.5, -94.7), 70 yd north of the start (the start is a
--            water poly, 0.18 yd). Nearest hostile spawn Deep Borer 55455 118.7 yd, nearest patrol path 551180 61.6
--            yd; only the neutral Stolid Snapjaw 55125 (faction 7, wander 5) is 16.9 yd away and does not aggro.
--            Reach 25.
--   index 4  Pristine, Rotgrip: (358.5, 44.5, -129.4), 48.6 yd from his spot, dry floor north of his shallows (the
--            lake itself is wading water, so no dry cell lies inside it). Nearest hostile Thessala Hydra 55377 72.4
--            yd (wander 3); nearest patrol path 554580 79.5 yd. The walk passes 23.7 yd away, so reach 30.
--   index 5  Pristine, Landslide: (330.5, -169.5, -59.9), 30.7 yd from his spot at the mouth of his cave (the room
--            stays on his side of the spot). Landslide 89018 30.7 yd (aggro 20 to 24), Primordial Behemoths 55098 and
--            54658 33 yd (aggro 19 to 23, 55098 patrols path 550980); nearest patrol path 554710 31.5 yd. Reach 25.
--   index 6  Pristine, Tinkerer Gizlock: (206.5, -327.5, -151.8), 82.7 yd from his spot on the walk in. Nearest spawns
--            Subterranean Diemetradons 56534 and 56533 31.3 yd (wander 3; the four at his stock spot, 56539-56542, are
--            removed by ruling 6), Deep Borer 56493 39.8 yd; nearest patrol path 565150 51.6 yd. Reach 25.
--   index 7  Pristine, Princess Theradras: (25.5, 0.5, -127.5), 82.8 yd from her spot and 8.6 yd from Zaetar's Bound
--            Spirit, on the platform's approach corridor (clearance 13 yd). Primordial Behemoths 55341 34.9 yd and
--            55338 38.0 yd, patrol path 553420 36.4 yd (889890 36.4 yd). Reach 25.
-- Known cost (playtest note): once a spot is reached it stays a candidate and wins by distance, so a later wipe near it
-- respawns there; the module never moves back. Orange keeps its entrance row only (782 yd to Noxxion, 1,005 yd to
-- Razorlash). A death in the Purple wing before the Vyletongue approach is reached, or in the Pristine wing before
-- index 3, respawns at the nearest earlier candidate (row 0 at worst).
-- DRAFT: applied by hand at the deploy with its `updates` row (state MODULE, upper-case sha1); never edited after.
-- Re-runnable (DELETE + INSERT of these rows; map 349 has no other row past location index 0).
DELETE FROM `dungeon_checkpoint_location` WHERE `map_id` = 349 AND `creature_entry` = 0 AND `location_index` > 0;
INSERT INTO `dungeon_checkpoint_location` (`map_id`, `creature_entry`, `location_index`, `checkpoint_order`,
    `position_x`, `position_y`, `position_z`, `orientation`, `reach_radius`, `comment`) VALUES
(349, 0, 1, 0, 752.91, -616.53, -33.11, 0.72, 25,
    'Maraudon - Purple wing start (reached only)'),
(349, 0, 2, 0, 693.5, -232.5, -47.4, 6.15, 25,
    'Maraudon - Purple wing, the Lord Vyletongue approach (reached only)'),
(349, 0, 3, 0, 495.5, 86.5, -94.7, 2.31, 25,
    'Maraudon - Pristine wing, dry floor north of the start (reached only)'),
(349, 0, 4, 0, 358.5, 44.5, -129.4, 3.74, 30,
    'Maraudon - Pristine wing, the Rotgrip approach (reached only)'),
(349, 0, 5, 0, 330.5, -169.5, -59.9, 5.07, 25,
    'Maraudon - Pristine wing, the Landslide cave mouth (reached only)'),
(349, 0, 6, 0, 206.5, -327.5, -151.8, 4.87, 25,
    'Maraudon - Pristine wing, the Tinkerer Gizlock approach (reached only)'),
(349, 0, 7, 0, 25.5, 0.5, -127.5, 1.37, 25,
    'Maraudon - Pristine wing, the Princess Theradras approach (reached only)');
