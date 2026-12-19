-- Sunken Temple build WP-L: the loot row the dbc-tools loot DSL cannot declare (a quest drop is a group 0 row with
-- QuestRequired; the lists, chance rows, hard mode groups, pools and pool deletions are apps/dbc-tools
-- source/items/sunken_temple_loot.py).
--
-- The Head of Jammal'an (item 6212, quest 1446 "Jammal'an the Prophet", 100%, quest required) is a stock row of
-- Jammal'an's table (5710) only. The pair is one fight with credit and loot at the SECOND death (STAGE-D4 rule 149:
-- the first corpse is loot mode 0 and empty), and either body may die second, so Ogom (5711) carries the Head too. The
-- heroic copy of group 0 follows from the replay (lib/loot_tables.py derive_heroic_copies); the Fetish of Hakkar
-- (80%, quest required) is on both bodies already.
DELETE FROM `creature_loot_template` WHERE `Entry` = 5711 AND `Item` = 6212;
INSERT INTO `creature_loot_template` (`Entry`, `Item`, `Reference`, `Chance`, `QuestRequired`, `LootMode`, `GroupId`,
    `MinCount`, `MaxCount`, `Comment`) VALUES
(5711, 6212, 0, 100, 1, 1, 0, 1, 1, 'Ogom the Wretched - Head of Jammal''an');
