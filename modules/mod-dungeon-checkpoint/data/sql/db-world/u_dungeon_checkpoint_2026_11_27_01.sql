-- "Reached only" spots that advance the checkpoint (Uldaman build WP-CP, user ruling 2026-11-27 Q1 B). A row with
-- reach_advances = 1 and reach_radius > 0 moves the instance's checkpoint to its checkpoint_order the first time a
-- living member of the instance comes within reach_radius of it, the way a boss kill does for a boss row (never back
-- to a lower order). 0, the default, keeps every existing row exactly as it was: a reached-only spot stays a respawn
-- candidate only.
-- Uldaman's two such rows stand in for the "Altar of the Keepers" checkpoint (s7 #20 A), whose Stone Keepers carry a
-- spell credit the module cannot see (u_dungeon_checkpoint_2026_11_27_00.sql): the top of the Keepers' hall inside
-- the West Temple Door (location index 4, order 3; user decision 5 A, F-2e), so a group that wipes on the Stone
-- Keepers respawns in the hall's doorway, and the top of the descent past the Keepers' east door (location index 3,
-- order 4), reachable only once the trial is DONE, so a group that dies at Archaedas respawns there. Neither is
-- Galgann's cave mouth (order 2), where a full clear respawned before.
-- Run after _2026_11_27_00.sql (its DELETE + INSERT does not name this column, so re-running _00 resets the flag:
-- re-run this file after it). Re-runnable: the column is added only when information_schema does not list it yet
-- (the pattern of u_dungeon_checkpoint_2026_11_17_01.sql; MySQL 8.4 has no ADD COLUMN IF NOT EXISTS).
DROP PROCEDURE IF EXISTS `dc_add_reach_advances`;
DELIMITER //
CREATE PROCEDURE `dc_add_reach_advances`()
BEGIN
IF NOT EXISTS (SELECT 1 FROM `information_schema`.`COLUMNS` WHERE `TABLE_SCHEMA` = DATABASE()
    AND `TABLE_NAME` = 'dungeon_checkpoint_location' AND `COLUMN_NAME` = 'reach_advances') THEN
    ALTER TABLE `dungeon_checkpoint_location` ADD COLUMN `reach_advances` TINYINT UNSIGNED NOT NULL DEFAULT 0
        COMMENT '1 = reaching this reach_radius spot advances the checkpoint to its order, 0 = a candidate only'
        AFTER `reach_radius`;
END IF;
END //
DELIMITER ;
CALL `dc_add_reach_advances`();
DROP PROCEDURE `dc_add_reach_advances`;

UPDATE `dungeon_checkpoint_location` SET `reach_advances` = 1
    WHERE `map_id` = 70 AND `creature_entry` = 0 AND `location_index` IN (3, 4);
