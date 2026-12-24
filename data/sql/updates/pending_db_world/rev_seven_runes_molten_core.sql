-- Molten Core build D10H: the seven runes' texts and the flame of a rune (Ragnaros, hard mode;
-- .agents/plans/molten-core-build/molten-core-build.HANDOFF.md s3.7; docs/dungeons/molten-core-ragnaros-rework.md).
-- Spells 225800-225803 are apps/dbc-tools rows (source/npcs/molten_core/ragnaros_hard_mode.py). His other new texts
-- (groups 11 to 15) are rev_ragnaros_molten_core.sql's.

-- The rise, the runes, the first pulse of Living Flame; the script says them.
DELETE FROM `creature_text` WHERE `CreatureID` = 11502 AND `GroupID` IN (16, 17, 18);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(11502, 16, 0, 'YOU HAVE BURNED A FIRELORD''S PATIENCE TO ASH! BEHOLD ME, AT MY FULL HEIGHT!',
    14, 0, 100, 0, 0, 0, 0, 3, 'Ragnaros - seven runes'),
(11502, 17, 0, '%s begins to draw the brands out of the raid!', 41, 0, 100, 0, 0, 0, 0, 3, 'Ragnaros - seven runes'),
(11502, 18, 0, '%s begins to burn the world around him!', 41, 0, 100, 0, 0, 0, 0, 3, 'Ragnaros - seven runes');

-- One of the seven flames round him (the stock flame circle at 0.6 of its size, so none reaches the ledge), spawned
-- and taken away by the script. Generic (type 5), no use. Upsert: gameobject_template rows are never deleted.
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301680, 5, 410, 'Burning Rune', '', '', '', 0.6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` = 301680;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301680, 0, 0, 0, 0, 0, 0, 0, 0);
