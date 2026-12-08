-- Dire Maul build WP-D4, Alzzin the Wildshaper
-- (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D4 digest, s7 #12 A; build spec
-- docs/dungeons/dire-maul-1-east.md "Alzzin the Wildshaper" Text table). His binding, Alzzin's Minion 11460's, the
-- Felvine Node 301645, the stalkers 301646-301647 and the spells 217430-217453 are apps/dbc-tools rows
-- (source/npcs/dire_maul/alzzin.py). The fight is modules/mod-dungeon-bosses src/DireMaul/boss_alzzin_rework.cpp.

-- RB-6: his stock SmartAI goes (rows 0-21: the three shapes, Wither 22662, Enervate 22661, Mangle 22689, Vicious
-- Bite 19319, the 50% wall and the minions' timed lists, the death's instance data 0 = 4), with its four action lists
-- 1149200-1149203 (the wall opening and the minion summons). The rework writes data 0 = 3 at the Breach and the
-- instance writes 4 at his DONE. The minion's row 0 (in combat with the zone) goes too: the script holds it passive.
DELETE FROM `smart_scripts` WHERE `entryorguid` IN (11492, 11460) AND `source_type` = 0;
DELETE FROM `smart_scripts` WHERE `entryorguid` BETWEEN 1149200 AND 1149203 AND `source_type` = 9;

-- s7 #12 A: his two-point patrol (path 2485610, 30 s pause) goes; he stands at his spawn.
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 248561 AND `path_id` = 2485610;
UPDATE `creature` SET `MovementType` = 0 WHERE `guid` = 248561 AND `id` = 11492 AND `MovementType` = 2;
DELETE FROM `waypoint_data` WHERE `id` = 2485610;

-- His lines (groups 0-9; AlzzinLogic.h kSay* / kEmote*). Group 7 is the hard mode package's (D4H, AZ14); Ironbark's
-- Dream line is D4H's own trigger's.
DELETE FROM `creature_text` WHERE `CreatureID` = 11492 AND `GroupID` BETWEEN 0 AND 9;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(11492, 0, 0, 'The Vine is mine. The grove is mine. You are only more to feed it.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Alzzin the Wildshaper - Aggro'),
(11492, 1, 0, '%s rises, a satyr once more.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Alzzin the Wildshaper - satyr form (AZ1)'),
(11492, 2, 0, '%s drops to all fours and bares his teeth.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Alzzin the Wildshaper - wolf form (AZ1)'),
(11492, 3, 0, '%s''s skin hardens to bark.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Alzzin the Wildshaper - tree form (AZ1)'),
(11492, 4, 0, 'Drink deep, my Vine.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Alzzin the Wildshaper - Take Root (AZ8)'),
(11492, 5, 0, 'Come, little ones. Plant them deep.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Alzzin the Wildshaper - the Breach (AZ9)'),
(11492, 6, 0, 'You opened the pod. Good. Xavius taught us that every gift is a seed.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Alzzin the Wildshaper - hard mode pull (The Nightmare Grove)'),
(11492, 7, 0, 'One of us now. It was always in you.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Alzzin the Wildshaper - Turned (AZ14, hard mode)'),
(11492, 8, 0, 'The old tree''s reach is spent. See what the first of us made!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Alzzin the Wildshaper - The First Satyr''s Heir (AZ19, hard mode)'),
(11492, 9, 0, 'The Vine... will grow... without me...', 14, 0, 100, 0, 0, 0, 0, 0,
    'Alzzin the Wildshaper - Death');

-- AZ3 the Felvine Shard (a generic object; the script takes it on touch and despawns it). Upsert: gameobject_template
-- rows are never deleted (codestyle-sql not_delete). Not selectable (flags 0x10): a touch, not a click.
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301500, 5, 5746, 'Felvine Shard', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` = 301500;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301500, 0, 16, 0, 0, 0, 0, 0, 0);
