-- Maraudon build WP-D9, Princess Theradras 12201, Pristine's end boss
-- (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D9, s10 #5, #24 B; build spec
-- docs/dungeons/maraudon-rework.md "Princess Theradras"). Her C++ is modules/mod-dungeon-bosses
-- src/Maraudon/boss_princess_theradras_rework.cpp; her binding (ScriptName, AIName '', health, immunity 1980), her
-- spells 222830-222855, the bonds 302092-302094 and the Dust Devil 302095 are apps/dbc-tools
-- source/npcs/maraudon/princess_theradras.py. Her stock spawn 55342 stays where it is (s10 #24 B; S0's rev stopped her
-- path). The bonds are her AI's summons, not spawns.

-- Her immunity set (s10 #5): the stock -326 less ROOT (MECHANIC_ROOT 7, bit 0x80), so Zaetar's root (the hard mode)
-- and her own Dust Field root land. 1980 is free (live max 1978, SELECT 2026-12-17; D4's pending rev takes 1979).
-- MechanicsMask 1293319870 - 128; 9 columns (live).
DELETE FROM `creature_immunities` WHERE `ID` = 1980;
INSERT INTO `creature_immunities` (`ID`, `SchoolMask`, `DispelTypeMask`, `MechanicsMask`, `Effects`, `Auras`,
    `ImmuneAoE`, `ImmuneChain`, `Comment`) VALUES
(1980, 8, 0, 1293319742, '', '', 0, 0, 'Maraudon Theradras: -326 - ROOT, school=0x8(NATURE), mech=0x268B3F1F');

-- Her stock SmartAI rows 0-3 (rule 135; SELECT 2026-12-17): On Reset Thrash 8876 (the C++ casts it), Boulder 21832,
-- Dust Field 21909 and Repulsive Gaze 21869 (the C++ replaces them with 222830-222845). Inert under the C++ binding;
-- deleted so nothing reads them again. Row 4 (on death, summon Zaetar's Spirit 12238) stays: the instance carries that
-- summon at her DONE (S0), and the row documents the stock point.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 12201 AND `id` IN (0, 1, 2, 3);

-- Her texts (rule 99: yells type 14, boss emotes type 41; she had none). Groups 10-19 are D9H's (its own rev).
-- Rendered by source/npcs/maraudon/_common.py creature_text_sql(12201, princess_theradras.TEXTS,
-- princess_theradras.TEXT_COMMENT); lib/test_mara_theradras.py checks they agree.
DELETE FROM `creature_text` WHERE `CreatureID` = 12201 AND `GroupID` IN (0, 1, 2, 3, 4, 5, 6);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12201, 0, 0, 'You will not take him from me!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Princess Theradras (Maraudon build D9)'),
(12201, 1, 0, '%s raises a boulder over $n!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Princess Theradras (Maraudon build D9)'),
(12201, 2, 0, '%s turns her gaze on you. Look away!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Princess Theradras (Maraudon build D9)'),
(12201, 3, 0, 'No! He is mine. He is all I have!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Princess Theradras (Maraudon build D9)'),
(12201, 4, 0, 'Then there is nothing left. Nothing!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Princess Theradras (Maraudon build D9)'),
(12201, 5, 0, '%s''s broken pillar glares. Look away from it!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Princess Theradras (Maraudon build D9)'),
(12201, 6, 0, '%s cases $n in stone. Drop a boulder on them!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Princess Theradras (Maraudon build D9)');

-- Zaetar's Remains (GO 301600, MaraudonRework.h GO_ZAETARS_REMAINS): the grave the bonds circle, a generic prop
-- (type 5, no use) on the stock TombStoneMonument02 (GODI 3171, VR; 3.1 yd). Upsert: gameobject_template rows are never
-- deleted (codestyle-sql not_delete). 301600 was free (SELECT 2026-12-17).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301600, 5, 3171, 'Zaetar''s Remains', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` = 301600;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301600, 0, 0, 0, 0, 0, 0, 0, 0);

-- Its spawn at kRemains (MaraudonRework.h: the [GPS] grave, (27.96, 62.71, -126.89), facing 4.602: rotation2 =
-- sin(o / 2), rotation3 = cos(o / 2)), both difficulties (spawnMask 3). Guid = the entry x 10 (free, SELECT
-- 2026-12-17; the Scarlet Monastery precedent). Permanent.
DELETE FROM `gameobject` WHERE `id` = 301600 AND `guid` = 3016000;
INSERT INTO `gameobject` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `position_x`,
    `position_y`, `position_z`, `orientation`, `rotation0`, `rotation1`, `rotation2`, `rotation3`, `spawntimesecs`,
    `animprogress`, `state`, `ScriptName`, `VerifiedBuild`, `Comment`) VALUES
(3016000, 301600, 349, 0, 0, 3, 1, 27.96, 62.71, -126.89, 4.602, 0, 0, 0.745039, -0.667021, 300, 255, 1, '', 0,
    'Maraudon D9: Zaetar''s Remains, the grave Princess Theradras guards');
