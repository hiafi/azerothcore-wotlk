-- Dire Maul gear (the 117 list items): the four shapes the item files need
-- (docs/dungeons/dire-maul-rework.md "Loot", dungeon-loot-vanilla.md "Dire Maul": four items carry three secondaries
-- with no Even trio in the catalogue, and Distracting Dagger is an Agility dagger with Parry and Proc Chance, while
-- every Parry shape but 83, 98 and 104 needs a Strength primary).
--
-- Shapes (modeled exactly on the existing secondary rows: dist 4 "Even" for three stats, dist 2 for a pair, the stat
-- order follows the name; all four carry no item_shape_rule, like Crit/Haste/Mastery 42 and Parry/Mastery (Any) 104):
--   105  Crit/Haste/CDH       kind 1  stats 32 (Crit), 36 (Haste), 24 (Cooldown Haste)   no rule (dist 4;
--                                     Quel'dorei Channeling Rod)
--   106  Crit/Haste/Proc      kind 1  stats 32 (Crit), 36 (Haste), 33 (Proc Chance)      no rule (dist 4;
--                                     Barbarous Blade, Leggings of Destruction)
--   107  Crit/Mastery/Proc    kind 1  stats 32 (Crit), 22 (Mastery), 33 (Proc Chance)    no rule (dist 4;
--                                     Treant's Bane; 68 is a Proc lead shape, not an Even one)
--   108  Parry/Proc (Any)     kind 1  stats 14 (Parry), 33 (Proc Chance)                 no rule (dist 2, so it also
--                                     takes the Null primary; Distracting Dagger. Parry/Proc 77 needs Strength)
-- Re-runnable: DELETE then INSERT on the ids.
--
DELETE FROM `item_shape` WHERE `shape_id` IN (105, 106, 107, 108);
INSERT INTO `item_shape` (`shape_id`, `name`, `kind`, `dist_id`) VALUES
(105, 'Crit/Haste/CDH', 1, 4),
(106, 'Crit/Haste/Proc', 1, 4),
(107, 'Crit/Mastery/Proc', 1, 4),
(108, 'Parry/Proc (Any)', 1, 2);

DELETE FROM `item_shape_stat` WHERE `shape_id` IN (105, 106, 107, 108);
INSERT INTO `item_shape_stat` (`shape_id`, `rank`, `stat_type`) VALUES
(105, 1, 32),  -- Crit
(105, 2, 36),  -- Haste
(105, 3, 24),  -- Cooldown Haste
(106, 1, 32),  -- Crit
(106, 2, 36),  -- Haste
(106, 3, 33),  -- Proc Chance
(107, 1, 32),  -- Crit
(107, 2, 22),  -- Mastery
(107, 3, 33),  -- Proc Chance
(108, 1, 14),  -- Parry
(108, 2, 33);  -- Proc Chance
