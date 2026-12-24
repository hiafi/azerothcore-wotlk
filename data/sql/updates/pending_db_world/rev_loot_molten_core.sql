-- Molten Core build WP L: the loot the DSL cannot declare (apps/dbc-tools source/items/mcore_loot.py writes the ten
-- boss lists, their heroic copies, Ragnaros's hard mode list, the cut stock rows, the cut pools and Majordomo's two
-- pools). Handoff sections 2.6 and 7 #13; docs/dungeons/molten-core-rework.md "Loot" (rulings 102, 103, 106, 108).
--
-- Neither statement below names a minted item id: the Cache's lists are `reference_loot_template` pools of the
-- `loot_reference` block (1702018 normal, 1702028 heroic, declared by `loot_pool()`), and a row here is a grouped
-- reference row into one (Item = Reference = the pool, Chance 0, MinCount = MaxCount = 1, GroupId 2, LootMode 0x8000
-- = 32768). No loot mode bit sets 0x8000, so the engine never rolls a link and the pool stays referenced (an
-- unreferenced pool is a boot error). The boss code reads the pool by Entry, not through this row.
-- gameobject_loot_template is keyed (Entry, Item): each pool appears once on the Cache.

-- 1. The Cache of the Firelord (gameobject 179703, lootId 16719). Its two stock epics are reference 12000, the same ten
-- items as Majordomo's list, one from each of two groups: that row and its pool go. Fiery Core, Narain's Goggles, the
-- Molten recipe roll and group 1 (the Eye of Divinity or the Ancient Petrified Leaf) stay. Reference 12000 has no other
-- user (live SELECT of every loot table 2026-12-23).
DELETE FROM `gameobject_loot_template` WHERE `Entry` = 16719 AND `Item` IN (12000, 1702018, 1702028);
INSERT INTO `gameobject_loot_template` (`Entry`, `Item`, `Reference`, `Chance`, `QuestRequired`, `LootMode`,
    `GroupId`, `MinCount`, `MaxCount`, `Comment`) VALUES
(16719, 1702018, 1702018, 0, 0, 32768, 2, 1, 1, 'Cache of the Firelord - Majordomo list (Normal), read by code'),
(16719, 1702028, 1702028, 0, 0, 32768, 2, 1, 1, 'Cache of the Firelord - Majordomo list (Heroic), read by code');
DELETE FROM `reference_loot_template` WHERE `Entry` = 12000;

-- 2. The Eye of Divinity and both Bindings of the Windseeker drop from the day Molten Core opens (handoff section 7 #13
-- A, user 2026-12-22): they leave the `blackwing_lair` bundle's loot disables. The Eye of the Shadow 18665, the Mature
-- Black Dragon Sinew 18705 and Blackhand's Command 18987 stay disabled until Blackwing Lair opens. Reverse: insert the
-- three rows again with their comments.
DELETE FROM `content_gate_bundle_disable`
WHERE `bundle` = 'blackwing_lair' AND `sourceType` = 10 AND `entry` IN (18563, 18564, 18646);
