-- Dire Maul: two "reached only" checkpoint spots per Finder section (Dire Maul build WP-CP-DM, handoff section 7 #19 A,
-- user ruling 2026-12-07 "all as recommended"). Map 429 is one instance for the three sections (East Finder 34 / 329,
-- West 36 / 330, North 38 / 331; the heroic copies share the map id) and has six entrance rows (location index 0 to 5,
-- u_dungeon_checkpoint_2026_10_11_01.sql), all order 0. A boss row's order is map-wide and would leak across sections,
-- so there are no boss rows: every new row is order 0, "reached only" (reach_radius > 0, reach_advances 0), index 6 to
-- 11. A spot becomes a respawn candidate only once a living member of the instance has come within reach_radius of it;
-- among the reached order-0 spots a death respawns at the nearest (3D) to where it died. The walks are long (East 2,755
-- yd, a wipe at Alzzin is about a 2,050 yd run from the entrance row), so each section gets one spot past the middle of
-- its required path and one before its end boss.
-- Each spot sits on or within 25 yd of the section's required path (NAVMESH-REPORT, walked) and is placed away from the
-- stock packs and the patrol lines: no member within 28 yd (3D), no patrol line within 27 yd, and well outside every
-- end boss's room. Every spot is [navmesh estimate] (mesh z minus the 0.13 baseline; confirm with .gps at the
-- playtest).
--   index 6  East 1: the Conservatory corridor 34 yd past door 176907 (131.3, -278.9), the corridor to Alzzin (path
--            leg Conservatory Door to Alzzin, 525 yd). Reach 20: the ball starts 13 yd past the door, so a group that
--            has not opened it never reaches the spot. Nearest member 61 yd, nearest patrol 52.5 yd (path 2485300).
--   index 7  East 2: the south entrance of Alzzin's cavern, where the path comes down to the cavern floor (the Whip
--            Lasher pack at (289, -505, -119) is 38 yd away and 7 yd lower, nearest patrol 28 yd, path 2485420), 116 yd
--            (133 walked) from Alzzin. Reach 25. Never inside the arena (cavern band
--            z -123..-113; the spot is at z -112).
--   index 8  West 1: the Athenaeum floor at the foot of the ramp from the Prince's door (141.0, 518.0), 108 yd from
--            Prince Tortheldrin. Reach 25: the required path passes 6.4 yd off it. Nearest member 58 yd (the stacked
--            Eldreth level 44 yd above), no patrol on the level. West wipes at Tendris, Illyanna or Kalendris never
--            reach it before their boss is dead (the spot is past the door to the Prince; DC order Tendris,
--            Illyanna, Kalendris, Prince, Immol'thar).
--   index 9  West 2: Immol'thar's basin entrance (10.0, 763.0), 69 yd from him (the basin's 60 yd loose-movement keep
--            is around (-42.8, 810.8); the spot is 71 yd from that centre), 6.4 yd off the path. Reach 25. Nearest
--            member 47 yd (Residual Monstrosity (31, 721)), nearest patrol 50 yd (path 2480160).
--   index 10 North 1: past the Courtyard Door 177219 (385.3, 374.2) on the Slip'kik side (366.0, 395.0), 28 yd beyond
--            the door and 20 yd west of the path (the patrol 2477940 runs the corridor itself, 27 yd away). Reach 25:
--            the ball first touches the path 1 yd past the door, so it is reached only after the Courtyard Key opens
--            the door (Fengus's patrol never covers it). Nearest member 50 yd. Not inside Fengus's courtyard, where
--            his patrol leaves the floor for 17 of 29 nodes.
--   index 11 North 2: the King's hall west edge (771.0, 457.0), 62 yd from King Gordok, 35 yd outside the challenge
--            circle (R35 at (836, 483)) and 29 yd from Kromcrush's post before the arena (758.0, 482.0). Reach 30:
--            the ball first reaches the path at the hall mouth. Nearest member 29 yd (a Gordok Mastiff, aggro 19 at
--            level 60); no patrol.
-- Known cost (playtest note): once a spot is reached it stays a candidate and wins by distance, so a later wipe near
-- it (West 1 after the Prince's door, say, at Kalendris) respawns there. The module never moves back.
-- DRAFT: applied by hand at the deploy with its `updates` row (state MODULE, upper-case sha1); never edited after.
-- Re-runnable (DELETE + INSERT of these six rows; map 429 has no other row past location index 5).
DELETE FROM `dungeon_checkpoint_location` WHERE `map_id` = 429 AND `creature_entry` = 0 AND `location_index` > 5;
INSERT INTO `dungeon_checkpoint_location` (`map_id`, `creature_entry`, `location_index`, `checkpoint_order`,
    `position_x`, `position_y`, `position_z`, `orientation`, `reach_radius`, `comment`) VALUES
(429, 0, 6, 0, 165.0, -278.0, -56.63, 0.0, 20,
    'Dire Maul East - the corridor past the Conservatory Door 176907 (Finder 34; reached only)'),
(429, 0, 7, 0, 292.0, -542.0, -112.09, 1.72, 25,
    'Dire Maul East - the top of the stair into Alzzin''s cavern (Finder 34; reached only)'),
(429, 0, 8, 0, 141.0, 518.0, -48.36, 1.65, 25,
    'Dire Maul West - the Athenaeum at the foot of the Prince''s ramp (Finder 36; reached only)'),
(429, 0, 9, 0, 10.0, 763.0, -27.28, 2.34, 25,
    'Dire Maul West - the basin entrance before Immol''thar (Finder 36; reached only)'),
(429, 0, 10, 0, 366.0, 395.0, -1.69, 0.79, 25,
    'Dire Maul North - past the Courtyard Door 177219 (Finder 38; reached only)'),
(429, 0, 11, 0, 771.0, 457.0, 34.31, 0.4, 30,
    'Dire Maul North - the King''s hall west edge (Finder 38; reached only)');
