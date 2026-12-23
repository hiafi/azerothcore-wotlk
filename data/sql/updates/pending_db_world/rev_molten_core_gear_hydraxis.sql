-- Molten Core gear stage, LIST-C: the Hydraxian Ember item and Duke Hydraxis's vendor gossip option, the two rows
-- dbc-tools cannot declare (.agents/plans/molten-core-gear/molten-core-gear.HANDOFF.md section 19.4; gear rulings G2 A
-- and G4 A). The prices (item_cost 3119 and 3120), the ten npc_vendor rows and Hydraxis's npcflag 131 are
-- apps/dbc-tools source/items/molten_core_vendor.py and source/npcs/molten_core/hydraxis_vendor.py.

-- The Hydraxian Ember (G2 A), Duke Hydraxis's currency: a plain bag item (class 15 subclass 4, the Father Flame and
-- Cinder of the Firelord shape), Common, Bind on Pickup, stack 200, no use spell, no price. Nothing grants it yet: the
-- raid build wires the grants to the brands carried at a boss kill. The class, subclass, display, material and sheath
-- match the source/items.csv Item.dbc row 70660 (the server's DBC.EnforceItemAttributes resets item_template to them;
-- Juju Ember 12455's look, display 22639); both are checked against the items.csv row by
-- apps/dbc-tools/lib/test_molten_core_tokens.py. An upsert: item_template rows are never deleted (codestyle-sql
-- not_delete).
INSERT INTO `item_template` (`entry`, `class`, `subclass`, `SoundOverrideSubclass`, `name`, `displayid`, `Quality`,
    `Flags`, `BuyCount`, `BuyPrice`, `SellPrice`, `InventoryType`, `AllowableClass`, `AllowableRace`, `ItemLevel`,
    `RequiredLevel`, `maxcount`, `stackable`, `spellid_1`, `spelltrigger_1`, `spellcharges_1`, `spellppmRate_1`,
    `spellcooldown_1`, `spellcategory_1`, `spellcategorycooldown_1`, `bonding`, `description`, `Material`, `sheath`,
    `Map`, `VerifiedBuild`) VALUES
(70660, 15, 4, -1, 'Hydraxian Ember', 22639, 1, 0, 1, 0, 0, 0, -1, -1, 60, 0, 0, 200, 0, 0, 0, 0, -1, 0, -1, 1,
    'Duke Hydraxis trades for these.', -1, 0, 0, 0)
    ON DUPLICATE KEY UPDATE `class` = VALUES(`class`), `subclass` = VALUES(`subclass`),
    `SoundOverrideSubclass` = VALUES(`SoundOverrideSubclass`), `name` = VALUES(`name`),
    `displayid` = VALUES(`displayid`), `Quality` = VALUES(`Quality`), `Flags` = VALUES(`Flags`),
    `BuyCount` = VALUES(`BuyCount`), `BuyPrice` = VALUES(`BuyPrice`), `SellPrice` = VALUES(`SellPrice`),
    `InventoryType` = VALUES(`InventoryType`),
    `ItemLevel` = VALUES(`ItemLevel`), `RequiredLevel` = VALUES(`RequiredLevel`), `maxcount` = VALUES(`maxcount`),
    `stackable` = VALUES(`stackable`), `spellid_1` = VALUES(`spellid_1`), `spelltrigger_1` = VALUES(`spelltrigger_1`),
    `spellcharges_1` = VALUES(`spellcharges_1`), `spellcooldown_1` = VALUES(`spellcooldown_1`),
    `spellcategory_1` = VALUES(`spellcategory_1`), `spellcategorycooldown_1` = VALUES(`spellcategorycooldown_1`),
    `bonding` = VALUES(`bonding`), `description` = VALUES(`description`), `Material` = VALUES(`Material`),
    `sheath` = VALUES(`sheath`), `Map` = VALUES(`Map`);

-- Duke Hydraxis (13278, menu 5065): "I want to browse your goods." opens the vendor list (G4 A, no reputation gate).
-- With npcflag 131 (dbc-tools sets 3 + 128) a vendor flag alone shows nothing on a gossip NPC: the engine lists an
-- option only when its OptionNpcFlag matches the creature's flags and the vendor list is not empty (PlayerGossip.cpp
-- PrepareGossipMenu). OptionType 3 (GOSSIP_OPTION_VENDOR) opens the list (OnGossipSelect, ActionMenuID 0 = the
-- creature's own list). The text and broadcast text 3370 are the stock vendor option's. His SmartAI answers the gossip
-- select only on options 0 and 1 (event 62), so option 2 falls through to the engine; the two quintessence options keep
-- their reputation and quest conditions, and no condition row is added for this one. Re-runnable: DELETE then INSERT on
-- the key.
DELETE FROM `gossip_menu_option` WHERE `MenuID` = 5065 AND `OptionID` = 2;
INSERT INTO `gossip_menu_option` (`MenuID`, `OptionID`, `OptionIcon`, `OptionText`, `OptionBroadcastTextID`,
    `OptionType`, `OptionNpcFlag`, `ActionMenuID`, `ActionPoiID`, `BoxCoded`, `BoxMoney`, `BoxText`,
    `BoxBroadcastTextID`, `VerifiedBuild`) VALUES
(5065, 2, 1, 'I want to browse your goods.', 3370, 3, 128, 0, 0, 0, 0, '', 0, 0);
