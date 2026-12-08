-- Dire Maul build WP-S0, the skeleton (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.2, s3.3, s7 #3,
-- #9, #14, #15, #16, #17 A). The stock instance is replaced at load by modules/mod-dungeon-bosses
-- src/DireMaul/instance_dire_maul_rework.cpp (same script name, instance_template 429 untouched); the stock scripts in
-- src/server/scripts/Kalimdor/DireMaul/ stay registered. The boss ScriptNames, their SmartAI drops, formations and
-- paths are each boss WP's (its own rev); the encounters, masks and heroic rows WP-H's. Stock rows read 2026-12-07.

-- The chests the instance places (s7 #17 A, #34 A): the five yield chests (DireMaulRework.h GO_YIELD_CHEST_*, one per
-- henchman, placed at his feet at the yield and again at his throne spot after a reload until emptied) and the three
-- hard mode chests (placed at the end boss's body at the hard mode kill). The Coffer of the Keepers shape (Uldaman
-- 301400): a consumable chest, lock 57, its own entry as the lootid (the gear WP fills gameobject_loot_template).
-- Upsert: gameobject_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301490, 3, 41, 'Guard Mol''dar''s Strongbox', '', '', '', 1, 57, 301490, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1,
    0, 0, 0, 0, 0, 0, 0, 0, '', '', 0),
(301491, 3, 41, 'Stomper Kreeg''s Strongbox', '', '', '', 1, 57, 301491, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1,
    0, 0, 0, 0, 0, 0, 0, 0, '', '', 0),
(301492, 3, 41, 'Guard Fengus''s Strongbox', '', '', '', 1, 57, 301492, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1,
    0, 0, 0, 0, 0, 0, 0, 0, '', '', 0),
(301493, 3, 41, 'Guard Slip''kik''s Strongbox', '', '', '', 1, 57, 301493, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1,
    0, 0, 0, 0, 0, 0, 0, 0, '', '', 0),
(301494, 3, 41, 'Captain Kromcrush''s Strongbox', '', '', '', 1, 57, 301494, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0,
    1, 0, 0, 0, 0, 0, 0, 0, 0, '', '', 0),
(301495, 3, 1387, 'Cache of the Nightmare Grove', '', '', '', 1, 57, 301495, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0,
    1, 0, 0, 0, 0, 0, 0, 0, 0, '', '', 0),
(301496, 3, 1387, 'Cache of the Chained', '', '', '', 1, 57, 301496, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0,
    0, 0, 0, 0, 0, 0, '', '', 0),
(301497, 3, 1387, 'Cache of Da Court', '', '', '', 1, 57, 301497, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0,
    0, 0, 0, 0, 0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `Data0` = VALUES(`Data0`), `Data1` = VALUES(`Data1`), `Data3` = VALUES(`Data3`),
    `Data11` = VALUES(`Data11`), `Data15` = VALUES(`Data15`), `AIName` = VALUES(`AIName`),
    `ScriptName` = VALUES(`ScriptName`);

-- The East and West hard mode triggers (s7 #15 A: heroic only, humans only, held through wipes until the instance
-- resets). The Fel-ripe Pod 301501: a questgiver (type 2, gossip menu 5300031 in Data3) on the Warpwood Pod's look
-- (V's GODI_POD 391), placed by the instance on five picked stock pod spots on heroic; go_dm_fel_ripe_pod
-- (DireMaulKit.cpp) answers the click. 301502 is the used pod's look (generic, not selectable). The Arcane Limiter
-- 301509: a questgiver (gossip menu 5300032) on V's GODI_LIMITER 2650 at 0.4, placed in the Athenaeum on heroic;
-- go_dm_arcane_limiter answers the click (usable once the Prince is dead).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301501, 2, 391, 'Fel-ripe Pod', '', '', '', 1, 0, 0, 0, 5300031, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, '', 'go_dm_fel_ripe_pod', 0),
(301502, 5, 391, 'Burst Fel-ripe Pod', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, '', '', 0),
(301509, 2, 2650, 'Arcane Limiter', '', '', '', 0.4, 0, 0, 0, 5300032, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, '', 'go_dm_arcane_limiter', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `Data0` = VALUES(`Data0`), `Data1` = VALUES(`Data1`), `Data3` = VALUES(`Data3`),
    `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` BETWEEN 301490 AND 301497;
DELETE FROM `gameobject_template_addon` WHERE `entry` IN (301501, 301502, 301509);
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301490, 0, 0, 0, 0, 0, 0, 0, 0),
(301491, 0, 0, 0, 0, 0, 0, 0, 0),
(301492, 0, 0, 0, 0, 0, 0, 0, 0),
(301493, 0, 0, 0, 0, 0, 0, 0, 0),
(301494, 0, 0, 0, 0, 0, 0, 0, 0),
(301495, 0, 0, 0, 0, 0, 0, 0, 0),
(301496, 0, 0, 0, 0, 0, 0, 0, 0),
(301497, 0, 0, 0, 0, 0, 0, 0, 0),
(301501, 0, 0, 0, 0, 0, 0, 0, 0),
(301502, 0, 16, 0, 0, 0, 0, 0, 0),
(301509, 0, 0, 0, 0, 0, 0, 0, 0);

-- The triggers' gossip (DireMaulRework.h kPodGossipMenu, kLimiterGossipMenu, kKromcrushGossipMenu, kText*): one menu
-- each, option 0 the arm (the box asks first); the script shows it only when it fits and sends the matching text.
-- Kromcrush's opt-in (menu 5300033) is shown by D14's AI through DireMaulRework::KromcrushOptInHello while he stands
-- yielded, after his own stock options.
DELETE FROM `npc_text` WHERE `ID` BETWEEN 900100 AND 900111;
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`, `BroadcastTextID0`, `lang0`,
    `Probability0`) VALUES
(900100, 'The pod pulses with a sickly green light. Something inside it is ripe, and it wants out.$B$BBreak it open and the fel will reach Alzzin the Wildshaper.',
    'The pod pulses with a sickly green light. Something inside it is ripe, and it wants out.$B$BBreak it open and the fel will reach Alzzin the Wildshaper.',
    0, 0, 1),
(900101, 'A swollen pod. It smells of rot and nothing more.',
    'A swollen pod. It smells of rot and nothing more.', 0, 0, 1),
(900102, 'A pod has burst. The fel has already reached Alzzin the Wildshaper.',
    'A pod has burst. The fel has already reached Alzzin the Wildshaper.', 0, 0, 1),
(900103, 'The pod has gone dark.',
    'The pod has gone dark.', 0, 0, 1),
(900104, 'The Arcane Limiter hums. With the Prince dead, nothing holds its pylons in check.$B$BOverload them and Immol''thar''s chains will run hot.',
    'The Arcane Limiter hums. With the Prince dead, nothing holds its pylons in check.$B$BOverload them and Immol''thar''s chains will run hot.',
    0, 0, 1),
(900105, 'The Arcane Limiter hums quietly. Its controls are locked.',
    'The Arcane Limiter hums quietly. Its controls are locked.', 0, 0, 1),
(900106, 'The Arcane Limiter is warded. Prince Tortheldrin still holds its key.',
    'The Arcane Limiter is warded. Prince Tortheldrin still holds its key.', 0, 0, 1),
(900107, 'The Arcane Limiter screams. Its pylons burn far past their limits.',
    'The Arcane Limiter screams. Its pylons burn far past their limits.', 0, 0, 1),
(900108, 'The Arcane Limiter is cold and dark.',
    'The Arcane Limiter is cold and dark.', 0, 0, 1),
(900109, 'All five of us bow to you. Da Court will sit, if you want it.$B$BBut the King fights his own way when Da Court is watching.',
    'All five of us bow to you. Da Court will sit, if you want it.$B$BBut the King fights his own way when Da Court is watching.',
    0, 0, 1),
(900110, 'Da Court only sits when all five of us bow to you.',
    'Da Court only sits when all five of us bow to you.', 0, 0, 1),
(900111, 'Da Court has spoken. Go and see the King.',
    'Da Court has spoken. Go and see the King.', 0, 0, 1);
DELETE FROM `gossip_menu` WHERE `MenuID` BETWEEN 5300031 AND 5300033;
INSERT INTO `gossip_menu` (`MenuID`, `TextID`) VALUES
(5300031, 900100),
(5300032, 900104),
(5300033, 900109);
DELETE FROM `gossip_menu_option` WHERE `MenuID` BETWEEN 5300031 AND 5300033;
INSERT INTO `gossip_menu_option` (`MenuID`, `OptionID`, `OptionIcon`, `OptionText`, `OptionBroadcastTextID`,
    `OptionType`, `OptionNpcFlag`, `ActionMenuID`, `ActionPoiID`, `BoxCoded`, `BoxMoney`, `BoxText`,
    `BoxBroadcastTextID`, `VerifiedBuild`) VALUES
(5300031, 0, 0, 'Break the pod open.', 0, 1, 1, 0, 0, 0, 0,
    'Break the Fel-ripe Pod? Alzzin the Wildshaper fights as The Nightmare Grove (heroic hard mode) until the instance resets. This cannot be undone.',
    0, 0),
(5300032, 0, 0, 'Overload the pylons.', 0, 1, 1, 0, 0, 0, 0,
    'Overload the pylons? Immol''thar fights as Chain Him Yourselves (heroic hard mode) until the instance resets. This cannot be undone.',
    0, 0),
(5300033, 0, 0, 'Call Da Court.', 0, 1, 1, 0, 0, 0, 0,
    'Call Da Court? King Gordok fights as Da Court (heroic hard mode) until the instance resets. This cannot be undone.',
    0, 0);

-- The Crescent doors (s7 #14 A; ruling 13 retires the Crescent Key): the West doors 177221 (guid 29751) and 179550
-- (guid 509) open freely (lock 1562 removed, flags 34 -> 32: no longer LOCKED); the North corridor door 179549 (guid
-- 29755) is sealed (flags 34 -> 50: LOCKED and NOT_SELECTABLE, its lock kept but out of reach). All three spawn on map
-- 429 only.
UPDATE `gameobject_template` SET `Data1` = 0 WHERE `entry` IN (177221, 179550) AND `Data1` = 1562;
UPDATE `gameobject_template_addon` SET `flags` = 32 WHERE `entry` IN (177221, 179550) AND `flags` = 34;
UPDATE `gameobject_template_addon` SET `flags` = 50 WHERE `entry` = 179549 AND `flags` = 34;

-- The Prince (s7 #9 A, ruling 47): hostile on sight. His template turns hostile (faction 1355 -> 14, the faction his
-- stock row 1 set once GetData(1) == 1) with no gossip (npcflag 1 -> 0); his stock hostility poll (rows 0 and 1, an
-- On Update say and set faction behind the type 22 condition GetData(1) == 1) and its condition go. His row 7 (data 1
-- = 2 at his death) stays: the instance writes 2 at his DONE anyway and only raises the word. D8 owns the rest of his
-- rows (it drops his SmartAI when it binds him).
UPDATE `creature_template` SET `faction` = 14, `npcflag` = 0 WHERE `entry` = 11486 AND `faction` = 1355;
DELETE FROM `smart_scripts` WHERE `entryorguid` = 11486 AND `source_type` = 0 AND `id` IN (0, 1);
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 1 AND `SourceEntry` = 11486
    AND `SourceId` = 0;

-- Mizzle the Crafty (s7 #17 A): his flavor gossip stays; his tribute summon (row 8: gossip 5740 summons the Gordok
-- Tribute 179564) goes. The instance places the tribute at the Da Court kill only (heroic hard mode, ruling 122).
DELETE FROM `smart_scripts` WHERE `entryorguid` = 14353 AND `source_type` = 0 AND `id` = 8;
