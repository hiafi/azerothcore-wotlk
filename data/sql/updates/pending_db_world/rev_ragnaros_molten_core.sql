-- Molten Core build D10: Ragnaros's texts, his addon auras and the buried Sulfuras
-- (.agents/plans/molten-core-build/molten-core-build.HANDOFF.md s3.7; docs/dungeons/molten-core-ragnaros-rework.md).
-- Spells 225680-225717, creatures 302355 and 302356 and the script bindings are apps/dbc-tools rows
-- (source/npcs/molten_core/ragnaros.py). Live rows read with SELECT on 2026-12-23: creature_text 11502 has groups 0 to
-- 10, all TextRange 0; the addon auras were '20563 21387' (11502) and '21857' (12143, Lava Shield, which stays); no
-- gameobject_template row in 301670-301679.

-- His stock lines reach the whole raid (groups 0 and 2 are not his words and nothing says them).
UPDATE `creature_text` SET `TextRange` = 3 WHERE `CreatureID` = 11502 AND `GroupID` IN (1, 3, 4, 5, 6, 7, 8, 9, 10);

-- His five raid emotes; the script says them. The seven runes hard mode's texts start at group 16.
DELETE FROM `creature_text` WHERE `CreatureID` = 11502 AND `GroupID` IN (11, 12, 13, 14, 15);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(11502, 11, 0, '%s begins to raise Sulfuras over $n!', 41, 0, 100, 0, 0, 0, 0, 3, 'Ragnaros - raid emote'),
(11502, 12, 0, '%s begins to bury Sulfuras!', 41, 0, 100, 0, 0, 0, 0, 3, 'Ragnaros - raid emote'),
(11502, 13, 0, '%s begins to set the floor alight!', 41, 0, 100, 0, 0, 0, 0, 3, 'Ragnaros - raid emote'),
(11502, 14, 0, '%s begins to sow molten seeds!', 41, 0, 100, 0, 0, 0, 0, 3, 'Ragnaros - raid emote'),
(11502, 15, 0, '%s begins to call down living meteors!', 41, 0, 100, 0, 0, 0, 0, 3, 'Ragnaros - raid emote');

-- Elemental Fire (20563) and Melt Weapon (21387) leave him: Burning Wound stands for the first, the second goes.
UPDATE `creature_template_addon` SET `auras` = '' WHERE `entry` = 11502;

-- The hammer he buries with a Splitting Blow (N5), spawned and taken away by the script. Generic (type 5), no use.
-- Upsert: gameobject_template rows are never deleted.
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301670, 5, 90002, 'Sulfuras', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` = 301670;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301670, 0, 0, 0, 0, 0, 0, 0, 0);
