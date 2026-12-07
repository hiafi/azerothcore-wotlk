-- Stormwind Stockade build WP-D4, Kam Deepfury (1666) (.agents/plans/stormwind-stockade-build/
-- stormwind-stockade-build.HANDOFF.md s3.5 D4; docs/dungeons/stormwind-stockade-rework.md "## Kam Deepfury" Text).
-- His stock SmartAI rows are dropped by the S0 rev (rev_skeleton_stormwind_stockade.sql); his bindings, spells and the
-- Powder Spark 301523 / Powder Keg 301524 are apps/dbc-tools rows (source/npcs/stormwind_stockade/kam_deepfury.py).

-- Kam's lines (he has no stock creature_text: SELECT 2026-12-06). Emotes are type 41 (rule 2); yells 14.
DELETE FROM `creature_text` WHERE `CreatureID` = 1666 AND `GroupID` BETWEEN 0 AND 4;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(1666, 0, 0, 'I dropped the Thandol Span. A jail is nothing.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Kam Deepfury - aggro'),
(1666, 1, 0, 'Fire in the powder!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Kam Deepfury - KD1 Light the Trail'),
(1666, 2, 0, 'A bomb lands on the powder. The trail is lit!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Kam Deepfury - KD3 a bomb lights a trail'),
(1666, 3, 0, '%s raises his shield.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Kam Deepfury - KD4 Shield Up'),
(1666, 4, 0, 'There goes one! Stone and guardsman both!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Kam Deepfury - KD2 a keg blows');

-- The guards' lines (SP text lines 5 and 6) on the shared Captured Stockade Guard 301520, in Kam's band of its groups
-- (orchestrator ruling 2026-12-06: Targorr 10-19, Dextren 20-29, Kam 30-39, Hamhock 40-49, Bazil / D6H 50-69): this
-- rev deletes and inserts only groups 30-39, so no other boss's rows are touched.
DELETE FROM `creature_text` WHERE `CreatureID` = 301520 AND `GroupID` BETWEEN 30 AND 39;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(301520, 30, 0, 'The fuse! Stamp it out!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Captured Stockade Guard - Kam KD1, the first spark toward his keg'),
(301520, 31, 0, 'Get me off this barrel.', 12, 0, 100, 0, 0, 0, 0, 0,
    'Captured Stockade Guard - Kam''s death, guards alive');
