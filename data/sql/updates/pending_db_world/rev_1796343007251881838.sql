-- Zul'Gurub build WP-D1: High Priestess Jeklik (14517), the rows dbc-tools cannot declare
-- (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.1, s3.5 rules 2 and 35, Df-27; build spec
-- docs/dungeons/zul-gurub-rework.md "## High Priestess Jeklik", "Lines"). Her binding, spells 215400-215425 and kit
-- creatures 301400-301403 are apps/dbc-tools source/npcs/zul_gurub/jeklik.py; JeklikLogic.h names every group below.
-- No spawn, no flags_extra (INSTANCE_BIND stays, s7 #1 B), no SmartAI.

-- Her texts: groups 0-4 are stock and untouched (rule 35). 5 and 6 are the stock emotes 3 and 4 made raid-wide
-- (type 41, the whole instance, Df-27), reusing their BroadcastTextIds; 7-9 are new. 10 is reserved for D1H's
-- "Hir'eek... take me!" (its own rev).
DELETE FROM `creature_text` WHERE `CreatureID` = 14517 AND `GroupID` IN (5, 6, 7, 8, 9);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14517, 5, 0, '%s emits a deafening shriek!', 41, 0, 100, 0, 0, 0, 10370, 3,
    'High Priestess Jeklik - Deafening Shriek, each takeoff (JK2; stock group 3 raid-wide)'),
(14517, 6, 0, '%s begins to cast a Great Heal!', 41, 0, 100, 0, 0, 0, 10494, 3,
    'High Priestess Jeklik - Great Heal (JK7; stock group 4 raid-wide)'),
(14517, 7, 0, '%s wheels in the dark and dives!', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Jeklik - Dive, the first of each bombing run (JK3)'),
(14517, 8, 0, '%s carries $n into the air to feed!', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Jeklik - Snatch (JK13, heroic)'),
(14517, 9, 0, '%s is lost to the frenzy!', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Jeklik - the hard enrage at 6:00 (JK1)');

-- The flyers (Flight 1 DisableGravity like the stock bat 11368, 2 CanFly for the riders and the shade); the fire
-- stalker stands on the floor.
DELETE FROM `creature_template_movement` WHERE `CreatureId` IN (301400, 301401, 301402);
INSERT INTO `creature_template_movement` (`CreatureId`, `Ground`, `Swim`, `Flight`, `Rooted`, `Chase`, `Random`,
    `InteractionPauseTimer`) VALUES
(301400, 1, 0, 2, 0, 0, 0, NULL),
(301401, 1, 0, 1, 0, 0, 0, NULL),
(301402, 1, 0, 2, 0, 0, 0, NULL);
