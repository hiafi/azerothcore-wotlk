-- Scholomance dungeon quests (stage Q60-A; docs/plans/dungeon-quests/dungeon-quests.STAGE-Q60-HANDOFF.md; spec: the
-- Dungeon quests section of docs/dungeons/scholomance-rework.md, approved 2026-12-28, and
-- docs/dungeons/boss-rework-systems.md section 14). The quest NPC (302452 Maelin of Caer Darrow) is apps/dbc-tools
-- source/npcs/scholomance/dungeon_quests.py; the eight new reward items are
-- source/items/x_dungeon_quests_60_b_scholomance.py (the `scholoq_*` keys, predicted ids 77620-77627); the
-- capstone's four stock rewards turn epic in source/items/quest_rewards.lock (13982, 13984, 13986, 14002). The
-- write run, the name guards, the ordering, the deploy gate and the rule that a later change goes in a new file are
-- rev_dungeon_quests_stratholme.sql's.
--
-- Not in this file, on purpose: the stock givers and enders keep their rows (Betina Bigglezink 11035, Magistrate
-- Marduke 11286); Barov Family Fortune (5341, 5343), the Krastinov and Kirtonos quests and 5531's own reputation
-- stay as they are; 5582 Healthy Dragon Scale keeps its prerequisite 5529.

-- ---------------------------------------------------------------------------------------------------------------------
-- 5466 The Lich, Ras Frostwhisper: the open-world capstone (shared doc section 14 rule 1)
-- ---------------------------------------------------------------------------------------------------------------------

-- XP difficulty 7 -> 9. Its chain (after 5465), giver, ender and text stay, and so do its four stock rewards: the
-- choice of Warblade of Caer Darrow, Crown of Caer Darrow and Darrowspike, and Darrowshire Strongguard, which
-- everyone gets on top of the choice (RewardItem1; designer 2026-12-28, decision 10 A).
UPDATE `quest_template` SET `RewardXPDifficulty` = 9
    WHERE `ID` = 5466 AND `RewardXPDifficulty` = 7 AND `RequiredItemId1` = 13626;

-- The tank choice, slot 4: Greaves of Caer Darrow (epic, item level 63).
UPDATE `quest_template` SET
    `RewardChoiceItemID4` = 77620, `RewardChoiceItemQuantity4` = 1
    WHERE `ID` = 5466 AND `RewardItem1` = 14002 AND `RewardChoiceItemID1` = 13982
    AND `RewardChoiceItemID2` = 13986 AND `RewardChoiceItemID3` = 13984 AND `RewardChoiceItemID4` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77620 AND `name` = 'Greaves of Caer Darrow');

-- ---------------------------------------------------------------------------------------------------------------------
-- 5529 Plagued Hatchlings: a dungeon quest
-- ---------------------------------------------------------------------------------------------------------------------

-- 20 kills -> 10 (22 spawn); the Argent Dawn reputation (529, 7) goes (rule 4); the money stays, and the body but for
-- its "Go to the Scholomance" (designer 2026-12-28, decision 12 A).
UPDATE `quest_template` SET `RequiredNpcOrGoCount1` = 10,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `LogDescription` = 'Kill 10 Plagued Hatchlings in the Scholomance.',
    `QuestDescription` = REPLACE(`QuestDescription`, 'Go to the Scholomance and kill as many hatchlings', 'Kill as many hatchlings'),
    `QuestCompletionLog` = 'Return to Maelin of Caer Darrow at the entrance of the Scholomance, or to Betina Bigglezink at Light''s Hope Chapel in Eastern Plaguelands.'
    WHERE `ID` = 5529 AND `RequiredNpcOrGo1` = 10678 AND `RequiredNpcOrGoCount1` = 20 AND `AllowableRaces` = 0
    AND `RewardFactionID1` = 529 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0
    AND `QuestDescription` LIKE '%Go to the Scholomance and kill as many hatchlings%';

-- A green choice of three at item level 55 (stock gives money only): tank, physical damage, healer.
UPDATE `quest_template` SET
    `RewardChoiceItemID1` = 77625, `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 77626, `RewardChoiceItemQuantity2` = 1,
    `RewardChoiceItemID3` = 77627, `RewardChoiceItemQuantity3` = 1
    WHERE `ID` = 5529 AND `RequiredNpcOrGo1` = 10678 AND `RewardItem1` = 0 AND `RewardChoiceItemID1` = 0
    AND `RewardChoiceItemID2` = 0 AND `RewardChoiceItemID3` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77625 AND `name` = 'Boneclutch Belt')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77626 AND `name` = 'Hatchling Hide Gloves')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77627 AND `name` = 'Eggwarden''s Sash');

-- ---------------------------------------------------------------------------------------------------------------------
-- 4771 Dawn's Gambit: a dungeon quest
-- ---------------------------------------------------------------------------------------------------------------------

-- The Argent Dawn reputation goes; new text for the ghost who keeps the crate. Stock kept: the crate handed over on
-- accept (StartItem 12368), the event (Special Flags 2) and Vectus 10432 as objectives, the money, Windreaper and
-- Dancing Sliver.
UPDATE `quest_template` SET
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `LogDescription` = 'Place Dawn''s Gambit in the Viewing Room of the Scholomance, then defeat Vectus.',
    `QuestDescription` = 'The Argent Dawn left this crate with me. It looks like dragon eggs, but there is a device inside, called Dawn''s Gambit.$B$BVectus and his scholars work in the viewing room, deep in the Scholomance. Place the crate there. It will turn on the undead in the room. Then deal with Vectus.',
    `QuestCompletionLog` = 'Return to Maelin of Caer Darrow at the entrance of the Scholomance, or to Betina Bigglezink at Light''s Hope Chapel in Eastern Plaguelands.'
    WHERE `ID` = 4771 AND `StartItem` = 12368 AND `RequiredNpcOrGo1` = 10432 AND `AllowableRaces` = 0
    AND `RewardFactionID1` = 529 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0
    AND `QuestDescription` LIKE 'I''ve placed Dawn''s Gambit in the container you brought to us%';

-- Minimum level 57 -> 55, the Finder's (decision 15 A).
UPDATE `quest_template` SET `MinLevel` = 55 WHERE `ID` = 4771 AND `MinLevel` = 57;

-- Its prerequisite 5531 goes, and 5531 no longer names it as its RewardNextQuest, or taking 4771 inside first would
-- lock a player out of 5531 (Player::SatisfyQuestNextChain).
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 4771 AND `PrevQuestID` = 5531;
UPDATE `quest_template` SET `RewardNextQuest` = 0 WHERE `ID` = 5531 AND `RewardNextQuest` = 4771;

-- The turn-in is read by Betina, who built the device, and by Maelin, who did not: "my device" becomes "the
-- device".
UPDATE `quest_offer_reward` SET `RewardText` = REPLACE(`RewardText`, 'maybe my device wasn''t', 'maybe the device wasn''t')
    WHERE `ID` = 4771 AND `RewardText` LIKE '%maybe my device wasn''t the success I had hoped%';

-- ---------------------------------------------------------------------------------------------------------------------
-- 90128 School's Out (new)
-- ---------------------------------------------------------------------------------------------------------------------

-- Kill Darkmaster Gandling (1853; the heroic body keeps the normal entry on the object, so either credits). Quest
-- level 60, minimum 55, XP difficulty 7, no money, neutral, sharable (Flags 8), QuestSortID 2057 (Scholomance),
-- QuestInfoID 81 (Dungeon). A blue choice of four at item level 60: Headmaster's Seal (tank), Expulsion Notice
-- (physical), Gandling's Lost Lecture (caster), Truant's Wraps (healer). Upsert: quest_template rows are never
-- deleted (codestyle-sql not_delete).
INSERT INTO `quest_template` (`ID`, `QuestType`, `QuestLevel`, `MinLevel`, `QuestSortID`, `QuestInfoID`,
    `RewardXPDifficulty`, `RewardMoney`, `Flags`, `RewardChoiceItemID1`, `RewardChoiceItemQuantity1`,
    `RewardChoiceItemID2`, `RewardChoiceItemQuantity2`, `RewardChoiceItemID3`, `RewardChoiceItemQuantity3`,
    `RewardChoiceItemID4`, `RewardChoiceItemQuantity4`, `AllowableRaces`, `LogTitle`, `LogDescription`,
    `QuestDescription`, `AreaDescription`, `QuestCompletionLog`, `RequiredNpcOrGo1`, `RequiredNpcOrGo2`,
    `RequiredNpcOrGo3`, `RequiredNpcOrGo4`, `RequiredNpcOrGoCount1`, `RequiredNpcOrGoCount2`, `RequiredNpcOrGoCount3`,
    `RequiredNpcOrGoCount4`, `ObjectiveText1`, `ObjectiveText2`, `ObjectiveText3`, `ObjectiveText4`,
    `VerifiedBuild`) VALUES
(90128, 2, 60, 55, 2057, 81, 7, 0, 8, 77621, 1, 77622, 1, 77623, 1, 77624, 1, 0,
    'School''s Out',
    'Kill Darkmaster Gandling in the Scholomance.',
    'This was our home before it was a school. They hold their lessons in our halls, and we were the lesson.$B$BThe headmaster is called Gandling. Every student who learned to raise the dead here learned it under him. Find him below, $N, and end his classes for good.',
    '',
    'Return to Maelin of Caer Darrow at the entrance of the Scholomance.',
    1853, 0, 0, 0, 1, 0, 0, 0, '', '', '', '', 0)
    ON DUPLICATE KEY UPDATE `QuestType` = VALUES(`QuestType`), `QuestLevel` = VALUES(`QuestLevel`),
    `MinLevel` = VALUES(`MinLevel`), `QuestSortID` = VALUES(`QuestSortID`), `QuestInfoID` = VALUES(`QuestInfoID`),
    `RewardXPDifficulty` = VALUES(`RewardXPDifficulty`), `RewardMoney` = VALUES(`RewardMoney`),
    `Flags` = VALUES(`Flags`), `RewardChoiceItemID1` = VALUES(`RewardChoiceItemID1`),
    `RewardChoiceItemQuantity1` = VALUES(`RewardChoiceItemQuantity1`),
    `RewardChoiceItemID2` = VALUES(`RewardChoiceItemID2`),
    `RewardChoiceItemQuantity2` = VALUES(`RewardChoiceItemQuantity2`),
    `RewardChoiceItemID3` = VALUES(`RewardChoiceItemID3`),
    `RewardChoiceItemQuantity3` = VALUES(`RewardChoiceItemQuantity3`),
    `RewardChoiceItemID4` = VALUES(`RewardChoiceItemID4`),
    `RewardChoiceItemQuantity4` = VALUES(`RewardChoiceItemQuantity4`),
    `AllowableRaces` = VALUES(`AllowableRaces`), `LogTitle` = VALUES(`LogTitle`),
    `LogDescription` = VALUES(`LogDescription`), `QuestDescription` = VALUES(`QuestDescription`),
    `AreaDescription` = VALUES(`AreaDescription`), `QuestCompletionLog` = VALUES(`QuestCompletionLog`),
    `RequiredNpcOrGo1` = VALUES(`RequiredNpcOrGo1`), `RequiredNpcOrGo2` = VALUES(`RequiredNpcOrGo2`),
    `RequiredNpcOrGo3` = VALUES(`RequiredNpcOrGo3`), `RequiredNpcOrGo4` = VALUES(`RequiredNpcOrGo4`),
    `RequiredNpcOrGoCount1` = VALUES(`RequiredNpcOrGoCount1`),
    `RequiredNpcOrGoCount2` = VALUES(`RequiredNpcOrGoCount2`),
    `RequiredNpcOrGoCount3` = VALUES(`RequiredNpcOrGoCount3`),
    `RequiredNpcOrGoCount4` = VALUES(`RequiredNpcOrGoCount4`);

-- The reward items of 90128 exist (the fail-closed name guard): without them the new quest's choice is cleared,
-- never left pointing at another item.
UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0, `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0,
    `RewardChoiceItemID4` = 0, `RewardChoiceItemQuantity4` = 0
    WHERE `ID` = 90128 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77621 AND `name` = 'Headmaster''s Seal')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77622 AND `name` = 'Expulsion Notice')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77623 AND `name` = 'Gandling''s Lost Lecture')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77624 AND `name` = 'Truant''s Wraps'));

DELETE FROM `quest_template_addon` WHERE `ID` = 90128;
INSERT INTO `quest_template_addon` (`ID`, `SpecialFlags`) VALUES
(90128, 0);

DELETE FROM `quest_request_items` WHERE `ID` = 90128;
INSERT INTO `quest_request_items` (`ID`, `EmoteOnComplete`, `EmoteOnIncomplete`, `CompletionText`, `VerifiedBuild`)
    VALUES
(90128, 1, 1, 'Does the headmaster still hold his classes, $N?', 0);

DELETE FROM `quest_offer_reward` WHERE `ID` = 90128;
INSERT INTO `quest_offer_reward` (`ID`, `Emote1`, `RewardText`, `VerifiedBuild`) VALUES
(90128, 1, 'It is quiet down there. I had forgotten what that sounded like. Take this, with the thanks of Caer Darrow.', 0);

-- ---------------------------------------------------------------------------------------------------------------------
-- The quest NPC: 302452 Maelin of Caer Darrow (the entrance)
-- ---------------------------------------------------------------------------------------------------------------------

-- TODO(designer .gps): the spawn waits for the designer's in-game spot. To add it: fill the X, Y, Z, O of each row
-- in from `.gps` and uncomment the block (nothing else changes: the guids are reserved in ids.yaml, the world file
-- already declares the spawns and keeps them off heroic). lib/test_dungeon_quests_60.py skips its spawn check while
-- the block is commented, checks the rows once it is not, and fails with DQ60_REQUIRE_DEPLOY=1 while a spawn is
-- missing.
-- BEGIN SPAWN TODO
-- DELETE FROM `creature` WHERE `guid` IN (3024520) AND `id` IN (302452);
-- INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
--     `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `currentwaypoint`,
--     `curhealth`, `curmana`, `MovementType`, `npcflag`, `unit_flags`, `dynamicflags`, `ScriptName`, `VerifiedBuild`,
--     `CreateObject`, `Comment`) VALUES
-- (3024520, 302452, 289, 0, 0, 1, 1, 0, X, Y, Z, O, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
--     'Scholomance Q60: Maelin of Caer Darrow, the entrance quest giver');
-- END SPAWN TODO

-- Starters and enders. The stock givers and enders keep their rows.
DELETE FROM `creature_queststarter` WHERE `id` = 302452;
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES
(302452, 5529),
(302452, 4771),
(302452, 90128);

DELETE FROM `creature_questender` WHERE `id` = 302452;
INSERT INTO `creature_questender` (`id`, `quest`) VALUES
(302452, 5529),
(302452, 4771),
(302452, 90128);
