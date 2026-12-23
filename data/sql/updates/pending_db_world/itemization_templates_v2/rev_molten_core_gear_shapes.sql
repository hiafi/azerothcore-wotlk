-- Molten Core gear (the 86 list items): the three shapes the item files need
-- (docs/dungeons/molten-core-rework.md "Loot": Band of Accuria carries Crit, Versatility and Proc Chance, Band of
-- Sulfuras carries Versatility, Mastery and Cooldown Haste, and Purging Flame Signet carries Haste, Cooldown Haste and
-- Proc Chance; the catalog has no Even trio with any of the three sets; molten-core-gear HANDOFF G9 A, Q9 A).
--
-- Shapes (modeled exactly on the existing three-stat rows: dist 4 "Even", the stat order follows the name, no
-- item_shape_rule, like Haste/CDH/Versatility 110 and Haste/Versatility/Proc 113):
--   114  Crit/Versatility/Proc     kind 1  stats 32 (Crit), 23 (Versatility), 33 (Proc Chance)   no rule (dist 4;
--                                  Band of Accuria)
--   115  Versatility/Mastery/CDH   kind 1  stats 23 (Versatility), 22 (Mastery), 24 (Cooldown Haste)   no rule
--                                  (dist 4; Band of Sulfuras)
--   116  Haste/CDH/Proc            kind 1  stats 36 (Haste), 24 (Cooldown Haste), 33 (Proc Chance)   no rule (dist 4;
--                                  Purging Flame Signet)
-- Re-runnable: DELETE then INSERT on the ids.
--
DELETE FROM `item_shape` WHERE `shape_id` IN (114, 115, 116);
INSERT INTO `item_shape` (`shape_id`, `name`, `kind`, `dist_id`) VALUES
(114, 'Crit/Versatility/Proc', 1, 4),
(115, 'Versatility/Mastery/CDH', 1, 4),
(116, 'Haste/CDH/Proc', 1, 4);

DELETE FROM `item_shape_stat` WHERE `shape_id` IN (114, 115, 116);
INSERT INTO `item_shape_stat` (`shape_id`, `rank`, `stat_type`) VALUES
(114, 1, 32),  -- Crit
(114, 2, 23),  -- Versatility
(114, 3, 33),  -- Proc Chance
(115, 1, 23),  -- Versatility
(115, 2, 22),  -- Mastery
(115, 3, 24),  -- Cooldown Haste
(116, 1, 36),  -- Haste
(116, 2, 24),  -- Cooldown Haste
(116, 3, 33);  -- Proc Chance
