-- Stratholme dungeon quests (stage Q60-A; docs/plans/dungeon-quests/dungeon-quests.STAGE-Q60-HANDOFF.md; spec: the
-- Dungeon quests section of docs/dungeons/stratholme-rework.md, approved 2026-12-28, and
-- docs/dungeons/boss-rework-systems.md section 14). The quest NPCs (302450 Argent Agent Dovrel, 302451 Argent Agent
-- Merrin) are apps/dbc-tools source/npcs/stratholme/dungeon_quests.py; the fourteen new reward items are
-- source/items/x_dungeon_quests_60_a_stratholme.py. The item_template, item_dbc and Item.dbc rows, the
-- creature_template rows and the item ids are the deploy's write run; this file is named so it sorts after every
-- `rev_<digits>.sql`.
--
-- The reward items are set by id, never looked up by name: the ids are the ones the write run mints for the
-- `stratq_*` keys (predicted 77606-77619, the next after the Molten Core gear's last, 77605). Each reward UPDATE
-- carries a fail-closed name guard: it applies only when item_template.entry N already has the expected name, so a
-- shifted id leaves the stock rewards, never another item. The stock half of a change (counts, reputation, chains,
-- text) is its own UPDATE.
--
-- Ordering: the write run must mint the items before db-import applies this file (AC's updater records the file
-- once it is applied). lib/test_dungeon_quests_60.py with DQ60_REQUIRE_DEPLOY=1, between the write run and
-- db-import, is the gate. Recovery if an import ever comes first: a new follow-up file. For the stock quests it reruns
-- the name-guarded UPDATEs. For the new quests (90127-90131) a rerun restores nothing, because their guarded UPDATE only
-- clears the choice: the follow-up must set their RewardChoiceItemID and quantity columns itself.
--
-- Every UPDATE is guarded on the stock values it replaces, so it changes nothing once applied: a text or value
-- change after the first import goes in a new file, not here.
--
-- Not in this file, on purpose: the stock givers and enders keep their rows (Leonid Barthalomew 11036, Betina
-- Bigglezink 11035, Duke Zverenhoff 11039; faction 794, hostile to neither side); Aurius's quests 5122 and 5125 and
-- every other stock quest stay as they are; 5262's RewardNextQuest 5263 stays (both are open world). Scourge Data
-- 176249 needs no change: it is a chest that is not consumed and restocks 1 sec after each looting, so every player
-- on 5213 loots a copy.

-- ---------------------------------------------------------------------------------------------------------------------
-- 5263 Above and Beyond: the open-world capstone (shared doc section 14 rule 1)
-- ---------------------------------------------------------------------------------------------------------------------

-- XP difficulty 7 -> 9. Its chain (after 5262), giver and ender, Argent Dawn reputation, and text stay.
UPDATE `quest_template` SET `RewardXPDifficulty` = 9
    WHERE `ID` = 5263 AND `RewardXPDifficulty` = 7 AND `RequiredItemId1` = 13251;

-- An epic choice of five, one per role (stock gives no item): tank, Strength, Agility, caster, healer.
UPDATE `quest_template` SET
    `RewardChoiceItemID1` = 77606, `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 77607, `RewardChoiceItemQuantity2` = 1,
    `RewardChoiceItemID3` = 77608, `RewardChoiceItemQuantity3` = 1,
    `RewardChoiceItemID4` = 77609, `RewardChoiceItemQuantity4` = 1,
    `RewardChoiceItemID5` = 77610, `RewardChoiceItemQuantity5` = 1
    WHERE `ID` = 5263 AND `RequiredItemId1` = 13251 AND `RewardItem1` = 0 AND `RewardChoiceItemID1` = 0
    AND `RewardChoiceItemID2` = 0 AND `RewardChoiceItemID3` = 0 AND `RewardChoiceItemID4` = 0
    AND `RewardChoiceItemID5` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77606 AND `name` = 'Oathkeeper''s Aegis')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77607 AND `name` = 'Greathelm of the Broken Crusade')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77608 AND `name` = 'Zverenhoff''s Reach')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77609 AND `name` = 'Cowl of the Burning City')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77610 AND `name` = 'Lightbringer''s Mantle');

-- ---------------------------------------------------------------------------------------------------------------------
-- 5243 Houses of the Holy: a dungeon quest (Main Gate)
-- ---------------------------------------------------------------------------------------------------------------------

-- 5 Stratholme Holy Water -> 2; the Argent Dawn reputation (529, 7) goes (rule 4). A new body: the stock one is Leonid's
-- alone ("my undeath") and sends the player to Stratholme; Dovrel speaks it too (designer 2026-12-28, decisions 11 A and
-- 12 A). The stock greens, potions and money stay.
UPDATE `quest_template` SET `RequiredItemCount1` = 2,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `LogDescription` = 'Search the supply crates of Stratholme and recover 2 Stratholme Holy Water.',
    `QuestDescription` = 'The Scourge took Stratholme before we could empty our stores. Our surplus of holy water is still in there, packed in supply crates, and the dead dare not touch it.$B$BThe Argent Dawn needs that water, $r. Search the supply crates and recover what you can.',
    `QuestCompletionLog` = 'Return to Argent Agent Dovrel at the Main Gate of Stratholme, or to Leonid Barthalomew the Revered at Light''s Hope Chapel in Eastern Plaguelands.'
    WHERE `ID` = 5243 AND `RequiredItemId1` = 13180 AND `RequiredItemCount1` = 5 AND `AllowableRaces` = 0
    AND `RewardFactionID1` = 529 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0
    AND `QuestDescription` LIKE 'I look at my undeath as a malady%';

-- Seven more Stratholme Supply Crates (the stock 176224: loot 13646, 1 to 2 Holy Water each) on the Main Gate side.
-- Holy water is an ordinary item: only the player who opens a crate gets it. Five players need 10, and the six
-- stock crates on this side (guids 20959, 20960, 21115, 21156, 22023, 22033) are only sure to hold 6; thirteen are
-- sure to hold 13. Spots measured in the collision model and navmesh (the STAGE-Q60-A report lists them for a GM
-- check): 1 yd off a building wall, facing away from it, on flat open ground the navmesh reaches, 12 yd or more
-- outside every boss arena, 9 yd or more from any other object, 8 yd or more from any hostile spawn and 9 yd or
-- more from any patrol path. spawnMask 3 and respawn 86400, like the stock crates.
DELETE FROM `gameobject` WHERE `guid` BETWEEN 3024500 AND 3024506 AND `id` = 176224;
INSERT INTO `gameobject` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `position_x`,
    `position_y`, `position_z`, `orientation`, `rotation0`, `rotation1`, `rotation2`, `rotation3`, `spawntimesecs`,
    `animprogress`, `state`, `ScriptName`, `VerifiedBuild`, `Comment`) VALUES
(3024500, 176224, 329, 0, 0, 3, 1, 3502.50, -3293.71, 131.13, 4.712, 0, 0, 0.707244, -0.706969, 86400, 100, 1,
    '', 0, 'Stratholme Q60: Supply Crate 1, King''s Square, west'),
(3024501, 176224, 329, 0, 0, 3, 1, 3570.42, -3356.96, 131.06, 2.618, 0, 0, 0.965927, 0.258816, 86400, 100, 1,
    '', 0, 'Stratholme Q60: Supply Crate 2, King''s Square, east'),
(3024502, 176224, 329, 0, 0, 3, 1, 3646.50, -3318.02, 124.47, 4.843, 0, 0, 0.659454, -0.751745, 86400, 100, 1,
    '', 0, 'Stratholme Q60: Supply Crate 3, Crusaders'' Square, south street'),
(3024503, 176224, 329, 0, 0, 3, 1, 3685.64, -3317.58, 127.00, 2.618, 0, 0, 0.965927, 0.258816, 86400, 100, 1,
    '', 0, 'Stratholme Q60: Supply Crate 4, the Market Row side'),
(3024504, 176224, 329, 0, 0, 3, 1, 3668.47, -3274.49, 127.72, 6.021, 0, 0, 0.130717, -0.991420, 86400, 100, 1,
    '', 0, 'Stratholme Q60: Supply Crate 5, north of the Market Row side'),
(3024505, 176224, 329, 0, 0, 3, 1, 3708.49, -3275.99, 129.87, 2.618, 0, 0, 0.965927, 0.258816, 86400, 100, 1,
    '', 0, 'Stratholme Q60: Supply Crate 6, the north-east street'),
(3024506, 176224, 329, 0, 0, 3, 1, 3703.09, -3450.34, 130.87, 4.974, 0, 0, 0.608836, -0.793296, 86400, 100, 1,
    '', 0, 'Stratholme Q60: Supply Crate 7, the passage south of The Unforgiven');

-- ---------------------------------------------------------------------------------------------------------------------
-- 90127 The Crusade's True Master (new; Main Gate)
-- ---------------------------------------------------------------------------------------------------------------------

-- Kill Balnazzar (10813). He is Grand Crusader Dathrohan 10812 after Creature::UpdateEntry: he cannot die before
-- the change (boss_dathrohan_balnazzar_rework.cpp clamps his health at 1), and the kill credits the changed entry
-- 10813 (Player::KilledMonsterCredit takes the creature's GetEntry()); the heroic body keeps the normal entry on
-- the object. Quest level 60, minimum 55, XP difficulty 7, no money, neutral, sharable (Flags 8), QuestSortID 2017
-- (Stratholme), QuestInfoID 81 (Dungeon). A blue choice of four at item level 60: Bastion Gatekeeper's Band (tank),
-- Chain of the Unmasked (physical), Shroud of the False Crusade (caster), Lightkeeper's Wraps (healer). Upsert:
-- quest_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `quest_template` (`ID`, `QuestType`, `QuestLevel`, `MinLevel`, `QuestSortID`, `QuestInfoID`,
    `RewardXPDifficulty`, `RewardMoney`, `Flags`, `RewardChoiceItemID1`, `RewardChoiceItemQuantity1`,
    `RewardChoiceItemID2`, `RewardChoiceItemQuantity2`, `RewardChoiceItemID3`, `RewardChoiceItemQuantity3`,
    `RewardChoiceItemID4`, `RewardChoiceItemQuantity4`, `AllowableRaces`, `LogTitle`, `LogDescription`,
    `QuestDescription`, `AreaDescription`, `QuestCompletionLog`, `RequiredNpcOrGo1`, `RequiredNpcOrGo2`,
    `RequiredNpcOrGo3`, `RequiredNpcOrGo4`, `RequiredNpcOrGoCount1`, `RequiredNpcOrGoCount2`, `RequiredNpcOrGoCount3`,
    `RequiredNpcOrGoCount4`, `ObjectiveText1`, `ObjectiveText2`, `ObjectiveText3`, `ObjectiveText4`,
    `VerifiedBuild`) VALUES
(90127, 2, 60, 55, 2017, 81, 7, 0, 8, 77611, 1, 77612, 1, 77613, 1, 77614, 1, 0,
    'The Crusade''s True Master',
    'Kill Balnazzar in the Scarlet Bastion of Stratholme.',
    'The Scarlet Crusade still holds the Bastion, and its Grand Crusader gives orders to burn anyone who comes near. I knew Saidan Dathrohan. The man giving those orders is not him.$B$BGo into the Bastion, $N. Face the Grand Crusader, and kill whatever is wearing his face.',
    '',
    'Return to Argent Agent Dovrel at the Main Gate of Stratholme.',
    10813, 0, 0, 0, 1, 0, 0, 0, '', '', '', '', 0)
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

-- The reward items of 90127 exist (the fail-closed name guard): without them the new quest's choice is cleared,
-- never left pointing at another item.
UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0, `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0,
    `RewardChoiceItemID4` = 0, `RewardChoiceItemQuantity4` = 0
    WHERE `ID` = 90127 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77611 AND `name` = 'Bastion Gatekeeper''s Band')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77612 AND `name` = 'Chain of the Unmasked')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77613 AND `name` = 'Shroud of the False Crusade')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77614 AND `name` = 'Lightkeeper''s Wraps'));

DELETE FROM `quest_template_addon` WHERE `ID` = 90127;
INSERT INTO `quest_template_addon` (`ID`, `SpecialFlags`) VALUES
(90127, 0);

DELETE FROM `quest_request_items` WHERE `ID` = 90127;
INSERT INTO `quest_request_items` (`ID`, `EmoteOnComplete`, `EmoteOnIncomplete`, `CompletionText`, `VerifiedBuild`)
    VALUES
(90127, 1, 1, 'Does the Grand Crusader still give his orders, $N?', 0);

DELETE FROM `quest_offer_reward` WHERE `ID` = 90127;
INSERT INTO `quest_offer_reward` (`ID`, `Emote1`, `RewardText`, `VerifiedBuild`) VALUES
(90127, 1, 'A dreadlord. All those years, and they never knew who they were praying beside. Take this, $N. You have earned it.', 0);

-- ---------------------------------------------------------------------------------------------------------------------
-- 5212 The Flesh Does Not Lie: a dungeon quest (Service Entrance)
-- ---------------------------------------------------------------------------------------------------------------------

-- The Argent Dawn reputation goes; the body stays but for its "Travel to Stratholme" (decision 12 A). RewardNextQuest
-- 5213 goes: with it, a player who had taken or
-- done 5213 first could never take 5212 (Player::SatisfyQuestNextChain), and 5213 has no prerequisite any more
-- (below).
UPDATE `quest_template` SET `RewardNextQuest` = 0,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `LogDescription` = 'Recover 10 Plagued Flesh Samples from the undead of Stratholme.',
    `QuestDescription` = REPLACE(`QuestDescription`, 'Travel to Stratholme and bring me samples, $N.', 'Bring me samples from the undead of Stratholme, $N.'),
    `QuestCompletionLog` = 'Return to Argent Agent Merrin at the Service Entrance of Stratholme, or to Betina Bigglezink at Light''s Hope Chapel in Eastern Plaguelands.'
    WHERE `ID` = 5212 AND `RewardNextQuest` = 5213 AND `RequiredItemId1` = 13174 AND `RequiredItemCount1` = 10
    AND `AllowableRaces` = 0 AND `RewardFactionID1` = 529 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0
    AND `QuestDescription` LIKE '%Travel to Stratholme and bring me samples, $N.%';

-- A green choice of three at item level 55 (stock gives money only): tank, physical damage, caster.
UPDATE `quest_template` SET
    `RewardChoiceItemID1` = 77617, `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 77618, `RewardChoiceItemQuantity2` = 1,
    `RewardChoiceItemID3` = 77619, `RewardChoiceItemQuantity3` = 1
    WHERE `ID` = 5212 AND `RequiredItemId1` = 13174 AND `RewardItem1` = 0 AND `RewardChoiceItemID1` = 0
    AND `RewardChoiceItemID2` = 0 AND `RewardChoiceItemID3` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77617 AND `name` = 'Gravewalker''s Spaulders')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77618 AND `name` = 'Plaguecutter''s Boots')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77619 AND `name` = 'Fleshgatherer''s Gloves');

-- ---------------------------------------------------------------------------------------------------------------------
-- 5213 The Active Agent: a dungeon quest (Service Entrance)
-- ---------------------------------------------------------------------------------------------------------------------

-- The Argent Dawn reputation and the prerequisite 5212 go; the body stays.
UPDATE `quest_template` SET
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `LogDescription` = 'Search the ziggurats of Stratholme and recover the Scourge Data.',
    `QuestCompletionLog` = 'Return to Argent Agent Merrin at the Service Entrance of Stratholme, or to Betina Bigglezink at Light''s Hope Chapel in Eastern Plaguelands.'
    WHERE `ID` = 5213 AND `RequiredItemId1` = 13176 AND `AllowableRaces` = 0
    AND `RewardFactionID1` = 529 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0;
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 5213 AND `PrevQuestID` = 5212;

-- The turn-in named two choices and Betina's own replacements; there are four now, and Merrin ends it too (decision 11 A).
-- Betina's gossip replaces a lost Seal or Rune.
UPDATE `quest_offer_reward` SET `RewardText` = 'Astonishing! This will take months to dissect and analyze. The Argent Dawn thanks you for your efforts, $N.$B$BWith our blessing, take your pick. The Seal of the Dawn and the Rune of the Dawn can each be used instead of a standard Argent Dawn Commission to collect scourgestones on our behalf. Should you lose either one, Light''s Hope Chapel can give you a replacement.'
    WHERE `ID` = 5213 AND `RewardText` LIKE '%take your pick between either this Seal of the Dawn or this Rune of the Dawn%';

-- Two blue trinkets at item level 60 beside the stock Seal of the Dawn and Rune of the Dawn: tank and healer.
UPDATE `quest_template` SET
    `RewardChoiceItemID3` = 77615, `RewardChoiceItemQuantity3` = 1,
    `RewardChoiceItemID4` = 77616, `RewardChoiceItemQuantity4` = 1
    WHERE `ID` = 5213 AND `RewardChoiceItemID1` = 13209 AND `RewardChoiceItemID2` = 19812
    AND `RewardChoiceItemID3` = 0 AND `RewardChoiceItemID4` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77615 AND `name` = 'Ward of the Dawn')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77616 AND `name` = 'Grace of the Dawn');

-- ---------------------------------------------------------------------------------------------------------------------
-- The quest NPCs: 302450 Argent Agent Dovrel (Main Gate), 302451 Argent Agent Merrin (Service Entrance)
-- ---------------------------------------------------------------------------------------------------------------------

-- TODO(designer .gps): the spawns wait for the designer's in-game spots. To add them: fill the X, Y, Z, O of each
-- row in from `.gps` and uncomment the block (nothing else changes: the guids are reserved in ids.yaml, the world
-- file already declares the spawns and keeps them off heroic). lib/test_dungeon_quests_60.py skips its spawn check
-- while the block is commented, checks the rows once it is not, and fails with DQ60_REQUIRE_DEPLOY=1 while a spawn
-- is missing.
-- BEGIN SPAWN TODO
-- DELETE FROM `creature` WHERE `guid` IN (3024500, 3024510) AND `id` IN (302450, 302451);
-- INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
--     `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `currentwaypoint`,
--     `curhealth`, `curmana`, `MovementType`, `npcflag`, `unit_flags`, `dynamicflags`, `ScriptName`, `VerifiedBuild`,
--     `CreateObject`, `Comment`) VALUES
-- (3024500, 302450, 329, 0, 0, 1, 1, 0, X, Y, Z, O, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
--     'Stratholme Q60: Argent Agent Dovrel, the Main Gate quest giver'),
-- (3024510, 302451, 329, 0, 0, 1, 1, 0, X, Y, Z, O, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
--     'Stratholme Q60: Argent Agent Merrin, the Service Entrance quest giver');
-- END SPAWN TODO

-- Starters and enders. The stock givers and enders keep their rows.
DELETE FROM `creature_queststarter` WHERE `id` IN (302450, 302451);
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES
(302450, 5243),
(302450, 90127),
(302451, 5212),
(302451, 5213);

DELETE FROM `creature_questender` WHERE `id` IN (302450, 302451);
INSERT INTO `creature_questender` (`id`, `quest`) VALUES
(302450, 5243),
(302450, 90127),
(302451, 5212),
(302451, 5213);
