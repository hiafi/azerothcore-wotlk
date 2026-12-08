-- Dire Maul build WP-L: the loot the DSL cannot declare (apps/dbc-tools' loot DSL writes creature list groups, row
-- cuts and reference pools only; the fifteen creature lists, their heroic copies, the cut stock rows and every pool
-- named below are apps/dbc-tools source/items/dire_maul_loot.py). Handoff section 7 #34 A, gear hand-off 4;
-- docs/dungeons/dire-maul-rework.md "Loot" (hub rulings 60, 108, 115, 116, 120, 122).
--
-- None of these rows names a minted item id (the gear and the build ship in one write run, which mints them): every
-- list a chest carries is a `reference_loot_template` pool of the `loot_reference` block (1700960-1700974, declared by
-- `loot_pool()`), and a row here is a grouped reference row into it (Item = Reference = the pool, Chance 0, MinCount =
-- MaxCount = 1, GroupId >= 1: in this core an equal-chance member of its group; the pool rolls once).
-- gameobject_loot_template is keyed (Entry, Item): every pool and item appears once per chest (BRD LESSONS section 5).

-- The heroic yield chests. A chest entry is one loot table, so the Heroic tier needs entries of its own (the Uldaman
-- Keepers' 301400 / 301401): S0's yield chests 301490-301494 are the Normal ones, these five the Heroic ones (the
-- shape of rev_1796649619562447529.sql: a consumable chest, lock 57, its own entry as the lootid), placed by the
-- instance when the map is heroic (the report's shared-file request). Upsert: gameobject_template rows are never
-- deleted.
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301520, 3, 41, 'Guard Mol''dar''s Strongbox', '', '', '', 1, 57, 301520, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1,
    0, 0, 0, 0, 0, 0, 0, 0, '', '', 0),
(301521, 3, 41, 'Stomper Kreeg''s Strongbox', '', '', '', 1, 57, 301521, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1,
    0, 0, 0, 0, 0, 0, 0, 0, '', '', 0),
(301522, 3, 41, 'Guard Fengus''s Strongbox', '', '', '', 1, 57, 301522, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1,
    0, 0, 0, 0, 0, 0, 0, 0, '', '', 0),
(301523, 3, 41, 'Guard Slip''kik''s Strongbox', '', '', '', 1, 57, 301523, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1,
    0, 0, 0, 0, 0, 0, 0, 0, '', '', 0),
(301524, 3, 41, 'Captain Kromcrush''s Strongbox', '', '', '', 1, 57, 301524, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1,
    0, 0, 0, 0, 0, 0, 0, 0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `Data0` = VALUES(`Data0`), `Data1` = VALUES(`Data1`), `Data3` = VALUES(`Data3`),
    `Data11` = VALUES(`Data11`), `Data15` = VALUES(`Data15`), `AIName` = VALUES(`AIName`),
    `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` IN (301520, 301521, 301522, 301523, 301524);
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301520, 0, 0, 0, 0, 0, 0, 0, 0),
(301521, 0, 0, 0, 0, 0, 0, 0, 0),
(301522, 0, 0, 0, 0, 0, 0, 0, 0),
(301523, 0, 0, 0, 0, 0, 0, 0, 0),
(301524, 0, 0, 0, 0, 0, 0, 0, 0);

-- The yield chests (a henchman beaten his own way leaves his list at his feet; the favor, credit and buffs are the
-- instance's): one of his list at the chest's tier and the keys his corpse holds, so a yield loses nothing a kill
-- gives.
--   - Mol'dar: the Inner Door Key (100%, the Inner Door of the North walk) and the Shackle Key (13%, Free Knot!);
--   - Fengus, Slip'kik, Kromcrush: the Shackle Key 13% ("a guard who yields drops his Shackle Key chance in his
--     chest"); Fengus's Courtyard Key stays in his stock chest 179516;
--   - Kreeg's corpse holds no key: his chest is his list alone.
-- Normal: 301490 Mol'dar, 301491 Kreeg, 301492 Fengus, 301493 Slip'kik, 301494 Kromcrush (pools 1700960, 62, 64, 66,
-- 68, the Normal tier); Heroic: 301520-301524 (pools 1700961, 63, 65, 67, 69, the Heroic tier). Stock gold is not
-- carried (a yield pays no money).
DELETE FROM `gameobject_loot_template` WHERE `Entry` BETWEEN 301490 AND 301494;
DELETE FROM `gameobject_loot_template` WHERE `Entry` BETWEEN 301520 AND 301524;
INSERT INTO `gameobject_loot_template` (`Entry`, `Item`, `Reference`, `Chance`, `QuestRequired`, `LootMode`,
    `GroupId`, `MinCount`, `MaxCount`, `Comment`) VALUES
(301490, 1700960, 1700960, 0, 0, 1, 1, 1, 1, 'Guard Mol''dar''s Strongbox - one of his list (Normal)'),
(301490, 18268, 0, 100, 0, 1, 0, 1, 1, 'Guard Mol''dar''s Strongbox - Gordok Inner Door Key'),
(301490, 18250, 0, 13, 0, 1, 0, 1, 1, 'Guard Mol''dar''s Strongbox - Gordok Shackle Key'),
(301491, 1700962, 1700962, 0, 0, 1, 1, 1, 1, 'Stomper Kreeg''s Strongbox - one of his list (Normal)'),
(301492, 1700964, 1700964, 0, 0, 1, 1, 1, 1, 'Guard Fengus''s Strongbox - one of his list (Normal)'),
(301492, 18250, 0, 13, 0, 1, 0, 1, 1, 'Guard Fengus''s Strongbox - Gordok Shackle Key'),
(301493, 1700966, 1700966, 0, 0, 1, 1, 1, 1, 'Guard Slip''kik''s Strongbox - one of his list (Normal)'),
(301493, 18250, 0, 13, 0, 1, 0, 1, 1, 'Guard Slip''kik''s Strongbox - Gordok Shackle Key'),
(301494, 1700968, 1700968, 0, 0, 1, 1, 1, 1, 'Captain Kromcrush''s Strongbox - one of his list (Normal)'),
(301494, 18250, 0, 13, 0, 1, 0, 1, 1, 'Captain Kromcrush''s Strongbox - Gordok Shackle Key'),
(301520, 1700961, 1700961, 0, 0, 1, 1, 1, 1, 'Guard Mol''dar''s Strongbox - one of his list (Heroic)'),
(301520, 18268, 0, 100, 0, 1, 0, 1, 1, 'Guard Mol''dar''s Strongbox - Gordok Inner Door Key'),
(301520, 18250, 0, 13, 0, 1, 0, 1, 1, 'Guard Mol''dar''s Strongbox - Gordok Shackle Key'),
(301521, 1700963, 1700963, 0, 0, 1, 1, 1, 1, 'Stomper Kreeg''s Strongbox - one of his list (Heroic)'),
(301522, 1700965, 1700965, 0, 0, 1, 1, 1, 1, 'Guard Fengus''s Strongbox - one of his list (Heroic)'),
(301522, 18250, 0, 13, 0, 1, 0, 1, 1, 'Guard Fengus''s Strongbox - Gordok Shackle Key'),
(301523, 1700967, 1700967, 0, 0, 1, 1, 1, 1, 'Guard Slip''kik''s Strongbox - one of his list (Heroic)'),
(301523, 18250, 0, 13, 0, 1, 0, 1, 1, 'Guard Slip''kik''s Strongbox - Gordok Shackle Key'),
(301524, 1700969, 1700969, 0, 0, 1, 1, 1, 1, 'Captain Kromcrush''s Strongbox - one of his list (Heroic)'),
(301524, 18250, 0, 13, 0, 1, 0, 1, 1, 'Captain Kromcrush''s Strongbox - Gordok Shackle Key');

-- The three hard mode chests (heroic only, handoff section 7 #34 A: one hard mode item in a chest at each hard mode
-- kill, placed by the instance at the end boss's body): one of the three hard mode items at the Heroic Hard Mode
-- tier. The bosses' corpses carry no hard mode group (a second item would be a double).
DELETE FROM `gameobject_loot_template` WHERE `Entry` IN (301495, 301496, 301497);
INSERT INTO `gameobject_loot_template` (`Entry`, `Item`, `Reference`, `Chance`, `QuestRequired`, `LootMode`,
    `GroupId`, `MinCount`, `MaxCount`, `Comment`) VALUES
(301495, 1700971, 1700971, 0, 0, 1, 1, 1, 1, 'Cache of the Nightmare Grove - one of Alzzin''s three hard mode items'),
(301496, 1700972, 1700972, 0, 0, 1, 1, 1, 1, 'Cache of the Chained - one of Immol''thar''s three hard mode items'),
(301497, 1700973, 1700973, 0, 0, 1, 1, 1, 1, 'Cache of Da Court - one of King Gordok''s three hard mode items');

-- The Gordok Tribute (stock GO 179564, loot 16577; placed by the instance only at the Da Court kill, hub rulings 116
-- and 122, with every loot mode bit 0x3F, which these LootMode 1 rows pass). Two list items: group 2 one of King
-- Gordok's list (Heroic tier, pool 1700970), group 3 one of the five henchmen's lists (the five Heroic pools of the
-- yield chests: a henchman at random, then one of his items). No hard mode item: the King's hard mode item drops from
-- the Cache of Da Court (301497) only (user R8 A, 2026-12-07).
-- The stock consumables stay as they were: Morning Glory Dew and Roasted Quail (100%, 15 to 20) and the group of
-- three explicit chances (Major Mana Potion 9.9%, Major Healing Potion 8.2%, Schematic: Major Recombobulator 3.5%,
-- the stock rows). The 11 stock gear rows and the five per-bit reference rows of 12007 (the henchman-count shifts
-- the counter bug broke) go with the pool, which had no other user; the stock gear is on the henchmen's and the
-- King's lists (ruling 120). The stock rows read 2026-12-07 (live SELECT).
DELETE FROM `gameobject_loot_template` WHERE `Entry` = 16577;
INSERT INTO `gameobject_loot_template` (`Entry`, `Item`, `Reference`, `Chance`, `QuestRequired`, `LootMode`,
    `GroupId`, `MinCount`, `MaxCount`, `Comment`) VALUES
(16577, 8766, 0, 100, 0, 1, 0, 15, 20, 'Gordok Tribute - Morning Glory Dew'),
(16577, 8952, 0, 100, 0, 1, 0, 15, 20, 'Gordok Tribute - Roasted Quail'),
(16577, 13444, 0, 9.9, 0, 1, 1, 2, 5, 'Gordok Tribute - Major Mana Potion'),
(16577, 13446, 0, 8.2, 0, 1, 1, 2, 5, 'Gordok Tribute - Major Healing Potion'),
(16577, 18655, 0, 3.5, 0, 1, 1, 1, 1, 'Gordok Tribute - Schematic: Major Recombobulator'),
(16577, 1700970, 1700970, 0, 0, 1, 2, 1, 1, 'Gordok Tribute - one of King Gordok''s list (Heroic)'),
(16577, 1700961, 1700961, 0, 0, 1, 3, 1, 1, 'Gordok Tribute - a henchman''s list: Guard Mol''dar (Heroic)'),
(16577, 1700963, 1700963, 0, 0, 1, 3, 1, 1, 'Gordok Tribute - a henchman''s list: Stomper Kreeg (Heroic)'),
(16577, 1700965, 1700965, 0, 0, 1, 3, 1, 1, 'Gordok Tribute - a henchman''s list: Guard Fengus (Heroic)'),
(16577, 1700967, 1700967, 0, 0, 1, 3, 1, 1, 'Gordok Tribute - a henchman''s list: Guard Slip''kik (Heroic)'),
(16577, 1700969, 1700969, 0, 0, 1, 3, 1, 1, 'Gordok Tribute - a henchman''s list: Captain Kromcrush (Heroic)');
DELETE FROM `reference_loot_template` WHERE `Entry` = 12007;

-- Heroic Pimgib's Collar (user R9 A, 2026-12-07; his loot stays stock, R4 A). Pimgib's heroic body (310711, the
-- predicted mint of the dungeon file's `_HEROIC_ID`) drops the Heroic tier of Pimgib's Collar at the stock 14% (the
-- Normal tier is the stock 18354 row, now group 1 of 14349): a grouped reference row at 14% into the one-item pool
-- 1700974, so no minted item id is named. His other rows are the generated copies of groups 0 and 2; group 1 is this
-- row's alone.
DELETE FROM `creature_loot_template` WHERE `Entry` = 310711 AND `GroupId` = 1;
INSERT INTO `creature_loot_template` (`Entry`, `Item`, `Reference`, `Chance`, `QuestRequired`, `LootMode`, `GroupId`,
    `MinCount`, `MaxCount`, `Comment`) VALUES
(310711, 1700974, 1700974, 14, 0, 1, 1, 1, 1, 'Pimgib - Pimgib''s Collar (Heroic, 14%)');
