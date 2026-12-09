-- Wailing Caverns build WP-D1: Lady Anacondra (3671), the north section (.agents/plans/wailing-caverns-build/
-- wailing-caverns-build.HANDOFF.md s3.5 D1 digest, s3.3; build spec docs/dungeons/wailing-caverns-rework.md "Lady
-- Anacondra", Lines). Her binding, spells and helpers are apps/dbc-tools rows (source/npcs/wailing_caverns/
-- lady_anacondra.py); the fight is modules/mod-dungeon-bosses src/WailingCaverns/boss_lady_anacondra_rework.cpp. Her
-- stock SmartAI (rows 0-5) is dropped by the skeleton's rev (rev_skeleton_wailing_caverns.sql). Live rows read with
-- SELECT on 2026-12-08: creature_text 3671 has group 0 only (the stock aggro yell, kept); GO 301545-301546 are free.

-- Her four new lines (AnacondraLogic.h AnacondraTexts; group 0 stays the stock yell).
DELETE FROM `creature_text` WHERE `CreatureID` = 3671 AND `GroupID` BETWEEN 1 AND 4;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(3671, 1, 0, '%s tears open a door into the dream. Her seeds are stirring!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Lady Anacondra - AN7 Druid''s Slumber (emote)'),
(3671, 2, 0, 'Come. See what the dreamer sees.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Lady Anacondra - AN7 Druid''s Slumber (yell)'),
(3671, 3, 0, 'The seeds left in the dream take root!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Lady Anacondra - AN7 seeds sprout (emote)'),
(3671, 4, 0, 'The garden... will outlive you...', 14, 0, 100, 0, 0, 0, 0, 0, 'Lady Anacondra - death');

-- The dream seed 301545 (VR, s3.10: GODI 6946 Nightmare Vine at size 1.5; never Seed Pod's SV 10713): a GENERIC object
-- summoned in the dream (phase 2) by the script, not selectable (flags 0x10); walking over it is the stomp (the
-- script's held Soak on the seed's anchor 301765). 301546 stays spare. Upsert: gameobject_template rows are never
-- deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301545, 5, 6946, 'Dream Seed', '', '', '', 1.5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` = 301545;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301545, 0, 16, 0, 0, 0, 0, 0, 0);
