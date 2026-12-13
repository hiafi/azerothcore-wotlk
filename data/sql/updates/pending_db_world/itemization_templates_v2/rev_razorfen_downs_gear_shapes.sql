-- Razorfen Downs gear (the 31 list items): the one shape the item files need
-- (docs/dungeons/razorfen-downs-rework.md "Loot", dungeon-loot-vanilla.md "Razorfen Downs": Carapace of Tuten'kash
-- carries Strength with Dodge, Mastery and Versatility, and the catalog has no Even trio with that set).
--
-- Shape (modeled exactly on the existing three-stat rows: dist 4 "Even", the stat order follows the name, no
-- item_shape_rule, like Haste/CDH/Versatility 110 and Crit/Mastery/CDH 109):
--   111  Dodge/Mastery/Versatility  kind 1  stats 13 (Dodge), 22 (Mastery), 23 (Versatility)   no rule (dist 4;
--                                   Carapace of Tuten'kash)
-- Re-runnable: DELETE then INSERT on the id.
--
DELETE FROM `item_shape` WHERE `shape_id` IN (111);
INSERT INTO `item_shape` (`shape_id`, `name`, `kind`, `dist_id`) VALUES
(111, 'Dodge/Mastery/Versatility', 1, 4);

DELETE FROM `item_shape_stat` WHERE `shape_id` IN (111);
INSERT INTO `item_shape_stat` (`shape_id`, `rank`, `stat_type`) VALUES
(111, 1, 13),  -- Dodge
(111, 2, 22),  -- Mastery
(111, 3, 23);  -- Versatility
