-- Sunken Temple: seven "reached only" checkpoint spots (Sunken Temple build CP-ST, handoff section 3.4 F11, 3.8, 7 #34
-- A). Map 109 has one entrance row today (location index 0, order 0, areatrigger_teleport 446, the zone-in both Finder
-- sections start at, u_dungeon_checkpoint_2026_10_11_01.sql), so a ring death walks back 330 to 365 yd and a wing death
-- about 2,000 yd. The reworked bosses have no kill credit the module can see, so there are no boss rows: every new row
-- is order 0, "reached only" (reach_radius > 0, reach_advances 0), location index 1 to 7. A spot becomes a respawn
-- candidate once a living member of the instance has come within reach_radius (3D) of it; among the reached order-0
-- spots (row 0 always counts) a death respawns at the nearest (3D) to where it died.
-- Every spot is on the mesh's main component with at least 3 yd of wall clearance, within 10 yd of the section's
-- required walk (navmesh polygon route from the zone-in; the Shade row from the Avatar's south door), at least 30 yd
-- (3D) from every patrol path except index 6, and outside every arena box of SunkenTempleRework.h (rooms, the pit, the
-- six statue ledges) by at least 5 yd in the plane or 5 yd in height. Hostile spawns are the live creature table (312
-- rows on map 109, SELECT 2026-12-19, matching the B0 dump) with the pending trash and skeleton revs applied (spawnMask
-- 0 and the moves: 133 stay). The z and orientation (facing along the walk) are [navmesh estimate]; confirm with .gps
-- at the playtest.
--   index 1  Ring, stair A top: (-372.62, 111.52, -53.95), the designer's point (3.8). Nearest hostile Nightmare Whelp
--            33718 44.2 yd, patrol paths 94.9 yd. Nearest arena: Weaver's hall 123 yd. Reach 20.
--   index 2  Ring, stair B top: (-408.91, 19.33, -53.95), the designer's point; the ring is walked B first. Nearest
--            hostile Nightmare Whelp 39043 37.5 yd, Scalebane 39795 38.9 yd, patrol paths 94.8 yd. Nearest arena:
--            Dreamscythe's capped hall 37.7 yd (97 yd from his spot). Reach 20.
--   index 3  Main level, the east stair's top: (-303.5, 31.0, -92.97), the last flight before the disc (z -90.8), on
--            the walk (1.3 yd). The pack on the landing (33719, 33721, 33722, 33723, at (-294..-301, 74..80)) is 44 yd
--            away, so the checkpoint is behind it, not in it. Patrol paths 97.7 yd (the statue level is 56 yd below).
--            Nearest arena 112 yd. Reach 20.
--   index 4  Main level, past the Avatar's south door: (-546.0, 246.0, -90.8), 40 yd along the walk from the door
--            (-518.23, 276.04) toward the Shade (0.2 yd off the walk). The two Hakkari Frostwings 33649 and 33650 that
--            stand outside the door (-526.2, 272 and 280) are 32.7 and 39.3 yd away (aggro 24 at level 45). Nearest
--            arena: the Avatar's chamber 38.0 yd, Weaver's hall 36.5 yd (a different floor, 36 yd above). Reach 25.
--   index 5  Main level, the Shade's west entrance: (-660.5, 50.0, -90.8), 32 yd outside the opening (-660.5, 18) and
--            29.8 yd off the chamber box, so the hard mode's waves never spawn on it. 9 yd off the walk, clearance 16.8
--            yd. Nearest hostile 84.6 yd, patrol paths 118 yd. Reach 25.
--   index 6  Wing, statue 2: (-401.0, 72.5, -148.24), on the walk (0.0 yd) 25 yd short of the statue (-419.85, 94.48)
--            and 9.3 yd off its ledge. The statue level has no quiet cell: the Spawn of Hakkar loop (paths 336210 and
--            345200) covers it, and this is its best: patrol 24.2 yd (aggro 20 at level 49, 24 at 45), statue 2's guard
--            pack (Murk Worm 34476, Slime Maggot 34474) 23.0 yd, which is dead by the time the Defender is pulled.
--            Reach 15.
--   index 7  Wing, the Altar at the ramp head: (-425.0, 94.75, -174.0), 4 yd west of the Altar (-420.85, 94.75,
--            -174.2) so it never stands on the object. The pit's capped circle covers it in the plane (it spans x -517
--            to -417.6) but the pit's floor band is z -193 to -183, 9.9 yd below. The ramp-head pack (33837, 33838,
--            33996, 33997, 34166) stands 15.4 yd and farther east of it on the way in, so the reach is 10: the spot
--            counts only once a member is past that pack. Patrol paths 58.9 yd (the loop is 25 yd above). Reach 10.
-- Known cost (playtest note): once a spot is reached it stays a candidate and wins by distance, so a later wipe near it
-- respawns there; the module never moves back. A ring wipe at the Weaver respawns at stair A's top only after it was
-- reached (the ring is walked B first), else at stair B's top or the zone-in. Boss WPs that add spawns near a spot
-- need a re-check of its margin.
-- DRAFT: applied by hand at the deploy with its `updates` row (state MODULE, upper-case sha1); never edited after.
-- Re-runnable (DELETE + INSERT of these rows; map 109 has no other row past location index 0).
DELETE FROM `dungeon_checkpoint_location` WHERE `map_id` = 109 AND `creature_entry` = 0 AND `location_index` > 0;
INSERT INTO `dungeon_checkpoint_location` (`map_id`, `creature_entry`, `location_index`, `checkpoint_order`,
    `position_x`, `position_y`, `position_z`, `orientation`, `reach_radius`, `comment`) VALUES
(109, 0, 1, 0, -372.62, 111.52, -53.95, 2.02, 20,
    'Sunken Temple - ring, stair A top (reached only)'),
(109, 0, 2, 0, -408.91, 19.33, -53.95, 3.57, 20,
    'Sunken Temple - ring, stair B top (reached only)'),
(109, 0, 3, 0, -303.5, 31.0, -92.97, 1.28, 20,
    'Sunken Temple - main level, the east stair top (reached only)'),
(109, 0, 4, 0, -546.0, 246.0, -90.8, 4.8, 25,
    'Sunken Temple - main level, past the Avatar south door (reached only)'),
(109, 0, 5, 0, -660.5, 50.0, -90.8, 4.71, 25,
    'Sunken Temple - main level, the Shade west entrance (reached only)'),
(109, 0, 6, 0, -401.0, 72.5, -148.24, 2.28, 15,
    'Sunken Temple - wing, the statue level by statue 2 (reached only)'),
(109, 0, 7, 0, -425.0, 94.75, -174.0, 3.14, 10,
    'Sunken Temple - wing, the Altar at the ramp head (reached only)');
