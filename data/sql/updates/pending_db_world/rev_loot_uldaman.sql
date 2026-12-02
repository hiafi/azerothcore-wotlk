-- Uldaman build WP-L-1: the loot the DSL cannot declare (apps/dbc-tools' loot DSL writes creature list groups and
-- row cuts only; the eight creature lists, Archaedas's hard mode group and Eric's and Olaf's emptied group 1 are
-- apps/dbc-tools source/items/uldaman_loot.py). Handoff s7 #29 A; docs/dungeons/uldaman-rework.md "Loot".

-- The Stone Keepers' list is a chest's: the four Keepers share one entry (4857), so a list on their body would drop
-- four times (s7 #29 A). Their bodies keep the stones, the shared trash rares, the references, lootid and gold. The
-- chest is D8's gameobject 301400 on normal (rev_stone_keepers_uldaman.sql: Data1 is the GO's own id) at the Normal
-- tier and 301401 on heroic at the Heroic tier; the instance places the entry of the map's difficulty when the fourth
-- Keeper dies and again after a reload until it is emptied. One equal-chance group: one item per looted chest.
-- gameobject_loot_template is keyed (Entry, Item): every item once per chest. No gold (the template's addon row).
DELETE FROM `gameobject_loot_template` WHERE `Entry` IN (301400, 301401);
INSERT INTO `gameobject_loot_template` (`Entry`, `Item`, `Reference`, `Chance`, `QuestRequired`, `LootMode`,
    `GroupId`, `MinCount`, `MaxCount`, `Comment`) VALUES
(301400, 75192, 0, 0, 0, 1, 1, 1, 1, 'Coffer of the Keepers - Breastplate of the Restless Ring (Normal)'),
(301400, 75197, 0, 0, 0, 1, 1, 1, 1, 'Coffer of the Keepers - Granite-shell Bracers (Normal)'),
(301400, 75202, 0, 0, 0, 1, 1, 1, 1, 'Coffer of the Keepers - Fault Line Sash (Normal)'),
(301400, 75207, 0, 0, 0, 1, 1, 1, 1, 'Coffer of the Keepers - Keeper-trod Sabatons (Normal)'),
(301400, 75212, 0, 0, 0, 1, 1, 1, 1, 'Coffer of the Keepers - Idol of the Inheritance (Normal)'),
(301401, 75193, 0, 0, 0, 1, 1, 1, 1, 'Coffer of the Keepers (heroic) - Breastplate of the Restless Ring (Heroic)'),
(301401, 75198, 0, 0, 0, 1, 1, 1, 1, 'Coffer of the Keepers (heroic) - Granite-shell Bracers (Heroic)'),
(301401, 75203, 0, 0, 0, 1, 1, 1, 1, 'Coffer of the Keepers (heroic) - Fault Line Sash (Heroic)'),
(301401, 75208, 0, 0, 0, 1, 1, 1, 1, 'Coffer of the Keepers (heroic) - Keeper-trod Sabatons (Heroic)'),
(301401, 75213, 0, 0, 0, 1, 1, 1, 1, 'Coffer of the Keepers (heroic) - Idol of the Inheritance (Heroic)');
