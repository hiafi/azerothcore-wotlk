-- Razorfen Kraul gear (the 44 list items): the one shape the item files need
-- (docs/dungeons/razorfen-kraul-rework.md "Loot", dungeon-loot-vanilla.md "Razorfen Kraul": Crone's Bloodsoaked
-- Leggings carry three secondaries, Mastery, Cooldown Haste and Crit, and the catalog has no Even trio with that set).
--
-- Shape (modeled exactly on the existing three-stat rows: dist 4 "Even", the stat order follows the name, no
-- item_shape_rule, like Crit/Haste/Mastery 42 and the Dire Maul trios 105-107):
--   109  Crit/Mastery/CDH     kind 1  stats 32 (Crit), 22 (Mastery), 24 (Cooldown Haste)   no rule (dist 4;
--                                     Crone's Bloodsoaked Leggings)
-- Re-runnable: DELETE then INSERT on the id.
--
DELETE FROM `item_shape` WHERE `shape_id` IN (109);
INSERT INTO `item_shape` (`shape_id`, `name`, `kind`, `dist_id`) VALUES
(109, 'Crit/Mastery/CDH', 1, 4);

DELETE FROM `item_shape_stat` WHERE `shape_id` IN (109);
INSERT INTO `item_shape_stat` (`shape_id`, `rank`, `stat_type`) VALUES
(109, 1, 32),  -- Crit
(109, 2, 22),  -- Mastery
(109, 3, 24);  -- Cooldown Haste
