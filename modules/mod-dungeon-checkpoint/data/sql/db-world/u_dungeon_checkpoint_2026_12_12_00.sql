-- Razorfen Downs: one "reached only" checkpoint spot (Razorfen Downs build CP-RFD, handoff section 7 #29 A, user
-- ruling "all A"). Map 129 has one entrance row today (location index 0, order 0, areatrigger_teleport 442,
-- u_dungeon_checkpoint_2026_10_11_01.sql). The reworked bosses have no kill credit the module can see, so there are no
-- boss rows: the new row is order 0, "reached only" (reach_radius > 0, reach_advances 0), location index 1. A spot
-- becomes a respawn candidate once a living member of the instance has come within reach_radius (3D) of it; among the
-- reached order-0 spots a death respawns at the nearest (3D) to where it died. Only NM cell 6 meets the 28 yd rule
-- (NAVMESH-REPORT section 7: 29.2 yd clear; every other cell misses it by 4 to 16 yd), so cells 2 and 8 (ruling B) are
-- not used.
-- The spot is [navmesh estimate] (NAVMESH-REPORT cp.out; confirm with .gps at the playtest).
--   index 1  The west arm before the Glutton hall: (2401.5, 1053.5, 41.9) o 3.14 (facing west, down the arm toward the
--            Glutton hall). Live check (SELECT, 2026-12-12): nearest spawns 3D are 29.5 yd (creature 87235, entry
--            7346, still), 30.2 yd (87241, still), 31.8 yd (87236, wander 5, so 26.8 clear) and 32.3 yd (87249,
--            wander 5); nearest patrol point 27.1 yd (path 872420, points 3 and 9). Reach 25: below the 26.8 yd
--            clear figure, so a pull at the nearest wanderer or patrol does not mark it, and walking the arm does.
-- Known cost (playtest note): once reached the spot stays a candidate and wins by distance, so a wipe at the Glutton
-- or at anything farther along respawns here (walk 325 yd from the zone-in); the module never moves back.
-- DRAFT: applied by hand at the deploy with its `updates` row (state MODULE, upper-case sha1); never edited after.
-- Re-runnable (DELETE + INSERT of this row; map 129 has no other row past location index 0).
DELETE FROM `dungeon_checkpoint_location` WHERE `map_id` = 129 AND `creature_entry` = 0 AND `location_index` > 0;
INSERT INTO `dungeon_checkpoint_location` (`map_id`, `creature_entry`, `location_index`, `checkpoint_order`,
    `position_x`, `position_y`, `position_z`, `orientation`, `reach_radius`, `comment`) VALUES
(129, 0, 1, 0, 2401.5, 1053.5, 41.9, 3.14, 25,
    'Razorfen Downs - the west arm before the Glutton hall (reached only)');
