-- Uldaman build WP-D9H: The Makers' Lights (Archaedas's heroic hard mode), the rows dbc-tools cannot declare
-- (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.5 row D9H, s3.7, rule 33; build spec
-- docs/dungeons/uldaman-rework.md "Archaedas", Text lines 7-10). The spells 215120-215124 and the wall stalker 301256
-- are apps/dbc-tools source/npcs/uldaman/archaedas_hard_mode.py; the package is modules/mod-dungeon-bosses
-- src/Uldaman/archaedas_hard_mode.cpp. Lines 0-3 are stock, 4-6 and 11 are D9's (rev_archaedas_uldaman.sql).

-- The hard mode's lines: the HM1 reshuffle (said by the Makers' Lights Infusion frame), the HM3 hammers naming their
-- color (the spec's text colors, V's HOLY_TEXT_COLOR / ARCANE_TEXT_COLOR), the HM4 Wall of Stone at 25%. Boss emotes
-- are type 41 (rule 2), the yell 14.
DELETE FROM `creature_text` WHERE `CreatureID` = 2748 AND `GroupID` IN (7, 8, 9, 10);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(2748, 7, 0, 'The Makers\' lights shift among the intruders!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Archaedas - the Makers\' Lights, Infusion reshuffle (HM1)'),
(2748, 8, 0, '%s calls down a hammer of |cFFFFD100Holy|r light!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Archaedas - the Makers\' Lights, Holy hammer (HM3)'),
(2748, 9, 0, '%s calls down a hammer of |cFFB060FFArcane|r light!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Archaedas - the Makers\' Lights, Arcane hammer (HM3)'),
(2748, 10, 0, 'All of you! Wake! Not one step further!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Archaedas - the Makers\' Lights, the Wall of Stone (HM4)');
