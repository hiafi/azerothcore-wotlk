-- Zul'Gurub build WP-D5H: High Priestess Arlokk's hard mode, Bethekk (HANDOFF section 3.7.5; build spec
-- docs/dungeons/zul-gurub-rework.md "## High Priestess Arlokk", "Hard mode" and "Lines"). Rule 35: Arlokk's stock
-- groups 0-2 and D5's 3-13 stay; Bethekk's lines are groups 14-17 (ArlokkHardModeLogic.h Texts), a yell (type 14) and
-- raid boss emotes (type 41) reaching the whole instance (TextRange 3, Df-27). The spells and the Shroud's helper
-- 301452 are apps/dbc-tools source/npcs/zul_gurub/arlokk_hard_mode.py.
DELETE FROM `creature_text` WHERE `CreatureID` = 14515 AND `GroupID` BETWEEN 14 AND 17;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14515, 14, 0, 'You have freed nothing. Bethekk hunts now, and Bethekk sees.', 14, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Arlokk - Bethekk rises (hard mode)'),
(14515, 15, 0, 'Bethekk''s eyes narrow.', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Arlokk - The Gaze at 75 (hard mode)'),
(14515, 16, 0, 'Bethekk feasts on $n!', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Arlokk - The Feast (hard mode)'),
(14515, 17, 0, 'Bethekk''s gaze turns to new prey.', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Arlokk - The Marks pass (hard mode)');
