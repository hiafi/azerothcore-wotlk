-- Uldaman build WP-D8: the Stone Keepers (4857, guids 27554, 27555, 27794, 28368), the rows dbc-tools cannot declare
-- (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.5 row D8, rules 2, 9, 33 and 35, s7 #17 A, #29 A; build spec
-- docs/dungeons/uldaman-rework.md "The Stone Keepers", Text). Their template (boss_stone_keeper_rework, AIName '',
-- health, immunity 1972, flags), the trial controller 301250, the pedestal stalker 301251 and the spells 215030-215046
-- are apps/dbc-tools source/npcs/uldaman/stone_keepers.py. Their loot, gold and spawns are untouched (WP-H gives the
-- spawns their heroic mask; L-1 fills the chest's loot).

-- The four per-guid SmartAI blocks (rule 9, RB-6: 9 rows each, 36 in all; entry 4857 has no entry-level rows): row 0
-- reached home: respawn the nearest 4857; row 1 reset: cast Stoned 10255; row 2 Trample 5568 every 7 to 11 s; rows 3-4
-- death: Self Destruct 9874, then SetData(1, 1) on the next Keeper by guid; rows 5-6 SetData(1, 1): remove Stoned, zone
-- combat; rows 7-8 death: open the east Temple Door 124367 and write instance data 1 = DONE (the stock trial ended at
-- the first death). boss_stone_keeper_rework and the trial controller replace every row: the altar's stock spell
-- script 11568 still calls SetData(1, 1) on the nearest Keeper, the controller wakes the heirs, and the fourth death
-- ends the trial (slot 8 DONE, the credit 215030, the door and the chest: the instance).
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN (-27554, -27555, -27794, -28368);

-- The texts (StoneKeepersLogic.h KeeperTexts; none stock: 4857 had no creature_text). Boss emotes, type 41 (rule 2),
-- shared by the four spawns. SP prints lines 2 and 3 with a second "%s" for the target: the client fills only the
-- speaker's, so the target is "$n" (Talk with the target as the whisper target).
DELETE FROM `creature_text` WHERE `CreatureID` = 4857 AND `GroupID` BETWEEN 0 AND 5;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(4857, 0, 0, '%s\'s eyes kindle. The trial begins.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Stone Keeper - the first wake (the trial begins)'),
(4857, 1, 0, '%s cracks open! Its core flies to its kin!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Stone Keeper - the crack before the Core Burst (SK0)'),
(4857, 2, 0, '%s splits the floor toward $n!', 41, 0, 100, 0, 0, 0, 0, 0, 'Stone Keeper - Fault Line (SK2)'),
(4857, 3, 0, '%s heaves a boulder at $n!', 41, 0, 100, 0, 0, 0, 0, 0, 'Stone Keeper - Boulder (SK3)'),
(4857, 4, 0, '%s encases itself in granite!', 41, 0, 100, 0, 0, 0, 0, 0, 'Stone Keeper - Granite Shell (SK4)'),
(4857, 5, 0, 'The last Keeper falls. The way to the Makers\' hall is open.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Stone Keeper - the fourth death (the trial ends)');

-- The Keepers' reward chest (s7 #29 A: the four share one entry, so a body list would drop four times): normal 301400
-- and heroic 301401 (CHEST, lock 57 = no key, consumable, the loot window keeps it closed, group loot: the Gnomeregan
-- Pummeler chest's values). Data1 is the loot entry, the GO's own id: L-1 fills gameobject_loot_template 301400 /
-- 301401. The display is V's GODI_CHEST_ANCIENT 1387 (G_ChestTitan). The instance (instance_uldaman_rework.cpp) places
-- the entry of the map's difficulty at UldamanRework.h kKeepersChestSpot (98.9, 269.8) when slot 8 goes DONE and again
-- after a reload until it is emptied; this rev inserts no spawn.
-- Upserts: gameobject_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301400, 3, 1387, 'Coffer of the Keepers', '', '', '', 1, 57, 301400, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1,
    0, 0, 0, 0, 0, 0, 0, 0, '', '', 0),
(301401, 3, 1387, 'Coffer of the Keepers', '', '', '', 1, 57, 301401, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1,
    0, 0, 0, 0, 0, 0, 0, 0, '', '', 0) ON DUPLICATE KEY UPDATE `type` = VALUES(`type`),
    `displayId` = VALUES(`displayId`), `name` = VALUES(`name`), `size` = VALUES(`size`), `Data0` = VALUES(`Data0`),
    `Data1` = VALUES(`Data1`), `Data3` = VALUES(`Data3`), `Data11` = VALUES(`Data11`), `Data15` = VALUES(`Data15`),
    `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` IN (301400, 301401);
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301400, 0, 0, 0, 0, 0, 0, 0, 0),
(301401, 0, 0, 0, 0, 0, 0, 0, 0);
