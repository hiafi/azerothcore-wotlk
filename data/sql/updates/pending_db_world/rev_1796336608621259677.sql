-- Zul'Gurub build WP-S0, the skeleton (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.2.5, s3.8, s7 #1 B,
-- Df-8 to Df-11, Df-16, Df-17, s10). The stock instance is replaced at load by modules/mod-dungeon-bosses
-- src/ZulGurub/instance_zulgurub_rework.cpp (same script name, instance_template 309 untouched); the stock scripts in
-- src/server/scripts/EasternKingdoms/ZulGurub/ stay registered. The boss ScriptNames are dbc-tools' (source/npcs/
-- zul_gurub/: the five priests now, wave 2 behind BIND_WAVE_2), the encounters, masks and heroic rows DT-RH's. This
-- rev never touches creature_template.flags_extra: every boss keeps INSTANCE_BIND (s7 #1 B, the stock weekly lockout).
-- Spawn guids from 3014200 (gameobjects: entry x 10), checked free 2026-12-03.

-- The five altars (rulings 34, 37; Df-10, Df-11): questgivers (type 2, gossip menu 5300030 in Data3, no lock) on VR's
-- displays (_visuals GODI_ALTAR_*: Hir'eek the ZG bat totem 7954 at size 0.25, Hethiss and Shirvallah and Bethekk the
-- Sunken Temple serpent altar 2615, Shadra the ZG spider egg 6171 at 1.5); go_zg_altar (ZulGurubKit.cpp) answers the
-- click: heroic "Offer your blood." / "Clean the altar.", normal "the loa does not answer", nothing for a bot. Upsert:
-- gameobject_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301420, 2, 7954, 'Altar of Hir''eek', '', '', '', 0.25, 0, 0, 0, 5300030, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, '', 'go_zg_altar', 0),
(301421, 2, 2615, 'Altar of Hethiss', '', '', '', 1, 0, 0, 0, 5300030, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, '', 'go_zg_altar', 0),
(301422, 2, 6171, 'Altar of Shadra', '', '', '', 1.5, 0, 0, 0, 5300030, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, '', 'go_zg_altar', 0),
(301423, 2, 2615, 'Altar of Shirvallah', '', '', '', 1, 0, 0, 0, 5300030, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, '', 'go_zg_altar', 0),
(301424, 2, 2615, 'Altar of Bethekk', '', '', '', 1, 0, 0, 0, 5300030, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, '', 'go_zg_altar', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `Data0` = VALUES(`Data0`), `Data1` = VALUES(`Data1`), `Data2` = VALUES(`Data2`),
    `Data3` = VALUES(`Data3`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` BETWEEN 301420 AND 301424;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301420, 0, 0, 0, 0, 0, 0, 0, 0),
(301421, 0, 0, 0, 0, 0, 0, 0, 0),
(301422, 0, 0, 0, 0, 0, 0, 0, 0),
(301423, 0, 0, 0, 0, 0, 0, 0, 0),
(301424, 0, 0, 0, 0, 0, 0, 0, 0);

-- The altars' gossip (ZulGurubRework.h kAltarGossipMenu, kAltarText*): one menu for the five, option 0 the offering
-- (the box asks first), option 1 the clean; the script shows the one that fits and sends the altar's own text.
DELETE FROM `npc_text` WHERE `ID` BETWEEN 900040 AND 900047;
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`, `BroadcastTextID0`, `lang0`,
    `Probability0`) VALUES
(900040, 'Bat wings of stone spread over the altar of Hir''eek. Old blood darkens the cup at its foot.$B$BOffer your blood and the bat loa will fly with High Priestess Jeklik.',
    'Bat wings of stone spread over the altar of Hir''eek. Old blood darkens the cup at its foot.$B$BOffer your blood and the bat loa will fly with High Priestess Jeklik.',
    0, 0, 1),
(900041, 'A stone serpent coils around the altar of Hethiss. Its eyes follow you.$B$BOffer your blood and the snake loa will rise with High Priest Venoxis.',
    'A stone serpent coils around the altar of Hethiss. Its eyes follow you.$B$BOffer your blood and the snake loa will rise with High Priest Venoxis.',
    0, 0, 1),
(900042, 'Something stirs inside the egg of Shadra. The web around it is still wet.$B$BOffer your blood and the spider loa will walk with High Priestess Mar''li.',
    'Something stirs inside the egg of Shadra. The web around it is still wet.$B$BOffer your blood and the spider loa will walk with High Priestess Mar''li.',
    0, 0, 1),
(900043, 'Claw marks score the altar of Shirvallah.$B$BOffer your blood and the tiger loa will hunt with High Priest Thekal.',
    'Claw marks score the altar of Shirvallah.$B$BOffer your blood and the tiger loa will hunt with High Priest Thekal.',
    0, 0, 1),
(900044, 'The altar of Bethekk is cold and dark, and the shadows around it do not move with the torches.$B$BOffer your blood and the panther loa will stalk with High Priestess Arlokk.',
    'The altar of Bethekk is cold and dark, and the shadows around it do not move with the torches.$B$BOffer your blood and the panther loa will stalk with High Priestess Arlokk.',
    0, 0, 1),
(900045, 'The altar is silent. The loa does not answer.',
    'The altar is silent. The loa does not answer.', 0, 0, 1),
(900046, 'Fresh blood runs down the altar. The loa is awake and watching.$B$BThe priest will fight with the loa''s full power until the altar is cleaned, the priest dies or the lockout resets.',
    'Fresh blood runs down the altar. The loa is awake and watching.$B$BThe priest will fight with the loa''s full power until the altar is cleaned, the priest dies or the lockout resets.',
    0, 0, 1),
(900047, 'The priest is dead. The altar is cold, and the loa is gone.',
    'The priest is dead. The altar is cold, and the loa is gone.', 0, 0, 1);
DELETE FROM `gossip_menu` WHERE `MenuID` = 5300030;
INSERT INTO `gossip_menu` (`MenuID`, `TextID`) VALUES
(5300030, 900040);
DELETE FROM `gossip_menu_option` WHERE `MenuID` = 5300030;
INSERT INTO `gossip_menu_option` (`MenuID`, `OptionID`, `OptionIcon`, `OptionText`, `OptionBroadcastTextID`,
    `OptionType`, `OptionNpcFlag`, `ActionMenuID`, `ActionPoiID`, `BoxCoded`, `BoxMoney`, `BoxText`,
    `BoxBroadcastTextID`, `VerifiedBuild`) VALUES
(5300030, 0, 0, 'Offer your blood.', 0, 1, 1, 0, 0, 0, 0,
    'Offer your blood to the loa? It costs you 500 health. The priest of this altar fights with the loa''s full power (heroic hard mode) until the altar is cleaned, the priest dies or the lockout resets.',
    0, 0),
(5300030, 1, 0, 'Clean the altar.', 0, 1, 1, 0, 0, 0, 0, '', 0, 0);

-- The altars on map 309, normal and heroic (spawnMask 5: on normal the loa does not answer, Df-8). NAVMESH "Altar
-- spots" [navmesh estimate], each facing its priest's floor: Jeklik's on the plateau's south-east rim, Venoxis's on
-- the shelf's north-west lobe, Mar'li's on the terrace's south-east corner, Thekal's at the west corridor's mouth,
-- Arlokk's in the plaza nook beside the door (inside the room, Df-10). The playtest checks each with .gps.
DELETE FROM `gameobject` WHERE `id` BETWEEN 301420 AND 301424 AND `guid` BETWEEN 3014200 AND 3014240;
INSERT INTO `gameobject` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `position_x`,
    `position_y`, `position_z`, `orientation`, `rotation0`, `rotation1`, `rotation2`, `rotation3`, `spawntimesecs`,
    `animprogress`, `state`, `ScriptName`, `VerifiedBuild`, `Comment`) VALUES
(3014200, 301420, 309, 0, 0, 5, 1, -12183.2, -1494.8, 132.0, 2.25, 0, 0, 0.902268, 0.431177, 300, 100, 1, '', 0,
    'Zul''Gurub build: the altar of Hir''eek (Jeklik, ruling 34)'),
(3014210, 301421, 309, 0, 0, 5, 1, -12034.2, -1674.2, 39.9, 4.84, 0, 0, 0.660581, -0.750755, 300, 100, 1, '', 0,
    'Zul''Gurub build: the altar of Hethiss (Venoxis, ruling 34)'),
(3014220, 301422, 309, 0, 0, 5, 1, -12260.8, -1687.2, 130.9, 2.08, 0, 0, 0.862404, 0.50622, 300, 100, 1, '', 0,
    'Zul''Gurub build: the altar of Shadra (Mar''li, ruling 34)'),
(3014230, 301423, 309, 0, 0, 5, 1, -11728.2, -1950.2, 59.2, 5.24, 0, 0, 0.498262, -0.867027, 300, 100, 1, '', 0,
    'Zul''Gurub build: the altar of Shirvallah (Thekal, ruling 34)'),
(3014240, 301424, 309, 0, 0, 5, 1, -11497.5, -1603.5, 41.5, 3.50, 0, 0, 0.983986, -0.178246, 300, 100, 1, '', 0,
    'Zul''Gurub build: the altar of Bethekk (Arlokk, ruling 34)');

-- Df-10: the Gurubashi Axe Thrower 51582 near Thekal's altar moves 15 yd west (+y), z the floor there [navmesh
-- estimate]; it keeps its 5 yd wander.
UPDATE `creature` SET `position_y` = -1941.15, `position_z` = 56.3 WHERE `guid` = 51582 AND `id` = 11350;

-- Df-16: the Edge of Madness's Brazier of Madness (GO 180327, guid 28704) is a permanent spawn, out of the four game
-- events 27-30 that held it, on normal and heroic (spawnMask 5: DT-RH left the event spawn normal-only for this rev).
-- Its use is D8's (go_brazier_of_madness until D8 replaces it; one summon per instance through
-- ZulGurubKit::SummonEncounter).
DELETE FROM `game_event_gameobject` WHERE `guid` = 28704 AND `eventEntry` IN (27, 28, 29, 30);
UPDATE `gameobject` SET `spawnMask` = 5 WHERE `guid` = 28704 AND `id` = 180327;

-- Ruling 9: the stock Hakkar Power stacks are retired (a priest left alive no longer empowers Hakkar; the aspects come
-- from the priests' hard mode kills instead). The rework instance never casts Power Down 24693; while Hakkar is stock
-- (wave 2 unbound) his Reset still casts Hakkar Power 24692 once per living priest: both are disabled for creatures.
DELETE FROM `disables` WHERE `sourceType` = 0 AND `entry` IN (24692, 24693);
INSERT INTO `disables` (`sourceType`, `entry`, `flags`, `params_0`, `params_1`, `comment`) VALUES
(0, 24692, 2, '', '', 'Zul''Gurub build: Hakkar Power retired (ruling 9)'),
(0, 24693, 2, '', '', 'Zul''Gurub build: Hakkar Power Down retired (ruling 9)');

-- R-INST M1: the bosses respawn on the weekly lockout (s7 #1 B, 604,800 s, as MC and BWL), not the stock 3 days, so a
-- boss killed in a save stays down until the save resets. The instance also keeps a DONE encounter slot DONE and
-- registers these spawns with the respawn hold (ZulGurubRework.h kBossSpawns). In order: Jeklik, Venoxis, Mar'li,
-- Thekal, Mandokir, Jin'do, Hakkar.
UPDATE `creature` SET `spawntimesecs` = 604800 WHERE `guid` = 49199 AND `id` = 14517;
UPDATE `creature` SET `spawntimesecs` = 604800 WHERE `guid` = 49194 AND `id` = 14507;
UPDATE `creature` SET `spawntimesecs` = 604800 WHERE `guid` = 49258 AND `id` = 14510;
UPDATE `creature` SET `spawntimesecs` = 604800 WHERE `guid` = 49310 AND `id` = 14509;
UPDATE `creature` SET `spawntimesecs` = 604800 WHERE `guid` = 49286 AND `id` = 11382;
UPDATE `creature` SET `spawntimesecs` = 604800 WHERE `guid` = 49655 AND `id` = 11380;
UPDATE `creature` SET `spawntimesecs` = 604800 WHERE `guid` = 49678 AND `id` = 14834;
