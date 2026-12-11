-- Razorfen Kraul build WP-L: the loot the DSL cannot declare (apps/dbc-tools' loot DSL writes creature list groups, row
-- cuts and heroic copies only, never a quest-required row; the nine lists, the hard mode group, the trigger vial, the
-- Thornspike cut and every heroic copy are apps/dbc-tools source/items/razorfen_kraul_loot.py). Handoff section 7
-- #36 A; docs/dungeons/razorfen-kraul-rework.md "Loot" and quest 1109 Going, Going, Guano! (ruling 38).

-- Kraul Guano (5801): the Blind Hunter's creature_questitem row lists it, but his live loot table never held it (the
-- Kraul Bat 4538 and the Greater Kraul Bat 4539 carry it at 80% quest required, group 0). One, 100% quest required,
-- ungrouped, as Razorflank's Heart and Medallion are on Charlga: a quest objective, never a gear drop. Live SELECT
-- 2026-12-10: group 0 of 4425 holds the cloth and food rows, no 5801. The heroic body's lootid (a prediction until the
-- write run) copies group 0 whole at the write run, this row included, so no heroic row is written here.
DELETE FROM `creature_loot_template` WHERE `Entry` = 4425 AND `Item` = 5801;
INSERT INTO `creature_loot_template` (`Entry`, `Item`, `Reference`, `Chance`, `QuestRequired`, `LootMode`, `GroupId`,
    `MinCount`, `MaxCount`, `Comment`) VALUES
(4425, 5801, 0, 100, 1, 1, 0, 1, 1, 'Blind Hunter - Kraul Guano (Going, Going, Guano!)');
