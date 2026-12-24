-- Molten Core build D2: Magmadar's texts and his passive (.agents/plans/molten-core-build/molten-core-build.HANDOFF.md
-- s3.12; docs/dungeons/molten-core-magmadar-rework.md, "Lines"). His creature_template columns and the spells
-- 225000-225013 are apps/dbc-tools rows (source/npcs/molten_core/magmadar.py). Live rows read with SELECT on
-- 2026-12-23: creature_text has group 0 (the Frenzy emote, kept) and nothing in 1 to 3; creature_template_addon has
-- auras '19449' (stock Magma Spit).

-- Raid emotes: 1 the howl, 2 the breath, 3 the bombs.
DELETE FROM `creature_text` WHERE `CreatureID` = 11982 AND `GroupID` IN (1, 2, 3);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(11982, 1, 0, '%s begins to howl!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core build: Magmadar'),
(11982, 2, 0, '%s begins to breathe fire!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core build: Magmadar'),
(11982, 3, 0, '%s begins to spit molten rock!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core build: Magmadar');

-- Magma Spit: his own copy (225012: 1% a second a stack) in place of the stock aura. The row of his spawn 56683 in
-- creature_addon has no auras and hides this one, so the script puts the aura on at the pull.
UPDATE `creature_template_addon` SET `auras` = '225012' WHERE `entry` = 11982;
