-- Zul'Gurub build WP-D10: Hakkar the Soulflayer (14834), the rows dbc-tools cannot declare
-- (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.10, s3.5 rules 2 and 35, Df-27; build spec
-- docs/dungeons/zul-gurub-rework.md "## Hakkar", Lines). His binding (boss_hakkar_rework, AIName '', immunity set
-- -273 once wave 2 binds), the Son and pool templates 301491-301492 and the spells 216190-216206 are apps/dbc-tools
-- source/npcs/zul_gurub/hakkar.py.

-- His lines (SPEC "Lines"): yells (type 14) and raid boss emotes (type 41) reaching the whole instance (TextRange 3,
-- Df-27). The stock groups 0-7 stay as they are (rule 35): the pull is stock group 0, Dread stock group 1 (unused
-- until now) and the pledge's whisper stock group 5; the area trigger speeches (2, 3, 4, 6) stay with the stock
-- area trigger scripts. The hard mode (D10H) adds its own groups after 13.
DELETE FROM `creature_text` WHERE `CreatureID` = 14834 AND `GroupID` BETWEEN 8 AND 13;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14834, 8, 0, '%s raises his head and drinks from every living thing on the deck!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - The drink (HK1)'),
(14834, 9, 0, 'This blood... is foul!', 14, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - Poison in the cup (HK1)'),
(14834, 10, 0, 'Sweet. More!', 14, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - A clean cup (HK1)'),
(14834, 11, 0, '%s\'s corruption spoils the pool beneath $n.', 41, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - A pool turns black (HK4, heroic)'),
(14834, 12, 0, 'Enough. I will drink this world dry.', 14, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - The tenth drink (HK8)'),
(14834, 13, 0, 'The blood... turns...', 14, 0, 100, 0, 0, 0, 0, 3,
    'Hakkar - Death');
