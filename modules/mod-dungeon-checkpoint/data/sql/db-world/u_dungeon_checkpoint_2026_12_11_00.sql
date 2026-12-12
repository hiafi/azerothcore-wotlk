-- Blackfathom Deeps: three "reached only" checkpoint spots (Blackfathom Deeps build CP-BFD, handoff section 7 #23 A,
-- user ruling 2026-12-11 "all as recommended"). Map 48 is one instance (Finder 10 normal, 336 heroic share the map
-- id) and has one entrance row today (location index 0, order 0, areatrigger_teleport 257,
-- u_dungeon_checkpoint_2026_10_11_01.sql). A boss row's order is map-wide and the reworked bosses have no kill credit
-- the module can see, so there are no boss rows: every new row is order 0, "reached only" (reach_radius > 0,
-- reach_advances 0), location index 1 to 3. A spot becomes a respawn candidate once a living member of the instance has
-- come within reach_radius (3D) of it; among the reached order-0 spots a death respawns at the nearest (3D) to where it
-- died. Only 3 of the 9 candidate cells meet the 28 yd rule (NAVMESH-REPORT section 7), and none is in water (cells 3
-- and 9 have no dry ground; the Sarevess lake and the Forgotten Pool get no row). Cells 2 and 5 (19.5 to 21 yd clear)
-- are not used (ruling A, not B).
-- All spots are [navmesh estimate] (NAVMESH-REPORT cp.out, grid z; confirm with .gps at the playtest). Distances are 3D
-- to the nearest spawn in creature (creatures.tsv); the navmesh report's "clear" figure subtracts the wander radius.
--   index 1  Gelihast's junction: (-489.2, -0.8, -46.1) o 3.21 (facing the Lorgus approach). Clear 25.1 yd (NM).
--            Nearest spawns: Blackfathom Sea Witch 26300 27.2 yd, Blindlight Muckdweller 18750 29.9 yd, Sea Witch 26297
--            30.4 yd, Myrmidon 26301 39.2 yd. Reach 25: the trunk passes the junction, so it counts as reached on
--            the walk from Gelihast toward Lorgus; Gelihast's own spot (-412.65, 40.92) is 87 yd away.
--   index 2  The portal door, hall side: (-818.8, -186.8, -25.6) o 4.75 (facing the portal). Clear 31.2 yd (NM); it is
--            31.2 yd (3D) from Kelris's spot (-818.83, -155.58), inside his hall (6,634 sq yd), so reach 20 keeps a
--            fight on the hall floor from marking it before he dies. Snapjaws 27430 and 27429 (wake when the portal
--            opens) are 34.8 and 36.3 yd away, the Portal of Aku'Mai (-818.36, -200.65) 13.9 yd, and the Twilight
--            Reliquary spot (-801.834, -198.102; user GPS) 20.4 yd. Nearest other spawn 42 yd.
--   index 3  Aku'mai's cavern, north shore: (-855.8, -301.8, -27.5) o 4.76 (facing Aku'mai). Clear 53.7 yd (NM);
--            nearest spawn Snapjaw 27432 55.7 yd, Aku'mai's tank spot (-835.9, -419.5) 119 yd. Reach 25.
-- Known cost (playtest note): once a spot is reached it stays a candidate and wins by distance, so a later wipe near it
-- respawns there; the module never moves back. A wipe at Kelris after the portal spot is reached respawns 31 yd from
-- him, and a wipe at Aku'mai respawns at index 3 (about 119 yd from the tank spot, walked over shallow water).
-- DRAFT: applied by hand at the deploy with its `updates` row (state MODULE, upper-case sha1); never edited after.
-- Re-runnable (DELETE + INSERT of these three rows; map 48 has no other row past location index 0).
DELETE FROM `dungeon_checkpoint_location` WHERE `map_id` = 48 AND `creature_entry` = 0 AND `location_index` > 0;
INSERT INTO `dungeon_checkpoint_location` (`map_id`, `creature_entry`, `location_index`, `checkpoint_order`,
    `position_x`, `position_y`, `position_z`, `orientation`, `reach_radius`, `comment`) VALUES
(48, 0, 1, 0, -489.2, -0.8, -46.1, 3.21, 25,
    'Blackfathom Deeps - Gelihast''s junction (reached only)'),
(48, 0, 2, 0, -818.8, -186.8, -25.6, 4.75, 20,
    'Blackfathom Deeps - the portal door, hall side (reached only)'),
(48, 0, 3, 0, -855.8, -301.8, -27.5, 4.76, 25,
    'Blackfathom Deeps - Aku''mai''s cavern north shore (reached only)');
