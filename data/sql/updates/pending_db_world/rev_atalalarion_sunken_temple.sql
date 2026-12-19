-- Sunken Temple build WP-D7, Atal'alarion 8580 (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md
-- s3.5 D7; build spec docs/dungeons/sunken-temple-rework.md S:1547-1818). His binding (ScriptName
-- boss_atalalarion_rework, AIName '', health, immunity 1982) and his new spells and creature (224240-224252, 302190)
-- are dbc-tools rows (source/npcs/sunken_temple/atalalarion.py); this rev carries what dbc-tools does not write. The
-- S0 skeleton rev keeps his spawn 34521 at kAtalalarionSpawn (phase 1, still, no path); no spawn moves here.

-- His stock SmartAI rows 1 to 7 go (rule 151): the phase mask and the banishment yell on instance data (rows 1-2),
-- the aggro yell (3), Sweeping Slam 12887 and Ground Tremor 6524 in combat (4-5), and the death's GameObject flags and
-- instance data (6-7). The rework script carries the fight and the aggro yell; the S0 skeleton rev spawns him in
-- phase 1 and the S0 instance summons the Idol at his death; group 0 stays for the hard mode. The one
-- condition (type 22, row 1 of 8580: instance data 6 equals 0) goes with them. No row 0 (SELECT 2026-12-19).
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 8580 AND `id` BETWEEN 1 AND 7;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 2 AND `SourceEntry` = 8580 AND
    `SourceId` = 0;

-- The lit seal 301623 (AtalalarionLogic.h GO_SEAL, SunkenTempleRework::GO_SEAL_LIGHT_FIRST): a flat circle the
-- script summons on the water over a seal a chain is about to hit and despawns when the chain falls. Generic (type 5),
-- V's AT_SEAL_GODI 5812 (WarlockMountRitualCircle01, 13 yd across) at size 0.92: 12 yd across, the 6 yd seal.
-- Not selectable (flags 16). No spawn: summoned only.
-- Upsert: gameobject_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301623, 5, 5812, 'Seal of the Atal''ai', '', '', '', 0.92, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `Data0` = VALUES(`Data0`), `Data1` = VALUES(`Data1`), `Data2` = VALUES(`Data2`),
    `Data3` = VALUES(`Data3`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` = 301623;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301623, 0, 16, 0, 0, 0, 0, 0, 0);

-- His texts (rendered by _common.creature_text_sql from atalalarion.py TEXTS; AtalalarionLogic.h AtalalarionTexts).
-- Groups 0 (the banishment yell) and 1 (the aggro yell) are stock and stay. New: 2 a chain's seal lights (%s is
-- his name), 3 bound, 4 a missed chain, 5 Ground Tremor, 6 Let the Blood Flow, 7 the heroic sixth chain, 8 death.
DELETE FROM `creature_text` WHERE `CreatureID` = 8580 AND `GroupID` IN (2, 3, 4, 5, 6, 7, 8);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(8580, 2, 0, 'A statue above begins to glow. A chain is coming for %s!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Atal''alarion (Sunken Temple build D7)'),
(8580, 3, 0, 'Chains! Always their chains!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Atal''alarion (Sunken Temple build D7)'),
(8580, 4, 0, 'You cannot hold me!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Atal''alarion (Sunken Temple build D7)'),
(8580, 5, 0, '%s raises his fists. Get away from him!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Atal''alarion (Sunken Temple build D7)'),
(8580, 6, 0, 'Let the blood flow!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Atal''alarion (Sunken Temple build D7)'),
(8580, 7, 0, 'The last one. Now nothing holds me.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Atal''alarion (Sunken Temple build D7)'),
(8580, 8, 0, 'They should have... thrown away the key.', 12, 0, 100, 0, 0, 0, 0, 0,
    'Atal''alarion (Sunken Temple build D7)');
