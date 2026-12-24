-- Molten Core: eight boss-kill checkpoints and one reached checkpoint near Ragnaros (Molten Core build CP-MC, handoff
-- section 3.8 and 10 #11 B). Map 409 has one entrance row today (creature entry 0, location index 0, order 0,
-- areatrigger_teleport 2886, u_dungeon_checkpoint_2026_10_11_01.sql), so every wipe walks back from the Molten Bridge.
-- Raid heroic is the same map and the same creature entries: the module keys a row by map and the boss's normal
-- creature_template entry (Creature::GetEntry never returns a difficulty_entry_* copy) and keeps its state per instance
-- id, so normal and heroic share these rows. Every boss below carries a stock instance_encounters kill credit (ids
-- 663 to 670 and 672), which marks the template as a dungeon boss when the world loads.
-- Orders 1 to 8 follow the table of section 3.8 (Lucifron to Golemagg); the module never moves back, so killing
-- Golemagg first and Lucifron later keeps Golemagg's spot. Majordomo is not a kill row (he never dies, section 7 #12),
-- so Ragnaros's spot is a reached row: order 9, reach_radius 10, reach_advances 1 (the first living member within 10
-- yd moves the checkpoint to order 9, as a boss kill would). Ruling 2026-12-22 (section 10): the raid walks from
-- Majordomo to Ragnaros and the checkpoint is near him.
-- Every spot is dry floor with 3 yd of clearance on the mesh (6 mmtiles of map 409), connected to its room's walk, at
-- least 12 yd (plane) outside its own arena polygon of MoltenCoreRework.h (rule 147, RB-161: a release mid-fight never
-- resurrects inside the fight) and outside every other arena by at least 5 yd in the plane or in height, 10 yd or more
-- from lava. Each is the dry cell nearest the first cell past the polygon on the mesh walk from its boss toward the
-- next boss's gather point that keeps 28 yd or more from every trash pull and patrol still alive when the spot is used
-- (the pulls of the bosses killed later in the table order; the T0 cut of 102 spawns applied); Magmadar, Gehennas,
-- Garr, Sulfuron and Golemagg are on that walk, Lucifron, Shazzrah and Geddon are 20 to 25 yd off it. Distances are in
-- the plane. The z and the orientation (toward the next gather point) are [navmesh estimate]; confirm with .gps in the
-- GM round (HANDOFF section 7 #16 to #19).
--   1  Lucifron   12118  (1083.0, -963.0, -179.5)    12.1 yd outside his arena; nearest living pull 12 (Core Hounds,
--                        Magmadar's) 32.1 yd, patrol path 66.6 yd (pull 9). The designer's point (1046, -974) lies
--                        inside the polygon. 38.6 yd from it, on the north road toward Magmadar.
--   2  Magmadar   11982  (1093.0, -1005.0, -187.3)  13.8 yd outside; Lucifron's arena 19.6 yd; no living pull within
--                        200 yd; pull 11's hounds (his own, dead by his kill) 9.4 yd. 17.0 yd from the designer's
--                        (1110, -1004), which is inside the polygon.
--   3  Gehennas   12259  (841.0, -545.0, -201.1)    12.0 yd outside; living pull 17 (Garr's) 33.3 yd, no living
--                        patrol; Garr's arena 112 yd. On the road west toward Garr. 67 yd from the designer's
--                        (908, -544), inside the polygon.
--   4  Garr       12057  (697.0, -555.0, -212.3)    13.4 yd outside; nothing alive within 107 yd; his own
--                        pull 19's patrol (dead by his kill) 28.0 yd. 15.3 yd from the designer's (694, -540).
--   5  Shazzrah   12264  (635.0, -785.0, -208.3)    12.1 yd outside, at the cave's east edge; living pull 25's
--                        patrol 39.0 yd (the 3.8 watch), pull 26 and later 71.4 yd; pull 23 (his own) 33.5 yd.
--                        13.9 yd from the designer's (622, -790).
--   6  Geddon     12056  (709.0, -1021.0, -182.8)   17.2 yd outside the shelf, on the road toward Sulfuron; living
--                        pull 27 30.3 yd (the 3.8 watch: the designer's (748, -976) is 31 yd from it and inside the
--                        polygon), patrol path 82.2 yd. Golemagg's arena 56 yd (8.3 yd lower). 59.5 yd from the
--                        designer's point.
--   7  Sulfuron   12098  (635.0, -1139.0, -198.9)   13.7 yd outside; no living pull or patrol within 49 yd; his
--                        own pull 28 (dead by his kill) 9.3 yd and its patrol 17.4 yd. 15.6 yd from the designer's
--                        (624, -1150).
--   8  Golemagg   11988  (845.0, -1037.0, -193.9)   14.4 yd outside; nothing alive after him except Majordomo's
--                        room (116 yd); his own pulls 30 and 31 (dead by his kill) 19.5 and 12.9 yd. 17.0 yd from
--                        the designer's (832, -1026).
--   9  Ragnaros   reach  (835.0, -775.0, -225.5)    56.1 yd from him, 30.4 yd from pull 33's patrol path 566600 at
--                        its nearest segment (the mid-ring point of the handoff, (852, -774), is 13.4 yd from it)
--                        and 17.0 yd from that point; 9 yd or more from lava; nothing else within 99 yd. It lies
--                        inside his 95 yd arena circle (the ruling puts the checkpoint near him); see the report's
--                        designer question for the spot outside the circle.
-- Known cost (playtest note): a death in Magmadar's, Sulfuron's or Golemagg's own pull area before that boss is dead
-- respawns at the previous kill's spot or the entrance; a spot sits 9 to 13 yd from its own boss's pulls, which are
-- dead when the boss is. The Ragnaros spot becomes active only when a living member comes within 10 yd of it, so a
-- wipe on the walk to Ragnaros respawns at Golemagg's spot until then. It waits for Majordomo too: with the module's
-- default DungeonCheckpoint.ReachAfterBoss = "409:9:8" nobody can reach order 9 before the instance's slot 8 is DONE.
-- DRAFT: applied by hand at the deploy with its `updates` row (state MODULE, upper-case sha1); never edited after.
-- Re-runnable (DELETE + INSERT of these rows; map 409 keeps its entrance row, creature entry 0 and location index 0).
DELETE FROM `dungeon_checkpoint_location` WHERE `map_id` = 409 AND (`creature_entry` <> 0 OR `location_index` > 0);
INSERT INTO `dungeon_checkpoint_location` (`map_id`, `creature_entry`, `location_index`, `checkpoint_order`,
    `position_x`, `position_y`, `position_z`, `orientation`, `reach_radius`, `reach_advances`, `comment`) VALUES
(409, 12118, 0, 1, 1083.0, -963.0, -179.5, 3.61, 0, 0,
    'Molten Core - after Lucifron'),
(409, 11982, 0, 2, 1093.0, -1005.0, -187.27, 1.87, 0, 0,
    'Molten Core - after Magmadar'),
(409, 12259, 0, 3, 841.0, -545.0, -201.06, 2.8, 0, 0,
    'Molten Core - after Gehennas'),
(409, 12057, 0, 4, 697.0, -555.0, -212.33, 4.44, 0, 0,
    'Molten Core - after Garr'),
(409, 12264, 0, 5, 635.0, -785.0, -208.3, 5.15, 0, 0,
    'Molten Core - after Shazzrah'),
(409, 12056, 0, 6, 709.0, -1021.0, -182.82, 4.22, 0, 0,
    'Molten Core - after Baron Geddon'),
(409, 12098, 0, 7, 635.0, -1139.0, -198.9, 0.45, 0, 0,
    'Molten Core - after Sulfuron Harbinger'),
(409, 11988, 0, 8, 845.0, -1037.0, -193.89, 3.95, 0, 0,
    'Molten Core - after Golemagg the Incinerator'),
(409, 0, 1, 9, 835.0, -775.0, -225.53, 4.77, 10, 1,
    'Molten Core - Ragnaros, the ring approach (reached, advances)');
