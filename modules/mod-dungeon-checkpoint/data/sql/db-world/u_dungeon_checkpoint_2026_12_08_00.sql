-- Wailing Caverns: three "reached only" checkpoint spots (Wailing Caverns build WP-CP-WC, handoff section 10 #30 (k)).
-- Map 43 is one instance for both Finder sections (1 The Pit of Fangs and the new 332 The Winding Chasm; the heroic
-- copies 333 / 334 share the map id) and has one entrance row today (location index 0, order 0,
-- areatrigger_teleport 228, section 1's start). A boss row's order is map-wide and would leak across sections, so
-- there are no boss rows: every new row is order 0, "reached only" (reach_radius > 0, reach_advances 0), location
-- index 1 to 3. A spot becomes a respawn candidate once a living member of the instance has come within reach_radius
-- (3D) of it; among the reached order-0 spots a death respawns at the nearest (3D) to where it died.
-- All spots are [navmesh estimate] (NAVMESH-REPORT data, floor from the vmap; confirm with .gps at the playtest).
--   index 1  Section 2 start, LFG 332's entrance-type row: (-118.1, -73.1, -68.1) o 4.94 (handoff section 2; the
--            vmap floor there is -68.12). Reach 25: a group teleported in is within it at once, so the spot counts
--            as reached on arrival, as the Uldaman and Upper Blackrock Spire Finder starts do. Nearest stock member
--            28 yd (a Deviate Shambler, wander 5), nearest patrol 99 yd (path 859630), clearance 7.8 yd. Deaths at
--            Pythas respawn here (238 yd walked, 228 straight) instead of at the section 1 entrance (424 straight).
--   index 2  The island pad (-277.0, 13.8, -62.1) o 0.35: the landing of the walk-off drop below Serpentis's ledge.
--            The island has no mesh way down (a Slow Fall only), so a wipe at Serpentis or Verdan must respawn on it.
--            The pad is z -64.0..-61.7, x -291..-277, y 1..26; the spot is on its far (east) side, 15.7 yd from the
--            spot where a 7 yd/s walk-off lands (-286.8, 1.7), clearance 8.9 yd. Reach 20: every landing (+-3 yd
--            sideways) is inside it, and the main ledge's lip (-290.4, -3.7, -58.3) is 22.4 yd away, so a group that
--            has not dropped never reaches it. Walk 240 yd to Serpentis (168 straight), 245 to Verdan. Nearest stock
--            member on the island 72 yd, nearest patrol 280 yd.
--   index 3  Naralex's chamber (110.0, 200.0, -99.0) o 1.44: the chamber's south ledge, 40 yd (straight) and 42 yd
--            (walk) from the bed (115.4, 240.0), 37 yd from Mutanus's stop (115.8, 236.5), outside the hard mode's
--            30 yd bed circle and 33 yd off the walk from Anacondra to the bed (the route reaches the bed from the
--            west mouth at (60, 215)). Dry ground: 316 sq yd within 10 yd, clearance 12 yd. Nearest stock member 50
--            yd (Evolving Ectoplasm 27363), no patrol within 117 yd. Reach 40: the walk to the bed passes the spot at
--            32 to 33 yd, so it is reached as the group enters the chamber, before the awakening. 509 yd walked from
--            the section 1 entrance, 161 from Anacondra.
-- Known cost (playtest note): once a spot is reached it stays a candidate and wins by distance, so a later wipe near
-- it respawns there (a section 1 death at Anacondra after the chamber spot is reached: 160 yd to the spot against
-- 366 walked to the entrance row). The module never moves back.
-- DRAFT: applied by hand at the deploy with its `updates` row (state MODULE, upper-case sha1); never edited after.
-- Re-runnable (DELETE + INSERT of these three rows; map 43 has no other row past location index 0).
DELETE FROM `dungeon_checkpoint_location` WHERE `map_id` = 43 AND `creature_entry` = 0 AND `location_index` > 0;
INSERT INTO `dungeon_checkpoint_location` (`map_id`, `creature_entry`, `location_index`, `checkpoint_order`,
    `position_x`, `position_y`, `position_z`, `orientation`, `reach_radius`, `comment`) VALUES
(43, 0, 1, 0, -118.1, -73.1, -68.1, 4.94, 25,
    'Wailing Caverns - The Winding Chasm start (Finder 332; reached only)'),
(43, 0, 2, 0, -277.0, 13.8, -62.1, 0.35, 20,
    'Wailing Caverns - the island pad below Serpentis''s ledge (Finder 332; reached only)'),
(43, 0, 3, 0, 110.0, 200.0, -99.0, 1.44, 40,
    'Wailing Caverns - Naralex''s chamber, the south ledge (reached only)');
