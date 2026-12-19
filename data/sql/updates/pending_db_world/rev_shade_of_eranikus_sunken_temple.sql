-- Sunken Temple build WP-D6, the Shade of Eranikus 5709
-- (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D6; build spec
-- docs/dungeons/sunken-temple-rework.md S:1304-1546). His C++ is modules/mod-dungeon-bosses
-- src/SunkenTemple/boss_shade_of_eranikus_rework.cpp; his binding (S0's), his spells 224060-224079 and his adds
-- 302160-302163 are apps/dbc-tools source/npcs/sunken_temple/shade_of_eranikus.py. He stays at his stock spawn 39842
-- (no creature_addon row; the template addon's sleeping stand state is kept: AtEngage stands him up). No spawn is
-- inserted, moved or deleted here.

-- His stock SmartAI rows (rule 151; SELECT 2026-12-19: ids 0-7): the reset casts of his translucent look 12535 and
-- Thrash 8876 (the script casts both at Reset), the aggro line 0 (the script's Talk), War Stomp 11876, Deep Slumber
-- 12890 and Acid Breath 12884 on their in-combat timers (never cast again), the out-of-combat flag clear (768: the
-- script clears IMMUNE_TO_PC and IMMUNE_TO_NPC at Reset) and instance data 12 on aggro (the stock dragonkin pull; the
-- rework instance does not read it). Inert under the C++ binding; deleted so nothing reads them again.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5709 AND `id` BETWEEN 0 AND 7;

-- The one condition that read row 6 (SourceGroup = id + 1: run the flag clear if GetData(1) == DONE). Goes with it.
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 7 AND `SourceEntry` = 5709
    AND `SourceId` = 0 AND `ConditionTypeOrReference` = 13;

-- His new lines (rule 99: boss emotes type 41, yells type 14, the death line a say, type 12). The stock group 0 ("This
-- evil cannot be allowed to enter this world! Come my children!", BroadcastTextId 4703) stays as it is. Group 5 names
-- the sleeper who wakes ($n, Talk's target). D6H's lines are groups 10 and up (its own rev). Rendered by
-- source/npcs/sunken_temple/_common.py creature_text_sql(5709, shade_of_eranikus.TEXTS,
-- shade_of_eranikus.TEXT_COMMENT); lib/test_sunk_shade_of_eranikus.py checks they agree.
DELETE FROM `creature_text` WHERE `CreatureID` = 5709 AND `GroupID` IN (1, 2, 3, 4, 5, 6);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(5709, 1, 0, '%s begins to cast Waking Nightmare. Sleep through it!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Shade of Eranikus (Sunken Temple build D6)'),
(5709, 2, 0, 'You will not wake from this.', 14, 0, 100, 0, 0, 0, 0, 0, 'Shade of Eranikus (Sunken Temple build D6)'),
(5709, 3, 0, '%s sinks into slumber. Something walks out of his dream!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Shade of Eranikus (Sunken Temple build D6)'),
(5709, 4, 0, 'The dream returns to me.', 14, 0, 100, 0, 0, 0, 0, 0, 'Shade of Eranikus (Sunken Temple build D6)'),
(5709, 5, 0, '$n wakes, and the nightmare wakes with them.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Shade of Eranikus (Sunken Temple build D6)'),
(5709, 6, 0, 'Ysera... I kept the watch.', 12, 0, 100, 0, 0, 0, 0, 0, 'Shade of Eranikus (Sunken Temple build D6)');
