-- Uldaman build WP-D2: the Lost Dwarves (Baelog 6906, Eric "The Swift" 6907, Olaf 6908), the rows dbc-tools cannot
-- declare (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.5 row D2, rules 33 and 35, s7 #12 A; build spec
-- docs/dungeons/uldaman-rework.md "## The Lost Dwarves", Text). Their templates (the scripts, faction 35, Baelog's
-- npcflag 3 and gossip_menu_id 5300023, health, immunity 1972, flags) and the spells 214780-214802 are apps/dbc-tools
-- source/npcs/uldaman/lost_dwarves.py; their SmartAI rows go with WP-S0's rev_skeleton_uldaman.sql. Their loot is
-- untouched (WP-L). None of the three had stock texts, gossip or npc_text (SELECT 2026-11-27).

-- The texts (SP's lines as written). Yells type 14, boss emotes type 41 (rule 2: center-screen and in the raid
-- warning area). Groups per unit as LostDwarvesLogic.h names them.
DELETE FROM `creature_text` WHERE `CreatureID` IN (6906, 6907, 6908);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(6908, 0, 0, 'We found it first! Get your own!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Olaf - aggro (the start)'),
(6908, 1, 0, 'Your turn, Baelog!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Olaf - Switch Viking, the swap call (LD1)'),
(6908, 2, 0, 'Olaf, shield! Eric, go!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Olaf - the Shield Bounce call (LD5, heroic)'),
(6908, 3, 0, '%s is dazed!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Olaf - his call interrupted (LD5, heroic)'),
(6906, 0, 0, 'Your turn, Eric!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Baelog - Switch Viking, the swap call (LD1)'),
(6906, 1, 0, 'Shield up, Olaf! Over the top!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Baelog - the Over the Top call (LD5, heroic)'),
(6906, 2, 0, '%s is dazed!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Baelog - his call interrupted (LD5, heroic)'),
(6906, 3, 0, 'Lost... again...', 14, 0, 100, 0, 0, 0, 0, 0,
    'Baelog - death (the three die together)'),
(6907, 0, 0, 'Your turn, Olaf!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Eric - Switch Viking, the swap call (LD1)'),
(6907, 1, 0, 'Pin ''im, Baelog! I''m going in!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Eric - the Pin and Charge call (LD5, heroic)'),
(6907, 2, 0, '%s is dazed!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Eric - his call interrupted (LD5, heroic)');

-- Baelog's start (s7 #12 A): his greeting and the one option that turns the three hostile (boss_baelog_rework's
-- sGossipSelect, menu 5300023 option 0; his quests 2398 and 2240 show beside it). Ids reserved by the handoff (s3.3);
-- free on 2026-11-27 (the highest live rows 5300022 and 900029).
DELETE FROM `npc_text` WHERE `ID` = 900030;
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`,
    `Probability0`) VALUES
(900030, 'Treasure hunters, eh? We were through that Seal first, $c. The dig is ours, and so is that chest.',
    'Treasure hunters, eh? We were through that Seal first, $c. The dig is ours, and so is that chest.', 1);

DELETE FROM `gossip_menu` WHERE `MenuID` = 5300023;
INSERT INTO `gossip_menu` (`MenuID`, `TextID`) VALUES
(5300023, 900030);

DELETE FROM `gossip_menu_option` WHERE `MenuID` = 5300023;
INSERT INTO `gossip_menu_option` (`MenuID`, `OptionID`, `OptionIcon`, `OptionText`, `OptionBroadcastTextID`,
    `OptionType`, `OptionNpcFlag`, `ActionMenuID`, `ActionPoiID`, `BoxCoded`, `BoxMoney`, `BoxText`,
    `BoxBroadcastTextID`, `VerifiedBuild`) VALUES
(5300023, 0, 0, 'We came for that Medallion.', 0, 1, 1, 0, 0, 0, 0, '', 0, 0);
