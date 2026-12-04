-- Zul'Gurub build WP-D9: Jin'do the Hexxer (11380), the rows dbc-tools cannot declare
-- (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.9, s7 #21 A, s3.5 rules 2 and 35; build spec
-- docs/dungeons/zul-gurub-rework.md "## Jin'do the Hexxer", Lines, Build spec gap 11). His template (boss_jindo_rework
-- once wave 2 binds), the creatures 301481-301486 and the spells 216120-216142 are apps/dbc-tools
-- source/npcs/zul_gurub/jindo.py; the Delusions item's Item.dbc / item_dbc row is source/items.csv.

-- His lines (SPEC "Lines"): yells (type 14) and raid boss emotes (type 41) reaching the whole instance (TextRange 3,
-- Df-27). The stock groups 0 ("Grats!", Mandokir's level-up answer) and 1 (the pull) stay as they are (rule 35);
-- group 2 reuses the stock pull's broadcast text 10449 and sound 8425.
DELETE FROM `creature_text` WHERE `CreatureID` = 11380 AND `GroupID` BETWEEN 2 AND 12;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(11380, 2, 0, 'Welcome to the great show, friends.  Step right up to die!', 14, 0, 100, 0, 0, 8425, 10449, 3,
    'Jin\'do the Hexxer - Pull (stock group 1)'),
(11380, 3, 0, '$n sees through the Delusions of Jin\'do.', 41, 0, 100, 0, 0, 0, 0, 3,
    'Jin\'do the Hexxer - The Delusions pass (JD1)'),
(11380, 4, 0, 'The dead be in the audience tonight. Can you see them?', 14, 0, 100, 0, 0, 0, 0, 3,
    'Jin\'do the Hexxer - Shades (JD2)'),
(11380, 5, 0, 'Five wards, one prize. Choose!', 14, 0, 100, 0, 0, 0, 0, 3,
    'Jin\'do the Hexxer - Shell game (JD3)'),
(11380, 6, 0, '%s hexes $n. Only the Delusions see through it!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Jin\'do the Hexxer - Hex (JD4)'),
(11380, 7, 0, 'A volunteer from the audience!', 14, 0, 100, 0, 0, 0, 0, 3,
    'Jin\'do the Hexxer - Volunteers (JD5)'),
(11380, 8, 0, 'And for my last trick...', 14, 0, 100, 0, 0, 0, 0, 3,
    'Jin\'do the Hexxer - Finale (JD6, JD7)'),
(11380, 9, 0, '%s is dragged back into the light!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Jin\'do the Hexxer - He is shown (JD6)'),
(11380, 10, 0, 'The show be running long. Now you work for me!', 14, 0, 100, 0, 0, 0, 0, 3,
    'Jin\'do the Hexxer - Brain Wash Totem (JD8)'),
(11380, 11, 0, 'The show... be over...', 14, 0, 100, 0, 0, 0, 0, 3,
    'Jin\'do the Hexxer - Death'),
(11380, 12, 0, 'Nine wards, one prize. Choose!', 14, 0, 100, 0, 0, 0, 0, 3,
    'Jin\'do the Hexxer - Shell game, heroic (JD3)');

-- Build spec gap 11: the Delusions of Jin'do as a bag item the carrier uses on a friend (the Father Flame 70610
-- pattern): its on-use is the pass 216121; Bind on Pickup, unique, Map 309 (the server takes it from anyone who leaves
-- Zul'Gurub). The class, subclass, display, material and sheath match the source/items.csv Item.dbc row (the server's
-- DBC.EnforceItemAttributes resets item_template to them); both are checked against apps/dbc-tools
-- source/npcs/zul_gurub/jindo.py DELUSIONS_ITEM. An upsert: item_template rows are never deleted.
INSERT INTO `item_template` (`entry`, `class`, `subclass`, `SoundOverrideSubclass`, `name`, `displayid`, `Quality`,
    `Flags`, `BuyCount`, `BuyPrice`, `SellPrice`, `InventoryType`, `AllowableClass`, `AllowableRace`, `ItemLevel`,
    `RequiredLevel`, `maxcount`, `stackable`, `spellid_1`, `spelltrigger_1`, `spellcharges_1`, `spellppmRate_1`,
    `spellcooldown_1`, `spellcategory_1`, `spellcategorycooldown_1`, `bonding`, `description`, `Material`, `sheath`,
    `Map`, `VerifiedBuild`) VALUES
(70630, 15, 4, -1, 'Delusions of Jin\'do', 32335, 1, 0, 1, 0, 0, 0, -1, -1, 60, 0, 1, 1, 216121, 0, 0, 0, -1, 0, -1, 1,
    'You see what the show hides. It burns: use it on an ally to pass the sight.', 3, 0, 309, 0)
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

-- JD5 (SPEC Implementation: "the ten stock spawns become one summoned per volunteer"): the ten Sacrificed Trolls 14826
-- in the pit (guids 49078-49087, one formation led by 49081, 20 s respawn) go; the rework raises one troll 301484 per
-- volunteer. The stock template 14826 and its SmartAI rows stay as they are.
DELETE FROM `creature_formations` WHERE `leaderGUID` = 49081 AND `memberGUID` BETWEEN 49078 AND 49087;
DELETE FROM `creature_addon` WHERE `guid` BETWEEN 49078 AND 49087;
DELETE FROM `creature` WHERE `id` = 14826 AND `guid` BETWEEN 49078 AND 49087;

-- Section 7 #21 A: the Withered Mistress patrol 493590 (guid 49359, 75 points, passing 7.3 yd from Jin'do, NAVMESH 9)
-- is removed: she stands at her first point, her spawn (-11573.3, -1292.32) [DB], with her formation (49361, 49362,
-- 49389) behind her. Her path's waypoints go with it.
UPDATE `creature` SET `MovementType` = 0 WHERE `guid` = 49359 AND `id` = 14825;
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 49359;
DELETE FROM `waypoint_data` WHERE `id` = 493590;
