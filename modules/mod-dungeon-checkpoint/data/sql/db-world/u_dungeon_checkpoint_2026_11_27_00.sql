-- Uldaman: the section 2 and 3 starts, the top of the descent and two boss checkpoints (Uldaman build WP-S0, handoff
-- section 7 #20 A, user ruling 2026-11-26). Ghosts release to the Badlands (no graveyard inside) and the map has one
-- entrance row (location index 0, u_dungeon_checkpoint_2026_10_11_01.sql): Ironaya's chamber is 358 yd of walking
-- from the front landing, Archaedas about 1,000 [navmesh estimate].
--   1. The back-door landing (area trigger 902's target, Finder 323's start): an entrance-type row, "reached only"
--      (reach_radius 25): a Finder section 2 group is teleported onto it, so it counts as reached at once. Like rows 2
--      and 3 it is order 0: used only until the first kill credit below (Ironaya or Galgann) advances the checkpoint.
--   2. The West Temple Door's spot (Finder 324's start, s7 #16 A): reached only (25 yd), the same way.
--   3. The top of the descent past the Keepers' east door 124367 (reached only, 10 yd): the door opens only when the
--      Stone Keepers' trial is DONE. The ruling's "Altar of the Keepers" boss row cannot exist (the module counts kill
--      credits only; 1115 is a spell credit on four bodies of one entry), and this row stands in for it ONLY while the
--      instance's checkpoint is still at order 0, that is, no kill credit of 7228 or 7291 yet: a Finder section 3
--      group (Finder 324, which starts at row 2). The module only uses rows of the state's current order
--      (DungeonCheckpointMgr::GetRespawnLocation), so a full clear, already at order 2 here (Galgann dead, the
--      stock path), never uses it and respawns at row 5 (Galgann's cave mouth, about 500 yd of walking). A real
--      Altar checkpoint for those needs a module change (R-1-FW designer question 1, second half). The Stone
--      Steward 28365's patrol passes here (it stays, s7 #19 A).
--   4. Ironaya (7228, kill credit 549): once she is dead, deaths respawn in the Keystone hall (where the stock event
--      walked her), on the way to the Sentinel; never in her chamber's fight.
--   5. Galgann Firehammer (7291, kill credit 552): once he is dead, deaths respawn at his cave's mouth.
-- Every spot is [navmesh estimate] (confirm with .gps at the playtest). The header's kCheckpointSection2,
-- kCheckpointSection3, kCheckpointStartReachYd, kCheckpointDescent, kCheckpointDescentReachYd, kCheckpointIronaya and
-- kCheckpointGalgann (modules/mod-dungeon-bosses src/Uldaman/UldamanRework.h) name the same spots (pinned by
-- apps/dbc-tools lib/test_uldaman_npcs.py).
-- DRAFT: applied by hand at the deploy with its `updates` row (state MODULE, upper-case sha1); never edited after.
-- Re-runnable (DELETE + INSERT of these five rows; map 70 has no other row past location index 0).
DELETE FROM `dungeon_checkpoint_location` WHERE `map_id` = 70 AND `creature_entry` = 0 AND `location_index` > 0;
INSERT INTO `dungeon_checkpoint_location` (`map_id`, `creature_entry`, `location_index`, `checkpoint_order`,
    `position_x`, `position_y`, `position_z`, `orientation`, `reach_radius`, `comment`) VALUES
(70, 0, 1, 0, -214.02, 383.607, -38.769, 0.5, 25,
    'Uldaman - the back door (areatrigger_teleport 902, Finder 323; reached only)'),
(70, 0, 2, 0, 50.04, 247.25, -26.52, 0.2, 25,
    'Uldaman - the West Temple Door (Finder 324; reached only)'),
(70, 0, 3, 0, 158.1, 277.1, -26.33, 5.13, 10,
    'Uldaman - the top of the descent past the Keepers'' door (reached only)');
DELETE FROM `dungeon_checkpoint_location` WHERE `map_id` = 70 AND `creature_entry` IN (7228, 7291);
INSERT INTO `dungeon_checkpoint_location` (`map_id`, `creature_entry`, `location_index`, `checkpoint_order`,
    `position_x`, `position_y`, `position_z`, `orientation`, `reach_radius`, `comment`) VALUES
(70, 7228, 0, 1, -232.94, 245.96, -49.17, 1.57, 0,
    'Uldaman - after Ironaya (the Keystone hall)'),
(70, 7291, 0, 2, 0.0, 386.0, -45.8, 1.57, 0,
    'Uldaman - after Galgann Firehammer (his cave''s mouth)');
