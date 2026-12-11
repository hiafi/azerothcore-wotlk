-- Razorfen Kraul: three "reached only" checkpoint spots (Razorfen Kraul build WP-CP-RFK, handoff section 7 #19 A, user
-- ruling 2026-12-10 "all as recommended"). Map 47 is one instance (Finder 16 normal, 335 heroic share the map id) and
-- has one entrance row today (location index 0, order 0, areatrigger_teleport 244,
-- u_dungeon_checkpoint_2026_10_11_01.sql). A boss row's order is map-wide, and Halmgar, the Blind Hunter and the
-- Tainted Blood have no kill credit the module can see, so there are no boss rows: every new row is order 0,
-- "reached only" (reach_radius > 0, reach_advances 0), location index 1 to 3. A spot becomes a respawn candidate once
-- a living member of the instance has come within reach_radius (3D) of it; among the reached order-0 spots a death
-- respawns at the nearest (3D) to where it died. No row in the lower caves (the Tainted Blood and Willix branch:
-- ruling A, not B).
-- All spots are [navmesh estimate] (NAVMESH-REPORT grid, mesh z minus 0.13; confirm with .gps at the playtest).
-- Nearest-member figures are 3D to the nearest hostile spawn. The stock trash is packed along the whole route, so
-- only the Aggem and Charlga spots reach the 28 yd of the Dire Maul rows; the ward door spot is the best floor the
-- scan found.
--   index 1  Aggem's room (R-1-FW m-1, user ruling FW-Q1 A, 2026-12-10; was the south end of Ramtusk's room, 17.4 yd
--            from a live Sage): the east side of Aggem's cleared room, (2195.5, 1536.5, 72.59) o 2.86 (facing him).
--            25.6 yd (3D) from Aggem's new spot (2170.9, 1543.5, 71.3; detection 12), 30.9 yd walked. Clear of every
--            pack and patrol that stays after the revs (D3 hides 87352, 87353, 87362, 87363 and 87374, so path 873630
--            is gone): nearest the Rotting Agam'ar patrol 843690 at 28.7 yd (its east end (2172.2, 1519.7)), Defender
--            87380 34.8 yd, Quilguard Champion 87411 35.5 yd, Defender 87355 42.8 yd counting its wander 2; 28 yd or
--            more from all of them, the Dire Maul rule. Open floor (48 of 49 cells within 3 yd). Reach 25: the walk
--            from Jargba to Aggem and on to Ramtusk passes it at 19.7 yd, so it counts as reached in the room. A wipe
--            in Ramtusk's room or at Halmgar respawns here (about 105 yd from Ramtusk) until a nearer spot is reached.
--   index 2  The ward door hall: the corridor 62 yd south of the hall, (2088.5, 1907.5, 70.87) o 1.66 (facing the
--            hall), 112 yd (3D) from the ward door 21099 and 88 yd from Agathelos's stop (2081, 1995), about 100 yd
--            walked. The hall (Ward Keepers, Guardians and the Seer at the door) has no floor 30 yd or more from the
--            stop that is farther than 19 yd from a member, so the spot is the last quiet stretch of the required
--            path, 1.0 yd off the walk. Reach 25. Nearest member 29.9 yd (Quilguard Champion 87454, stationary),
--            nearest wanderer 29.7 yd (Kraul Bat 87461, wander 3), nearest patrol 51.7 yd (path 874310), and outside
--            every arena (the hall's box is 62 yd away).
--   index 3  Charlga's ramp foot: (2188.5, 1901.5, 71.17) o 4.76 (facing her), the spot the ruling names (handoff
--            3.8): 38 yd (3D) from Charlga's platform spawn (2190.4, 1864.3, 79.1), 14 yd from the end goblin's spot
--            (2183.6, 1914.9) and 5.8 yd off the walk to the ramp. Reach 25: the walk passes at 19 yd as it enters
--            the hall at (2173.5, 1913.5), so it counts as reached on entering. Nearest hostile 32.9 yd (Razorfen
--            Stalker 87489), Stalker 87488 at 40 yd, nearest patrol 85.3 yd (path 874300, same level). The spot is
--            inside the hall's arena box and 79 yd (3D) from the Blind Hunter's spot (42 yd past his arena).
-- Known cost (playtest note): once a spot is reached it stays a candidate and wins by distance, so a later wipe near it
-- (the ward door spot at the Blind Hunter, say) respawns there. The module never moves back. A Charlga death respawns
-- inside the boss's own arena box (38 yd from her): confirm at the playtest that a single mid-fight death is not a
-- problem.
-- DRAFT: applied by hand at the deploy with its `updates` row (state MODULE, upper-case sha1); never edited after.
-- Re-runnable (DELETE + INSERT of these three rows; map 47 has no other row past location index 0).
DELETE FROM `dungeon_checkpoint_location` WHERE `map_id` = 47 AND `creature_entry` = 0 AND `location_index` > 0;
INSERT INTO `dungeon_checkpoint_location` (`map_id`, `creature_entry`, `location_index`, `checkpoint_order`,
    `position_x`, `position_y`, `position_z`, `orientation`, `reach_radius`, `comment`) VALUES
(47, 0, 1, 0, 2195.5, 1536.5, 72.59, 2.86, 25,
    'Razorfen Kraul - the east side of Aggem''s room (reached only)'),
(47, 0, 2, 0, 2088.5, 1907.5, 70.87, 1.66, 25,
    'Razorfen Kraul - the corridor before the ward door hall (reached only)'),
(47, 0, 3, 0, 2188.5, 1901.5, 71.17, 4.76, 25,
    'Razorfen Kraul - Charlga''s ramp foot (reached only)');
