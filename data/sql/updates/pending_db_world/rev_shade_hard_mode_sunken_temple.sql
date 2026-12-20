-- Sunken Temple build WP-D6H, Wake the Dreamer (the Shade of Eranikus 5709's hard mode)
-- (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D6H; build spec
-- docs/dungeons/sunken-temple-rework.md S:1419-1465). The C++ is modules/mod-dungeon-bosses src/SunkenTemple
-- shade_of_eranikus_hard_mode.cpp and go_essence_font_wake.cpp; the brood 302175-302177 and the spells 224160-224164
-- are apps/dbc-tools source/npcs/sunken_temple/shade_hard_mode.py. The font's ScriptName is the S0 rev's; no spawn is
-- inserted, moved or deleted here, and the fallback twin GO 301629 is not used (the font carries the option).

-- His hard mode lines (rule 99: yells, type 14), groups 10-12 (D6 owns 0-9; WakeTheDreamerLogic.h
-- WakeTheDreamerTexts): the font is used, a brood wave, stage 2. Rendered by _common.creature_text_sql.
DELETE FROM `creature_text` WHERE `CreatureID` = 5709 AND `GroupID` IN (10, 11, 12);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(5709, 10, 0, 'Who wakes the dreamer? No. No! I was not to be woken!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Shade of Eranikus (Sunken Temple build D6H)'),
(5709, 11, 0, 'Come, my children!', 14, 0, 100, 0, 0, 0, 0, 0, 'Shade of Eranikus (Sunken Temple build D6H)'),
(5709, 12, 0, 'I am awake. And the Nightmare is awake with me.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Shade of Eranikus (Sunken Temple build D6H)');
