-- Blackfathom Deeps gear (the 46 list items): the one shape the item files need
-- (docs/dungeons/blackfathom-deeps-rework.md "Loot", dungeon-loot-vanilla.md "Blackfathom Deeps": Oracle's Tidewrap
-- carries Spirit with Haste, Cooldown Haste and Versatility, and the catalog has no Even trio with that set).
--
-- Shape (modeled exactly on the existing three-stat rows: dist 4 "Even", the stat order follows the name, no
-- item_shape_rule, like Crit/Haste/Versatility 44 and Crit/Mastery/CDH 109):
--   110  Haste/CDH/Versatility  kind 1  stats 36 (Haste), 24 (Cooldown Haste), 23 (Versatility)   no rule (dist 4;
--                                       Oracle's Tidewrap)
-- Re-runnable: DELETE then INSERT on the id.
--
DELETE FROM `item_shape` WHERE `shape_id` IN (110);
INSERT INTO `item_shape` (`shape_id`, `name`, `kind`, `dist_id`) VALUES
(110, 'Haste/CDH/Versatility', 1, 4);

DELETE FROM `item_shape_stat` WHERE `shape_id` IN (110);
INSERT INTO `item_shape_stat` (`shape_id`, `rank`, `stat_type`) VALUES
(110, 1, 36),  -- Haste
(110, 2, 24),  -- Cooldown Haste
(110, 3, 23);  -- Versatility
