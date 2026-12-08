-- Dire Maul build WP-D9: Immol'thar (11496), West (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D9
-- digest, s3.7, s3.8, s7 #9 and #22; build spec docs/dungeons/dire-maul-2-west.md "Immol'thar"). His template binding,
-- health and spells, the Summoners' binding and the two new creatures are apps/dbc-tools rows
-- (source/npcs/dire_maul/immolthar.py); the fight is modules/mod-dungeon-bosses src/DireMaul/boss_immolthar_rework.cpp.
-- Live rows read with SELECT on 2026-12-07.

-- The stock SmartAI goes (the script replaces it): his rows 0-8 (set data, say, GO state, Trample, Infected Bite,
-- Portal, Eye, Frenzy, and the death write of instance data 1 = 1, which the instance's WestWordFloor now derives
-- from the boss slot) and the 18 Highborne Summoners' rows 0-3 (attack start on data set, Fireball, Fire Blast, Frost
-- Nova). The stock Eye 14396 keeps its own rows. No conditions point at them.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 11496 AND `source_type` = 0 AND `id` BETWEEN 0 AND 8;
DELETE FROM `smart_scripts` WHERE `entryorguid` = 11466 AND `source_type` = 0 AND `id` BETWEEN 0 AND 3;

-- The Binding Pylons (IM1, IM9, IM10; s7 #22 A: 14 yd from him), one entry per state, swapped in place by the script.
-- GODI 4714 is the stock Crystal Generator (V GODI_PYLON) at a small size; 5746 the shard pile (V GODI_SHARD).
--   301506 lit: generic, no use (the chain runs from it).
--   301507 dark: a goober the hard mode's Forge the Chain job opens (KT-DM go_dm_dwell_object; NOT_SELECTABLE until a
--          job opens it, so on normal and heroic nobody can click it).
--   301508 shattered: generic, not selectable (No One Left).
-- Upserts: gameobject_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301506, 5, 4714, 'Binding Pylon', '', '', '', 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, '', '', 0),
(301507, 10, 4714, 'Binding Pylon', '', '', '', 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, '', 'go_dm_dwell_object', 0),
(301508, 5, 5746, 'Shattered Binding Pylon', '', '', '', 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);

DELETE FROM `gameobject_template_addon` WHERE `entry` BETWEEN 301506 AND 301508;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301506, 0, 16, 0, 0, 0, 0, 0, 0),
(301507, 0, 16, 0, 0, 0, 0, 0, 0),
(301508, 0, 16, 0, 0, 0, 0, 0, 0);

-- Their lines (spec "Text"; his group 0 "%s goes into a frenzy!" and the Summoners' group 0 "The demon is loose!" are
-- stock and stay). His strain emotes are boss emotes (raid warning frame): each one names the lane about to snap.
-- Group 6 is the hard mode snap's fixed half (D9H says the count with BossEmote).
DELETE FROM `creature_text` WHERE `CreatureID` = 11496 AND `GroupID` BETWEEN 1 AND 6;
DELETE FROM `creature_text` WHERE `CreatureID` = 11466 AND `GroupID` BETWEEN 1 AND 3;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(11496, 1, 0, '%s strains against the Chain of Sight!', 41, 0, 100, 0, 0, 0, 0, 0, 'Immol''thar - IM2 strain, Sight'),
(11496, 2, 0, '%s strains against the Chain of the Maw!', 41, 0, 100, 0, 0, 0, 0, 0, 'Immol''thar - IM2 strain, Maw'),
(11496, 3, 0, '%s strains against the Chain of the Gate!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Immol''thar - IM2 strain, Gate'),
(11496, 4, 0, '%s strains against the Chain of the Limbs!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Immol''thar - IM2 strain, Limbs'),
(11496, 5, 0, '%s strains against the Chain of Rage!', 41, 0, 100, 0, 0, 0, 0, 0, 'Immol''thar - IM2 strain, Rage'),
(11496, 6, 0, '%s tears the chain free.', 41, 0, 100, 0, 0, 0, 0, 0, 'Immol''thar - IM9 a forged chain snaps (HM)'),
(11466, 1, 0, 'The Prince is dead! Hold the bindings! Hold them!', 14, 0, 100, 0, 0, 0, 0, 3,
    'Highborne Summoner - Immol''thar pull (normal and heroic)'),
(11466, 2, 0, 'The pylons are burned out! Nothing holds him! Take up the chains, we will feed them!', 14, 0, 100, 0,
    0, 0, 0, 3, 'Highborne Summoner - Immol''thar pull (hard mode)'),
(11466, 3, 0, 'We are spent. Run, strangers.', 14, 0, 100, 0, 0, 0, 0, 3,
    'Highborne Summoner - IM10 No One Left (hard mode)');
