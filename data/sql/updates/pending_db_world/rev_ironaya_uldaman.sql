-- Uldaman build WP-D3: Ironaya (7228), the rows dbc-tools cannot declare (.agents/plans/uldaman-build/
-- uldaman-build.HANDOFF.md s3.5 row D3, rules 2, 33 and 35; build spec docs/dungeons/uldaman-rework.md "Ironaya",
-- Text). Her template (boss_ironaya_rework, AIName '', health, immunity 1972, flags), the Keeper's Conduit 301220, the
-- rune stalker 301221 and the spells 214820-214843 are apps/dbc-tools source/npcs/uldaman/ironaya.py; her stock SmartAI
-- rows and the Keystone's walk row 6 go with WP-S0's rev_skeleton_uldaman.sql (s7 #13 B). Her loot and equipment are
-- untouched.

-- The texts. The stock group 0 ("None may steal the secrets of the Makers!", yell, sound 5851, broadcast 3261) stays as
-- it is (rule 33): the Keystone's SmartAI says it at her release. New: the hammer emotes (IR2), the Judgment yell
-- (IR3), the reshuffle emote (IR1), the Conduit's rise emote and its kill yell (IR6, heroic) and her death yell; the
-- boss emotes are type 41 (center-screen and in the raid warning area, rule 2).
DELETE FROM `creature_text` WHERE `CreatureID` = 7228 AND `GroupID` BETWEEN 1 AND 7;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(7228, 1, 0, '%s raises a hammer of |cFFFFD100Holy|r light!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ironaya - Hammer of the Makers, Holy (IR2)'),
(7228, 2, 0, '%s raises a hammer of |cFFB060FFArcane|r light!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ironaya - Hammer of the Makers, Arcane (IR2)'),
(7228, 3, 0, 'Stand in the light you were given, or be judged!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Ironaya - Judgment (IR3)'),
(7228, 4, 0, 'The Makers\' lights shift among the intruders!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ironaya - Infusion reshuffle (IR1)'),
(7228, 5, 0, 'A Keeper\'s Conduit rises from the floor, humming with power from below!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ironaya - the Keeper\'s Conduit rises (IR6, heroic)'),
(7228, 6, 0, 'The Conduit... the Keeper will know...', 14, 0, 100, 0, 0, 0, 0, 0,
    'Ironaya - the Keeper\'s Conduit killed: the hard mode latch (IR6, heroic)'),
(7228, 7, 0, 'Intruders... in the halls of the Makers... Keeper, wake!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Ironaya - death');
