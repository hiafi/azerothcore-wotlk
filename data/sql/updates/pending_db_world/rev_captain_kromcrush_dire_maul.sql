-- Dire Maul build WP-D14: Captain Kromcrush (14325), North (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md
-- s3.5 D14 digest, s3.8, s7 #27 A; build spec docs/dungeons/dire-maul-3-north.md "Captain Kromcrush"). His template
-- binding, health, the squad copies 301710-301715 and his spells are apps/dbc-tools rows
-- (source/npcs/dire_maul/captain_kromcrush.py); the fight is modules/mod-dungeon-bosses
-- src/DireMaul/boss_captain_kromcrush_rework.cpp. Live rows read with SELECT on 2026-12-07.

-- His stock SmartAI goes (the script replaces it, rule 9): row 0 the aggro say, 1 Mortal Cleave 22859, 2 Frightening
-- Shout 19134, 3-4 Call Reavers 22860 and its yell at 75%, 5-6 Retaliation 22857 and its emote at 30%, 7-14 the Ogre
-- Suit talk (menu 5738: close, say 3, flags, passive, active, npcflag 0, Enrage 8599, the timed walk), 15-18 the walk
-- (waypoint path 14325, its say at WP 69 and the npcflags back at WP 76), 19-20 faction 45 and npcflag 3 once the
-- King is dead (the script keeps both), 21 npcflag 1 at each reset (kept by the script), 22 the tribute counter at
-- his death (retired, s7 #17 A). No action lists. The two conditions on rows 19-20 go with them; his gossip
-- conditions (menus 5739, 5738) stay. The waypoint path 14325 stays unused.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 14325 AND `source_type` = 0 AND `id` BETWEEN 0 AND 22;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceEntry` = 14325 AND `SourceGroup` IN (20, 21);

-- His lines (KromcrushLogic.h KromcrushTexts, 0-based): groups 0-4 are stock (0 the aggro say and 1 the call yell
-- are used; 2-4 the Retaliation emote and the suit walk's lines are kept and unused). Yells type 14.
DELETE FROM `creature_text` WHERE `CreatureID` = 14325 AND `GroupID` BETWEEN 5 AND 21;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14325, 5, 0, 'Shields up, you lumps!', 14, 0, 100, 0, 0, 0, 0, 0, 'Captain Kromcrush - CK3 Shields Up'),
(14325, 6, 0, 'Get da little one!', 14, 0, 100, 0, 0, 0, 0, 0, 'Captain Kromcrush - CK4 Get Da Little One'),
(14325, 7, 0, 'Smash ''em! Smash ''em all!', 14, 0, 100, 0, 0, 0, 0, 0, 'Captain Kromcrush - CK5 Smash ''Em'),
(14325, 8, 0, 'Hey! Kromcrush was talkin''!', 14, 0, 100, 0, 0, 0, 0, 0, 'Captain Kromcrush - an order stopped'),
(14325, 9, 0, 'Dat was a good one!', 14, 0, 100, 0, 0, 0, 0, 0, 'Captain Kromcrush - CK7 a squad ogre dies'),
(14325, 10, 0, 'Dat just a dog.', 14, 0, 100, 0, 0, 0, 0, 0, 'Captain Kromcrush - CK7 a Mastiff dies'),
(14325, 11, 0, 'Hey! Kromcrush not call you yet!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Captain Kromcrush - CK2 a group pulled early'),
(14325, 12, 0, '...Where everybody go?', 14, 0, 100, 0, 0, 0, 0, 0,
    'Captain Kromcrush - an order with no one to hear it'),
(14325, 13, 0, 'Whole squad down and you still standin''. Kromcrush got nobody left to order. You win.', 14, 0,
    100, 0, 0, 0, 0, 0, 'Captain Kromcrush - CK8 yield'),
(14325, 14, 0, 'Tell da king... Kromcrush tried.', 14, 0, 100, 0, 0, 0, 0, 0, 'Captain Kromcrush - death'),
(14325, 15, 0, 'Prisoners? Your face stickin'' out da neck hole! Now YOU da prisoner!', 14, 0, 100, 0, 0, 0, 0,
    0, 'Captain Kromcrush - the Ogre Suit talk: he sees through it and attacks'),
(14325, 16, 0, 'Again!', 14, 0, 100, 0, 0, 0, 0, 0, 'Captain Kromcrush - Da Court HM15 the replay'),
(14325, 17, 0, 'Backwards!', 14, 0, 100, 0, 0, 0, 0, 0, 'Captain Kromcrush - Da Court HM15 the replay reversed'),
(14325, 18, 0, 'Stomp!', 14, 0, 100, 0, 0, 0, 0, 0, 'Captain Kromcrush - Da Court HM14 Stomp'),
(14325, 19, 0, 'Close in!', 14, 0, 100, 0, 0, 0, 0, 0, 'Captain Kromcrush - Da Court HM14 Close in'),
(14325, 20, 0, 'Split!', 14, 0, 100, 0, 0, 0, 0, 0, 'Captain Kromcrush - Da Court HM14 Split'),
(14325, 21, 0, 'Charge!', 14, 0, 100, 0, 0, 0, 0, 0, 'Captain Kromcrush - Da Court HM14 Charge');

-- The squad (s7 #27 A: 19 script copies in four ranks behind him) replaces the stock hall garrison and the two
-- Reavers before him (the spec's count: five Captains, two Reavers, the Mage-Lord and seven of the nine Mastiffs in
-- the hall, the two Reavers in front, one Captain and one Reaver added). Those 17 spawns are hidden (spawnMask 0;
-- designer question 1); the two Mastiffs 248089 and 248091 by the south wall stay as trash. No formation, pool, guid
-- SmartAI, addon or linked respawn refers to any of them. Each guid is checked with its stock entry.
UPDATE `creature` SET `spawnMask` = 0 WHERE `map` = 429 AND `id` = 11445
    AND `guid` IN (247760, 247761, 247762, 247763, 247764);
UPDATE `creature` SET `spawnMask` = 0 WHERE `map` = 429 AND `id` = 11450 AND `guid` IN (248196, 248197, 248198, 248201);
UPDATE `creature` SET `spawnMask` = 0 WHERE `map` = 429 AND `id` = 11444 AND `guid` IN (247752);
UPDATE `creature` SET `spawnMask` = 0 WHERE `map` = 429 AND `id` = 13036
    AND `guid` IN (248083, 248084, 248085, 248086, 248087, 248088, 248090);
