-- Dire Maul build WP-D6: Illyanna Ravenoak (11488) with Ferra (14308), West (.agents/plans/dire-maul-build/
-- dire-maul-build.HANDOFF.md s3.5 D6 digest, s3.8, s7 #12; build spec docs/dungeons/dire-maul-2-west.md "Illyanna
-- Ravenoak"). Their template bindings, health and spells are apps/dbc-tools rows (source/npcs/dire_maul/
-- illyanna_ravenoak.py); the fight is modules/mod-dungeon-bosses src/DireMaul/boss_illyanna_ravenoak_rework.cpp. Live
-- rows read with SELECT on 2026-12-07.

-- Their stock SmartAI goes (the script replaces it): her rows 0-4 (Shoot, Volley, Multi-Shot, Concussive Shot,
-- Immolation Trap) and Ferra's rows 0-1 (Charge, Maul). No conditions point at them.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 11488 AND `source_type` = 0 AND `id` BETWEEN 0 AND 4;
DELETE FROM `smart_scripts` WHERE `entryorguid` = 14308 AND `source_type` = 0 AND `id` BETWEEN 0 AND 1;

-- Section 7 #12: her patrol 2480340 (23 points) and Ferra's follower row (group 514 beside her) go. Both stand at their
-- spawns in the west end hall (-84.35, 543.96 and -87.34, 543.80) [DB]; her addon keeps its other columns (bytes2 1).
UPDATE `creature` SET `MovementType` = 0 WHERE `guid` = 248034 AND `id` = 11488;
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 248034;
DELETE FROM `waypoint_data` WHERE `id` = 2480340;
DELETE FROM `creature_formations` WHERE `leaderGUID` = 248034 AND `memberGUID` IN (248034, 248036);

-- The three traps (IR1-IR4): objects the script summons where a trap lands and removes when it is sprung (the trap
-- itself is the kit's two-ring mine). Type 5 (generic): no use, no loot, nothing the engine triggers. GODIs from WP-V
-- (_visuals.py GODI_TRAP_FIRE, GODI_TRAP_ICE, GODI_TRAP_EXPLOSIVE). Upserts: gameobject_template rows are never deleted
-- (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301503, 5, 3074, 'Immolation Trap', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, '', '', 0),
(301504, 5, 3073, 'Freezing Trap', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, '', '', 0),
(301505, 5, 7121, 'Explosive Trap', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);

DELETE FROM `gameobject_template_addon` WHERE `entry` BETWEEN 301503 AND 301505;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301503, 0, 0, 0, 0, 0, 0, 0, 0),
(301504, 0, 0, 0, 0, 0, 0, 0, 0),
(301505, 0, 0, 0, 0, 0, 0, 0, 0);

-- Their lines (no stock rows; SP "Lines", hub ruling 130). Ferra's two are boss emotes (raid warning frame): a trap
-- closing on her and her Unleashed rage are calls the group acts on.
DELETE FROM `creature_text` WHERE `CreatureID` IN (11488, 14308);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(11488, 0, 0, 'Poachers in the Prince''s gardens. Ferra, to me!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Illyanna Ravenoak - aggro'),
(11488, 1, 0, 'Ferra, that one!', 14, 0, 100, 0, 0, 0, 0, 0, 'Illyanna Ravenoak - IR5 Sic ''Em'),
(11488, 2, 0, 'Ferra! No... you will all burn for her!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Illyanna Ravenoak - IR9 Grief (Ferra down)'),
(11488, 3, 0, 'Up, old friend. We are not finished.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Illyanna Ravenoak - IR11 the raise (heroic)'),
(11488, 4, 0, 'The gardens... are yours...', 14, 0, 100, 0, 0, 0, 0, 0, 'Illyanna Ravenoak - death'),
(14308, 0, 0, '%s howls as the trap closes on her.', 41, 0, 100, 0, 0, 0, 0, 0, 'Ferra - IR6 a trap sprung on her'),
(14308, 1, 0, '%s roars over her fallen mistress.', 41, 0, 100, 0, 0, 0, 0, 0, 'Ferra - IR10 Unleashed');
