-- Zul'Gurub build WP-D4: High Priest Thekal, Zealot Lor'Khan and Zealot Zath (HANDOFF section 3.7.4; build spec
-- docs/dungeons/zul-gurub-rework.md "## High Priest Thekal", "Lines"). Rule 35: the stock groups stay (Thekal 0-2, the
-- zealots 0); the new lines are new groups after the stock max. Df-27: emotes are type 41 (raid boss emote) with
-- TextRange 3 (the whole map); the pull yell reaches the map too. The spells, the spirits 301435-301439 and the
-- zealots' columns are apps/dbc-tools source/npcs/zul_gurub/thekal.py; the group ids are ThekalLogic.h's.
-- D4H (Tigers) adds Thekal's group 8 in its own rev.
DELETE FROM `creature_text` WHERE `CreatureID` = 14509 AND `GroupID` IN (3, 4, 5, 6, 7);
DELETE FROM `creature_text` WHERE `CreatureID` IN (11347, 11348) AND `GroupID` IN (1, 2);
DELETE FROM `creature_text` WHERE `CreatureID` IN (301435, 301436, 301437) AND `GroupID` = 0;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`, `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14509, 3, 0, 'Three were sworn. Three will answer you.', 14, 0, 100, 0, 0, 0, 0, 3, 'High Priest Thekal - Pull'),
(14509, 4, 0, '%s rises. The oath is not done with him!', 41, 0, 100, 0, 0, 0, 0, 3, 'High Priest Thekal - A broken oath (TK1)'),
(14509, 5, 0, 'Shirvallah''s eyes turn to %s!', 41, 0, 100, 0, 0, 0, 0, 3, 'High Priest Thekal - Blessing of Shirvallah (TK3)'),
(14509, 6, 0, '%s roars, and every wound opens!', 41, 0, 100, 0, 0, 0, 0, 3, 'High Priest Thekal - Roar of Shirvallah (TK13)'),
(14509, 7, 0, '%s is lost to the tiger!', 41, 0, 100, 0, 0, 0, 0, 3, 'High Priest Thekal - Hard enrage (TK21)'),
(11347, 1, 0, '%s rises. The oath is not done with him!', 41, 0, 100, 0, 0, 0, 0, 3, 'Zealot Lor''Khan - A broken oath (TK1)'),
(11347, 2, 0, 'Shirvallah''s eyes turn to %s!', 41, 0, 100, 0, 0, 0, 0, 3, 'Zealot Lor''Khan - Blessing of Shirvallah (TK3)'),
(11348, 1, 0, '%s rises. The oath is not done with him!', 41, 0, 100, 0, 0, 0, 0, 3, 'Zealot Zath - A broken oath (TK1)'),
(11348, 2, 0, 'Shirvallah''s eyes turn to %s!', 41, 0, 100, 0, 0, 0, 0, 3, 'Zealot Zath - Blessing of Shirvallah (TK3)'),
(301435, 0, 0, 'The oath calls %s back!', 41, 0, 100, 0, 0, 0, 0, 3, 'Spirit of Thekal - A spirit rises (TK17, hard mode)'),
(301436, 0, 0, 'The oath calls %s back!', 41, 0, 100, 0, 0, 0, 0, 3, 'Spirit of Lor''Khan - A spirit rises (TK17, heroic)'),
(301437, 0, 0, 'The oath calls %s back!', 41, 0, 100, 0, 0, 0, 0, 3, 'Spirit of Zath - A spirit rises (TK17, heroic)');
