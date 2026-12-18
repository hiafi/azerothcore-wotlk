-- Maraudon dungeon quests (the quests WP, Q; docs/dungeons/maraudon-rework.md "Dungeon quests", Rewards): the one shape
-- the quest reward items need. Shroud of Riven Stone, Corruption of Earth and Seed's tank cloak, carries Dodge and
-- Parry and no primary stat, and the stock Dodge/Parry 62 needs a Strength primary.
--
-- Shape (modeled exactly on the rule-free Even pairs, Parry/Versatility (Any) 83 and Parry/Mastery (Any) 104: dist 2,
-- no rule, so it also takes the Null primary):
--   112  Dodge/Parry (Any)  kind 1  stats 13 (Dodge), 14 (Parry)   no rule (dist 2; Shroud of Riven Stone)
-- Re-runnable: DELETE then INSERT on the id.
--
DELETE FROM `item_shape` WHERE `shape_id` = 112;
INSERT INTO `item_shape` (`shape_id`, `name`, `kind`, `dist_id`) VALUES
(112, 'Dodge/Parry (Any)', 1, 2);

DELETE FROM `item_shape_stat` WHERE `shape_id` = 112;
INSERT INTO `item_shape_stat` (`shape_id`, `rank`, `stat_type`) VALUES
(112, 1, 13),  -- Dodge
(112, 2, 14);  -- Parry
