-- Maraudon build WP-D9H, Mother of the Centaur: Princess Theradras's hard mode (heroic only, human only)
-- (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D9H, s3.7, s7 #14 A, #23 A, #25 A; build spec
-- docs/dungeons/maraudon-rework.md "Hard mode: Mother of the Centaur"). The C++ is modules/mod-dungeon-bosses
-- src/Maraudon/theradras_hard_mode.cpp and npc_zaetar_bound_spirit.cpp; the creature templates (302100-302110) and the
-- spells (222910-222923) are apps/dbc-tools source/npcs/maraudon/theradras_hard_mode.py. This rev holds the texts, the
-- two greetings and the four hand spawns.

-- Theradras's hard mode lines (groups 10-19 are D9H's; D9's rev holds 0-6), Zaetar freed's yell and the Bound Spirit's
-- whisper (rule 99; S:1879-1881). Rendered by source/npcs/maraudon/_common.py creature_text_sql from
-- theradras_hard_mode.TEXTS, ZAETAR_TEXTS and BOUND_TEXTS; lib/test_mara_mother_of_the_centaur.py checks they agree.
DELETE FROM `creature_text` WHERE `CreatureID` = 12201 AND `GroupID` IN (10, 11, 12);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12201, 10, 0, 'My sons! Your mother calls!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Princess Theradras, Mother of the Centaur (Maraudon build D9H)'),
(12201, 11, 0, '%s calls $n to her side!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Princess Theradras, Mother of the Centaur (Maraudon build D9H)'),
(12201, 12, 0, '%s''s son $n mends her wounds. Interrupt him!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Princess Theradras, Mother of the Centaur (Maraudon build D9H)');

DELETE FROM `creature_text` WHERE `CreatureID` = 302106 AND `GroupID` = 0;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(302106, 0, 0, 'Free! Free from my bonds at last!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Zaetar''s Spirit, freed (Maraudon build D9H)');

DELETE FROM `creature_text` WHERE `CreatureID` = 302107 AND `GroupID` = 0;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(302107, 0, 0, 'No. Do not wake them.', 15, 0, 100, 0, 0, 0, 0, 0,
    'Zaetar''s Bound Spirit (Maraudon build D9H)');

-- The greetings: the Bound Spirit's menu 5300068 (text 900192) and the ghosts' menu 5300069 (text 900193). The arm
-- line and the Amulet of Spirits line are the scripts' (code options, no gossip_menu_option rows). The first two of the
-- shared Q and D9H block (menus 5300068 on, texts 900192 on): free on the live DB (gossip_menu ends 5300067, npc_text
-- 900192-900200 empty, SELECT 2026-12-17) and in no pending file. The text is theradras_hard_mode.NPC_TEXTS.
DELETE FROM `npc_text` WHERE `ID` IN (900192, 900193);
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`,
    `BroadcastTextID0`, `lang0`, `Probability0`) VALUES
(900192, 'Zaetar''s spirit stands bound at the edge of the platform, where Theradras keeps his grave. The spirits of '
    'their sons sleep in the stone below.', 'Zaetar''s spirit stands bound at the edge of the platform, where '
    'Theradras keeps his grave. The spirits of their sons sleep in the stone below.', 0, 0, 1),
(900193, 'The Khan''s spirit waits here, far from Desolace. It will not answer a living voice, but it knows the '
    'Amulet of Spirits.', 'The Khan''s spirit waits here, far from Desolace. It will not answer a living voice, but it '
    'knows the Amulet of Spirits.', 0, 0, 1);

DELETE FROM `gossip_menu` WHERE `MenuID` IN (5300068, 5300069);
INSERT INTO `gossip_menu` (`MenuID`, `TextID`) VALUES
(5300068, 900192),
(5300069, 900193);

-- The spawns (rule 142: both difficulties, spawnMask 3; the Bound Spirit's gossip line is heroic only, its script's
-- rule). guid = 10 x entry like the other dungeon builds' hand spawns (3021070-3021100 free, SELECT 2026-12-17). Map
-- 349, phase 1, standing still (the stock ghosts wander; these are pinned, s7 #14 A), 300 s respawn.
--   302107 Zaetar's Bound Spirit at kBoundSpiritSpot (s7 #23 A: 65.6 yd from the Remains, outside her aggro range)
--   302108 Spirit of Gelk at kGelkGhostSpot (Orange, by Razorlash's hall) [GPS]
--   302109 Spirit of Kolk at kKolkGhostSpot (Purple, by Celebras's lake) [GPS]
--   302110 Spirit of Magra at kMagraGhostSpot (Pristine, 6 yd off Theradrim Guardian patrol 889890; FS flag 11)
--          [derived: the GM stand confirms with .gps]
DELETE FROM `creature` WHERE `guid` = 3021070 AND `id` = 302107;
DELETE FROM `creature` WHERE `guid` = 3021080 AND `id` = 302108;
DELETE FROM `creature` WHERE `guid` = 3021090 AND `id` = 302109;
DELETE FROM `creature` WHERE `guid` = 3021100 AND `id` = 302110;
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
    `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `currentwaypoint`,
    `curhealth`, `curmana`, `MovementType`, `npcflag`, `unit_flags`, `dynamicflags`, `ScriptName`, `VerifiedBuild`,
    `CreateObject`, `Comment`) VALUES
(3021070, 302107, 349, 0, 0, 3, 1, 0, 17.30, -2.01, -127.67, 4.908, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
    'Maraudon D9H: Zaetar''s Bound Spirit, the hard mode trigger (s7 #23 A)'),
(3021080, 302108, 349, 0, 0, 3, 1, 0, 959.94, -130.60, -61.95, 4.143, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
    'Maraudon D9H: Spirit of Gelk, inside ghost (s7 #14 A)'),
(3021090, 302109, 349, 0, 0, 3, 1, 0, 835.94, 34.25, -86.66, 4.806, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
    'Maraudon D9H: Spirit of Kolk, inside ghost (s7 #14 A)'),
(3021100, 302110, 349, 0, 0, 3, 1, 0, 141.84, -284.40, -108.68, 6.208, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
    'Maraudon D9H: Spirit of Magra, inside ghost (s7 #14 A, off the Guardian patrol)');
