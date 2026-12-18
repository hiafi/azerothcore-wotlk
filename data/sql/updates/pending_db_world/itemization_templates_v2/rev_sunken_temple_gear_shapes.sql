-- Sunken Temple gear (the 51 list items): the two shapes the item files need
-- (docs/dungeons/sunken-temple-rework.md "Loot": Warrior's Embrace carries Dodge, Parry and Versatility with Strength,
-- and Dragon's Call carries Haste, Versatility and Proc Chance with Strength; the catalog has no Even trio with either
-- set; G29 A).
--
-- Shapes (modeled exactly on the existing three-stat rows: dist 4 "Even", the stat order follows the name, no
-- item_shape_rule, like Dodge/Mastery/Versatility 111 and Haste/CDH/Versatility 110):
--   112  Dodge/Parry/Versatility   kind 1  stats 13 (Dodge), 14 (Parry), 23 (Versatility)   no rule (dist 4;
--                                  Warrior's Embrace)
--   113  Haste/Versatility/Proc    kind 1  stats 36 (Haste), 23 (Versatility), 33 (Proc Chance)   no rule (dist 4;
--                                  Dragon's Call)
-- Re-runnable: DELETE then INSERT on the ids.
--
DELETE FROM `item_shape` WHERE `shape_id` IN (112, 113);
INSERT INTO `item_shape` (`shape_id`, `name`, `kind`, `dist_id`) VALUES
(112, 'Dodge/Parry/Versatility', 1, 4),
(113, 'Haste/Versatility/Proc', 1, 4);

DELETE FROM `item_shape_stat` WHERE `shape_id` IN (112, 113);
INSERT INTO `item_shape_stat` (`shape_id`, `rank`, `stat_type`) VALUES
(112, 1, 13),  -- Dodge
(112, 2, 14),  -- Parry
(112, 3, 23),  -- Versatility
(113, 1, 36),  -- Haste
(113, 2, 23),  -- Versatility
(113, 3, 33);  -- Proc Chance
