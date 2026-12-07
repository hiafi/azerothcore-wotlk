-- Stormwind Stockade gear (the 34 list items): the one shape the item file needs
-- (docs/dungeons/stormwind-stockade-rework.md "Loot", dungeon-loot-vanilla.md "Stormwind Stockade": Thredd's Last Smoke
-- Bomb is a tank trinket with Parry and Mastery and no primary stat).
--
-- Shape (modeled exactly on the rule-free Even pairs, Parry/Versatility (Any) 83 and Dodge/Mastery (Any) 89: dist 2,
-- no rule, so it also takes the Null primary; the stock Parry/Mastery 76 needs a Strength primary):
--   104  Parry/Mastery (Any)  kind 1  stats 14 (Parry), 22 (Mastery)   no rule (dist 2; Thredd's Last Smoke Bomb)
-- Re-runnable: DELETE then INSERT on the id.
--
DELETE FROM `item_shape` WHERE `shape_id` = 104;
INSERT INTO `item_shape` (`shape_id`, `name`, `kind`, `dist_id`) VALUES
(104, 'Parry/Mastery (Any)', 1, 2);

DELETE FROM `item_shape_stat` WHERE `shape_id` = 104;
INSERT INTO `item_shape_stat` (`shape_id`, `rank`, `stat_type`) VALUES
(104, 1, 14),  -- Parry
(104, 2, 22);  -- Mastery
