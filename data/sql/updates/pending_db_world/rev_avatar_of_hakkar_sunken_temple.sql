-- Sunken Temple build WP-D5, the Avatar of Hakkar 8443
-- (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D5; build spec
-- docs/dungeons/sunken-temple-rework.md S:1118-1303). His binding (ScriptName boss_avatar_of_hakkar_rework, AIName
-- '', health, immunity -325, unit_flags 0), SmartAI off on 8440, 8437, 8438 and 8497, and his new spells and
-- creatures (223960-223976, 302150-302151) are dbc-tools rows (source/npcs/sunken_temple/avatar_of_hakkar.py); this
-- rev carries what dbc-tools does not write: the stock event's removal, the start object, the doors' starting state
-- and the texts. No creature spawn is touched (he is summoned).

-- The stock event (rule 151): the Shade of Hakkar's 23 rows (the flame counter, the waves, the summons), the Avatar's
-- 11, the Bloodkeeper's 4, the Hakkari Minion's 1 and the Nightmare Suppressor's 6 go; the rework script carries the
-- fight. No guid row, no action list (SELECT 2026-12-19).
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 8440 AND `id` BETWEEN 0 AND 22;
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 8443 AND `id` BETWEEN 0 AND 10;
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 8438 AND `id` BETWEEN 0 AND 3;
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 8437 AND `id` = 0;
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 8497 AND `id` BETWEEN 0 AND 5;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` IN (3, 4) AND `SourceEntry` = 8497 AND
    `SourceId` = 0;

-- The stock event's objects: the four Eternal Flames (148418-148421: reset on update, lit at DONE, the click
-- counter), the Evil God Summoning Circle (148998: summoned Hakkari Minions; not spawned) and both doors (149432
-- south, 149433 north: closed while slot 2 of the stock instance was IN_PROGRESS). Their rows and conditions go and
-- their SmartGameObjectAI with them: the rework script closes and opens the doors, and the flames are not clickable
-- (a Bloodkeeper feeds them).
DELETE FROM `smart_scripts` WHERE `source_type` = 1 AND `entryorguid` IN (148418, 148419, 148420, 148421) AND
    `id` BETWEEN 0 AND 2;
DELETE FROM `smart_scripts` WHERE `source_type` = 1 AND `entryorguid` = 148998 AND `id` = 0;
DELETE FROM `smart_scripts` WHERE `source_type` = 1 AND `entryorguid` IN (149432, 149433) AND `id` BETWEEN 0 AND 1;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` IN (1, 2) AND
    `SourceEntry` IN (148418, 148419, 148420, 148421, 149432, 149433) AND `SourceId` = 1;
UPDATE `gameobject_template` SET `AIName` = '' WHERE `entry` IN (148418, 148419, 148420, 148421, 148998, 149432,
    149433);
-- The flames: NOT_SELECTABLE (16) beside the stock NODESPAWN (32).
UPDATE `gameobject_template_addon` SET `flags` = 48 WHERE `entry` IN (148418, 148419, 148420, 148421);
-- The doors start open (GO_STATE_ACTIVE 0; the stock SmartAI opened them on its first update): the script closes them
-- (READY 1) for the fight and opens them at the wipe or his death.
UPDATE `gameobject` SET `state` = 0 WHERE `id` = 149432 AND `guid` = 268933;
UPDATE `gameobject` SET `state` = 0 WHERE `id` = 149433 AND `guid` = 268934;

-- The start object 301620 (go_sunk_avatar_focus): a goober at the summoning focus (the Evil God Spell Focus 148422's
-- spot), V's AV_START_OBJECT_GODI 1327 (Summon_Ritual). Any player out of combat uses it; the script refuses while he
-- fights and once he is dead. No lock, no quest, no event.
-- Upsert: gameobject_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301620, 10, 1327, 'Altar of Hakkar', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, '', 'go_sunk_avatar_focus', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `Data0` = VALUES(`Data0`), `Data1` = VALUES(`Data1`), `Data2` = VALUES(`Data2`),
    `Data3` = VALUES(`Data3`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` = 301620;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301620, 0, 32, 0, 0, 0, 0, 0, 0);
-- Its spawn (guid 3016200, both difficulties: spawnMask 3) at SunkenTempleRework::kAvatarFocus.
DELETE FROM `gameobject` WHERE `guid` = 3016200 AND `id` = 301620;
INSERT INTO `gameobject` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `position_x`,
    `position_y`, `position_z`, `orientation`, `rotation0`, `rotation1`, `rotation2`, `rotation3`, `spawntimesecs`,
    `animprogress`, `state`, `ScriptName`, `VerifiedBuild`, `Comment`) VALUES
(3016200, 301620, 109, 0, 0, 3, 1, -467.09, 276.58, -90.47, 0, 0, 0, 0, 1, 86400, 100, 1, '', 0,
    'Sunken Temple build D5: the Avatar of Hakkar start object');

-- The texts (rendered by _common.creature_text_sql from avatar_of_hakkar.py TEXTS and KEEPER_TEXTS;
-- AvatarOfHakkarLogic.h): 8443 group 0 (stock "DIE MORTALS!", sound 5871) stays his summon yell; groups 1-4 the Shade
-- of Hakkar's four stock yells (8440 groups 0-3, sounds 5867-5870) at feedings 1-4; group 5 the Drain Blood emote. The
-- Corrupted Blood emote names the carriers, so the script builds and sends it (CarrierEmote). 302150 group 0: a
-- Bloodkeeper's entrance.
DELETE FROM `creature_text` WHERE `CreatureID` = 8443 AND `GroupID` IN (1, 2, 3, 4, 5);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(8443, 1, 0, 'I DRAW CLOSER TO THE WORLD!', 14, 0, 100, 0, 0, 5867, 0, 0, 'Avatar of Hakkar (Sunken Temple build D5)'),
(8443, 2, 0, 'I TASTE THE BLOOD OF LIFE.', 14, 0, 100, 0, 0, 5868, 0, 0, 'Avatar of Hakkar (Sunken Temple build D5)'),
(8443, 3, 0, 'I AM HERE!', 14, 0, 100, 0, 0, 5869, 0, 0, 'Avatar of Hakkar (Sunken Temple build D5)'),
(8443, 4, 0, 'HAKKAR LIVES!', 14, 0, 100, 0, 0, 5870, 0, 0, 'Avatar of Hakkar (Sunken Temple build D5)'),
(8443, 5, 0, 'The Avatar of Hakkar opens his jaws to drink. The corrupted, step forward!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Avatar of Hakkar (Sunken Temple build D5)');
DELETE FROM `creature_text` WHERE `CreatureID` = 302150 AND `GroupID` = 0;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(302150, 0, 0, 'A Hakkari Bloodkeeper carries blood to the flame!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Hakkari Bloodkeeper (Sunken Temple build D5)');
