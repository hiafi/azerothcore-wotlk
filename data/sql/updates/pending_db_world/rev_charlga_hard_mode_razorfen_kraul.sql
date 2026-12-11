-- Razorfen Kraul build D8H: Our New Allies (The Plagued Well), Charlga Razorflank's heroic hard mode
-- (.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D8H digest, s3.7, s7 #7 A, #13 A, #27 A).
-- Its spells 220790-220807 and units 301894, 301895 and 301897 are apps/dbc-tools rows
-- (source/npcs/razorfen_kraul/charlga_hard_mode.py); the trigger vial's columns are source/items/
-- razorfen_kraul_x_hard_mode_trigger.py TRIGGER_VIAL; the fight is modules/mod-dungeon-bosses
-- src/RazorfenKraul/charlga_hard_mode.cpp. Live rows read with SELECT on 2026-12-10: no item_template or item_dbc row
-- in 70920-70929; no conditions row for 220790-220849; creature_model_info 6120 is 0 / 0 / gender 1 and no
-- creature_template_model uses 6120; creature_text 4421 holds groups 0-4 only, 301894 none (13 columns). Every
-- statement below reruns cleanly.

-- The TRIGGER vial (item 70920; not the gear's hard mode trinket of the same name, 76385-76388): a green, unique,
-- unbound, non-equippable use item; its on-use is 220790 (spell_rfk_vial_of_tainted_blood), spent on the cast
-- (spellcharges -1). The class, subclass, display, material and sheath match the source/items.csv Item.dbc row (the
-- server's DBC.EnforceItemAttributes resets item_template to them). An upsert: item_template rows are never deleted.
INSERT INTO `item_template` (`entry`, `class`, `subclass`, `SoundOverrideSubclass`, `name`, `displayid`, `Quality`,
    `Flags`, `BuyCount`, `BuyPrice`, `SellPrice`, `InventoryType`, `AllowableClass`, `AllowableRace`, `ItemLevel`,
    `RequiredLevel`, `maxcount`, `stackable`, `spellid_1`, `spelltrigger_1`, `spellcharges_1`, `spellppmRate_1`,
    `spellcooldown_1`, `spellcategory_1`, `spellcategorycooldown_1`, `bonding`, `description`, `Material`, `sheath`,
    `Map`, `VerifiedBuild`) VALUES
(70920, 15, 4, -1, 'Vial of Tainted Blood', 7206, 2, 0, 1, 0, 0, 0, -1, -1, 60, 0, 1, 1, 220790, 0, -1, 0, -1, 0, -1,
    0, 'Tainted blood from the Kraul''s depths. Give it to Charlga Razorflank and her new allies will come.', -1, 0, 0,
    0)
    ON DUPLICATE KEY UPDATE `class` = VALUES(`class`), `subclass` = VALUES(`subclass`),
    `SoundOverrideSubclass` = VALUES(`SoundOverrideSubclass`), `name` = VALUES(`name`),
    `displayid` = VALUES(`displayid`), `Quality` = VALUES(`Quality`), `Flags` = VALUES(`Flags`),
    `InventoryType` = VALUES(`InventoryType`),
    `ItemLevel` = VALUES(`ItemLevel`), `RequiredLevel` = VALUES(`RequiredLevel`), `maxcount` = VALUES(`maxcount`),
    `stackable` = VALUES(`stackable`), `spellid_1` = VALUES(`spellid_1`), `spelltrigger_1` = VALUES(`spelltrigger_1`),
    `spellcharges_1` = VALUES(`spellcharges_1`), `spellcooldown_1` = VALUES(`spellcooldown_1`),
    `spellcategory_1` = VALUES(`spellcategory_1`), `spellcategorycooldown_1` = VALUES(`spellcategorycooldown_1`),
    `bonding` = VALUES(`bonding`), `description` = VALUES(`description`), `Material` = VALUES(`Material`),
    `sheath` = VALUES(`sheath`), `Map` = VALUES(`Map`);

-- The vial's use takes Charlga only (CONDITION_SOURCE_TYPE_SPELL 17 on the explicit target, ConditionTarget 1:
-- CONDITION_OBJECT_ENTRY_GUID 31, a unit (3) of entry 4421). Any other target fails with SPELL_FAILED_BAD_TARGETS and
-- the vial is kept; the SpellScript's CheckCast refuses the rest (heroic, out of combat, slot 9 not DONE, a human).
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 17 AND `SourceGroup` = 0 AND `SourceEntry` = 220790;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`, `SourceGroup`, `SourceEntry`, `SourceId`, `ElseGroup`,
    `ConditionTypeOrReference`, `ConditionTarget`, `ConditionValue1`, `ConditionValue2`, `ConditionValue3`,
    `NegativeCondition`, `ErrorType`, `ErrorTextId`, `ScriptName`, `Comment`) VALUES
(17, 0, 220790, 0, 0, 31, 1, 3, 4421, 0, 0, 0, 0, '',
    'Vial of Tainted Blood (Razorfen Kraul D8H trigger) - target must be Charlga Razorflank');

-- s7 #27 A: the risen crone is CDI 6120 (the caster zombie quilboar) worn by Charlga herself (s7 #7 A, SetDisplayId at
-- the rise). Its model info row is 0 / 0 today; it takes Charlga's own 4642 values (_visuals.py CRONE_MODEL_RADIUS,
-- CRONE_MODEL_REACH, CRONE_MODEL_GENDER). At runtime only the gender is read on a display change (Unit::SetDisplayId),
-- so her reach stays 4642's 2.1 whatever this row says; the row is for any later unit that spawns on 6120.
UPDATE `creature_model_info` SET `BoundingRadius` = 0.49, `CombatReach` = 2.1, `Gender` = 1 WHERE `DisplayID` = 6120;

-- Her hard mode texts (CharlgaHardModeLogic.h AlliesTexts; rule 99: boss emotes type 41, the yell type 14). Group 4,
-- "Our new allies will avenge us!", is the stock line the vial plays (D8's TEXT_ALLIES), untouched.
DELETE FROM `creature_text` WHERE `CreatureID` = 4421 AND `GroupID` IN (5, 6, 7, 8);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(4421, 5, 0, '%s drinks the tainted blood. Plague seeps from her bolts!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Charlga Razorflank (Razorfen Kraul build D8H, Our New Allies)'),
(4421, 6, 0, 'Rise, my allies! Drink of the Boar God!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Charlga Razorflank (Razorfen Kraul build D8H, Our New Allies)'),
(4421, 7, 0, '%s falls... and the taint in her blood begins to stir.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Charlga Razorflank (Razorfen Kraul build D8H, Our New Allies)'),
(4421, 8, 0, '%s rises, a crone of rot and plague!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Charlga Razorflank (Razorfen Kraul build D8H, Our New Allies)');

-- The Risen Death's Head (301894) as it drinks a tainted pool and swells (TEXT_RISEN_SWELLS).
DELETE FROM `creature_text` WHERE `CreatureID` = 301894 AND `GroupID` = 0;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(301894, 0, 0, '%s drinks the tainted blood and swells into an abomination!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Risen Death''s Head (Razorfen Kraul build D8H, Our New Allies)');
