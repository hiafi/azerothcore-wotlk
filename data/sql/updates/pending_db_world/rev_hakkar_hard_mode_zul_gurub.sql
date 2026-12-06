-- Zul'Gurub build WP-D10H: Hakkar's hard mode, Aspects (heroic only), the rows dbc-tools cannot declare
-- (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.10, s3.5 rules 2, 32 and 35, s7 #7 A, Df-27; build
-- spec docs/dungeons/zul-gurub-rework.md "## Hakkar", "### Hard mode", Lines). The creatures 301493-301497 and the
-- spells 216260-216278 are apps/dbc-tools source/npcs/zul_gurub/hakkar_hard_mode.py; the trigger and the kill slot are
-- WP-S0's, the fight WP-D10's.

-- His hard mode lines (SPEC "Lines": "Hir'eek is mine!" and so for each loa), yells (type 14) and raid boss emotes
-- (type 41) reaching the whole instance (TextRange 3, Df-27), after D10's groups 8-13 (rule 35).
DELETE FROM `creature_text` WHERE `CreatureID` = 14834 AND `GroupID` BETWEEN 14 AND 27;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14834, 14, 0, 'Hir\'eek is mine!', 14, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - A loa is drunk: Hir\'eek (hard mode)'),
(14834, 15, 0, 'Hethiss is mine!', 14, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - A loa is drunk: Hethiss (hard mode)'),
(14834, 16, 0, 'Shadra is mine!', 14, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - A loa is drunk: Shadra (hard mode)'),
(14834, 17, 0, 'Shirvallah is mine!', 14, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - A loa is drunk: Shirvallah (hard mode)'),
(14834, 18, 0, 'Bethekk is mine!', 14, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - A loa is drunk: Bethekk (hard mode)'),
(14834, 19, 0, '%s shrieks with the voice of Hir\'eek!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - Deafening Shriek (HK9, hard mode)'),
(14834, 20, 0, '%s spreads Hir\'eek\'s wings and dives!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - The dives (HK10, hard mode)'),
(14834, 21, 0, 'Shadra\'s spiders wrap $n for the feast!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - Wrapped for the Feast (HK14, hard mode)'),
(14834, 22, 0, '$n is dragged over the edge.', 41, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - Over the edge (HK14, hard mode)'),
(14834, 23, 0, 'The Sons of Hakkar swear Shirvallah\'s oath!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - The Oath (HK16, hard mode)'),
(14834, 24, 0, 'A Son of Hakkar rises. Its oath holds!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - A Son rises (HK16, hard mode)'),
(14834, 25, 0, 'Bethekk hunts $n.', 41, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - The Mark of Bethekk (HK17, HK18, hard mode)'),
(14834, 26, 0, 'Bethekk\'s eyes narrow.', 41, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - The Gaze at 75 (HK18, hard mode)'),
(14834, 27, 0, 'Bethekk feasts on $n!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - The Feast (HK18, hard mode)');

-- Section 7 #7 A: Hakkar's ladder in a chest spawned at a hard mode kill (KT-R DungeonKit::LootChest). KT-R's chest
-- contract: type 3, Data0 the stock open lock 57 (the Cache of the Firelord's), Data1 lootId 0 (the script fills it;
-- a lootId would replace the script's items at the first open), Data3 consumable 1 (no restock: the group rolls
-- once), Data15 groupLootRules 1 (rolls, and only the raid may click it); Data11 and Data13 as the Cache. The Four
-- Horsemen Chest's model (GODI 1387) at size 1.5. Upsert: gameobject_template rows are never deleted.
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301426, 3, 1387, 'Spoils of the Soulflayer', '', '', '', 1.5, 57, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 1, 0,
    0, 0, 0, 0, 0, 0, 0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `Data0` = VALUES(`Data0`), `Data1` = VALUES(`Data1`), `Data3` = VALUES(`Data3`),
    `Data11` = VALUES(`Data11`), `Data13` = VALUES(`Data13`), `Data15` = VALUES(`Data15`), `AIName` = VALUES(`AIName`),
    `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` = 301426;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301426, 0, 0, 0, 0, 0, 0, 0, 0);
