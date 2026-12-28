-- Blackrock Spire dungeon quests (stage Q60-B; docs/plans/dungeon-quests/dungeon-quests.STAGE-Q60-HANDOFF.md; spec: the
-- Dungeon quests section of docs/dungeons/blackrock-spire-rework.md, approved 2026-12-28, and
-- docs/dungeons/boss-rework-systems.md section 14). The quest NPCs (302453 Rixi Cogfang, 302454 Azurelle) are
-- apps/dbc-tools source/npcs/blackrock_spire/dungeon_quests.py; the nine new reward items are
-- source/items/x_dungeon_quests_60_c_blackrock_spire.py (the `brsq_*` keys, predicted ids 77628-77636); the capstones'
-- three stock trinkets turn epic with modern stats in source/items/quest_rewards.lock (13965, 13966, 13968). The write
-- run, the name guards, the ordering, the deploy gate and the rule that a later change goes in a new file are
-- rev_dungeon_quests_stratholme.sql's.
--
-- Not in this file, on purpose: 4903 Warlord's Command stays stock for Warlord Goretooth (it only joins 5081's
-- exclusive group and gets the raid flag), and so do 4724 The Pack Mistress (4701's group, the raid flag), the stock givers and enders except 5081's giver,
-- the quests given inside (Bijou, Warosh, Awbee) and Seal of Ascension (4742, 4743). The Darkstone Tablet's two greens
-- (15860, 15861) keep their slots; their new stats are in quest_rewards.lock, and 4765 Delivery to Ridgewell gives the
-- same two items.

-- ---------------------------------------------------------------------------------------------------------------------
-- 5102 General Drakkisath's Demise and 4974 For The Horde!: the open-world capstones (shared doc section 14 rule 1)
-- ---------------------------------------------------------------------------------------------------------------------

-- XP difficulty 7 -> 9. Their chains, givers, enders, reputation and text stay, and so do the three stock trinkets.
UPDATE `quest_template` SET `RewardXPDifficulty` = 9
    WHERE `ID` = 5102 AND `RewardXPDifficulty` = 7 AND `RequiredNpcOrGo1` = 10363;

UPDATE `quest_template` SET `RewardXPDifficulty` = 9
    WHERE `ID` = 4974 AND `RewardXPDifficulty` = 7 AND `RequiredItemId1` = 12630;

-- The healer choice, slot 4: Flamewarden's Heart (epic, item level 63).
UPDATE `quest_template` SET
    `RewardChoiceItemID4` = 77628, `RewardChoiceItemQuantity4` = 1
    WHERE `ID` = 5102 AND `RewardChoiceItemID1` = 13966 AND `RewardChoiceItemID2` = 13968
    AND `RewardChoiceItemID3` = 13965
    AND `RewardChoiceItemID4` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77628 AND `name` = 'Flamewarden''s Heart');

UPDATE `quest_template` SET
    `RewardChoiceItemID4` = 77628, `RewardChoiceItemQuantity4` = 1
    WHERE `ID` = 4974 AND `RewardChoiceItemID1` = 13966 AND `RewardChoiceItemID2` = 13968
    AND `RewardChoiceItemID3` = 13965
    AND `RewardChoiceItemID4` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77628 AND `name` = 'Flamewarden''s Heart');

-- ---------------------------------------------------------------------------------------------------------------------
-- 5081 Maxwell's Mission: a dungeon quest, the neutral twin of 4903 Warlord's Command
-- ---------------------------------------------------------------------------------------------------------------------

-- Both factions; the Stormwind reputation (72, 7) goes (rule 4); Rixi's words. Stock kept: the three kills (Voone 9237,
-- Omokk 9196, Wyrmthalak 9568), the money and the five blues.
UPDATE `quest_template` SET `AllowableRaces` = 0,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `LogDescription` = 'Kill War Master Voone, Highlord Omokk and Overlord Wyrmthalak in Blackrock Spire.',
    `QuestDescription` = 'Somebody''s paying good money to see the Blackrock army fall apart, and I''ve got the list.$B$BVoone first. He''s their war master, and no plans means no war. Then Omokk, because the ogres don''t move without him. Last is Wyrmthalak, who runs the whole place.$B$BThree names, $N. Marshal Maxwell wrote them down, but anyone can collect.',
    `QuestCompletionLog` = 'Return to Rixi Cogfang at the entrance of Lower Blackrock Spire.'
    WHERE `ID` = 5081 AND `AllowableRaces` = 1101 AND `RequiredNpcOrGo1` = 9237
    AND `RewardFactionID1` = 72 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0
    AND `QuestDescription` LIKE 'This information fills in the gaps%';

UPDATE `quest_offer_reward` SET `RewardText` = 'All three? Ha! Pick something nice. Maxwell''s paying.'
    WHERE `ID` = 5081 AND `RewardText` LIKE 'Excellent work, $N. At the very least, you have bought us more time%';

-- The tank choice, slot 6, beside the five stock blues.
UPDATE `quest_template` SET
    `RewardChoiceItemID6` = 77629, `RewardChoiceItemQuantity6` = 1
    WHERE `ID` = 5081 AND `RewardChoiceItemID1` = 13958 AND `RewardChoiceItemID2` = 13959
    AND `RewardChoiceItemID3` = 13961 AND `RewardChoiceItemID4` = 13962 AND `RewardChoiceItemID5` = 13963
    AND `RewardChoiceItemID6` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77629 AND `name` = 'Bracers of the Broken War Council');

-- Its prerequisite 5002 Message to Maxwell goes, and 5002 no longer names it as its RewardNextQuest, or taking 5081
-- inside first would lock a player out of 5002 (Player::SatisfyQuestNextChain).
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 5081 AND `PrevQuestID` = 5002;
UPDATE `quest_template` SET `RewardNextQuest` = 0 WHERE `ID` = 5002 AND `RewardNextQuest` = 5081;

-- 5081 and 4903 ask for the same three kills: one exclusive group (positive: a player takes one of the two). 5081 also
-- opens 4941 Eitrigg's Wisdom, through its NextQuestID: ObjectMgr::LoadQuests adds 5081 to 4941's previous quests
-- beside 4903 (4941's own PrevQuestID, kept), and Player::SatisfyQuestPreviousQuest wants any one of them rewarded.
-- 4941 keeps its Horde race mask, so it is never offered to the other side.
UPDATE `quest_template_addon` SET `NextQuestID` = 4941, `ExclusiveGroup` = 4903
    WHERE `ID` = 5081 AND `NextQuestID` = 0 AND `ExclusiveGroup` = 0;
UPDATE `quest_template_addon` SET `ExclusiveGroup` = 4903 WHERE `ID` = 4903 AND `ExclusiveGroup` = 0;

-- The map marker of the turn-in leads to Marshal Maxwell in Morgan's Vigil, whose camp is hostile to Horde players, so it goes (quest_poi rows are data of the quest alone).
DELETE FROM `quest_poi_points` WHERE `QuestID` = 5081;
DELETE FROM `quest_poi` WHERE `QuestID` = 5081;

-- ---------------------------------------------------------------------------------------------------------------------
-- 4701 Put Her Down: a dungeon quest
-- ---------------------------------------------------------------------------------------------------------------------

-- Neutral in stock already (AllowableRaces 0); the Darnassus reputation (69, 7) goes; the money and the three greens
-- stay. A new body that suits Rixi and Helendis Riverhorn both (designer 2026-12-28, decision 14 A): the stock one has
-- scouts, Cenarius and "travel to Blackrock Spire".
UPDATE `quest_template` SET
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `LogDescription` = 'Kill Halycon, the source of the Blackrock orcs'' worgs, in Blackrock Spire.',
    `QuestDescription` = 'You have no doubt seen the worgs which the Blackrock orcs command.$B$BNo matter how many get killed, there are always more. They are bred and trained inside Blackrock Spire, and they all come from one den mother. The orcs call her Halycon.$B$BFind her, $N, and put her down.',
    `QuestCompletionLog` = 'Return to Rixi Cogfang at the entrance of Lower Blackrock Spire.'
    WHERE `ID` = 4701 AND `RequiredNpcOrGo1` = 10220 AND `AllowableRaces` = 0
    AND `RewardFactionID1` = 69 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0
    AND `QuestDescription` LIKE '%My scouts have reported that the worgs are bred%';

-- The turn-in names one faction in stock.
UPDATE `quest_offer_reward` SET `RewardText` = REPLACE(`RewardText`, 'You have done the Alliance a great service',
    'You have done a great service')
    WHERE `ID` = 4701 AND `RewardText` LIKE '%You have done the Alliance a great service%';

-- The Horde copy, 4724 The Pack Mistress, asks for the same kill: one exclusive group.
UPDATE `quest_template_addon` SET `ExclusiveGroup` = 4701 WHERE `ID` = 4701 AND `ExclusiveGroup` = 0;
UPDATE `quest_template_addon` SET `ExclusiveGroup` = 4701 WHERE `ID` = 4724 AND `ExclusiveGroup` = 0;

-- The map marker of the turn-in leads to Helendis in Morgan's Vigil, whose camp is hostile to Horde players, so it goes (quest_poi rows are data of the quest alone).
DELETE FROM `quest_poi_points` WHERE `QuestID` = 4701;
DELETE FROM `quest_poi` WHERE `QuestID` = 4701;

-- ---------------------------------------------------------------------------------------------------------------------
-- 4862 En-Ay-Es-Tee-Why: a dungeon quest
-- ---------------------------------------------------------------------------------------------------------------------

-- 15 eggs -> 4: 24 eggs stand in the Spire (175588, 175606), each opened by one player for 1 to 3 eggs and back after 2
-- minutes. The body, the money and the Smolderweb Carrier (RewardItem1) stay; it gives no reputation in stock.
UPDATE `quest_template` SET `RequiredItemCount1` = 4,
    `LogDescription` = 'Collect 4 Spire Spider Eggs in Blackrock Spire.',
    `QuestCompletionLog` = 'Return to Rixi Cogfang at the entrance of Lower Blackrock Spire, or to Kibler at Flame Crest in the Burning Steppes.'
    WHERE `ID` = 4862 AND `RequiredItemId1` = 12530 AND `RequiredItemCount1` = 15 AND `AllowableRaces` = 0
    AND `RewardFactionID1` = 0;

-- A green choice of three at item level 55 (stock has none): tank, physical damage, caster.
UPDATE `quest_template` SET
    `RewardChoiceItemID1` = 77634, `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 77635, `RewardChoiceItemQuantity2` = 1,
    `RewardChoiceItemID3` = 77636, `RewardChoiceItemQuantity3` = 1
    WHERE `ID` = 4862 AND `RequiredItemId1` = 12530 AND `RewardItem1` = 12529
    AND `RewardChoiceItemID1` = 0 AND `RewardChoiceItemID2` = 0 AND `RewardChoiceItemID3` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77634 AND `name` = 'Broodguard Waistplate')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77635 AND `name` = 'Venomstep Boots')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77636 AND `name` = 'Silkspinner''s Mitts');

-- ---------------------------------------------------------------------------------------------------------------------
-- The Lower Spire quests count in a raid group (designer 2026-12-28, decision 13 A)
-- ---------------------------------------------------------------------------------------------------------------------

-- Blackrock Spire takes 5 to 10 players, and 6 or more are a raid group: without the raid flag (64) a kill gives no
-- credit and the egg chests do not open (Quest::IsAllowedInRaid; Quests.IgnoreRaid is 0). The Horde copies of the same
-- kills, 4903 and 4724, get it too.
UPDATE `quest_template` SET `Flags` = 72 WHERE `ID` = 5081 AND `Flags` = 8;
UPDATE `quest_template` SET `Flags` = 72 WHERE `ID` = 4701 AND `Flags` = 8;
UPDATE `quest_template` SET `Flags` = 72 WHERE `ID` = 4862 AND `Flags` = 8;
UPDATE `quest_template` SET `Flags` = 64 WHERE `ID` = 4903 AND `Flags` = 0;
UPDATE `quest_template` SET `Flags` = 72 WHERE `ID` = 4724 AND `Flags` = 8;

-- ---------------------------------------------------------------------------------------------------------------------
-- 4768 The Darkstone Tablet: a dungeon quest
-- ---------------------------------------------------------------------------------------------------------------------

-- Neutral in stock already; the Undercity reputation (68, 7) goes; the body, the raid flag, the money and the two
-- greens stay.
UPDATE `quest_template` SET
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `LogDescription` = 'Find the Darkstone Tablet in Upper Blackrock Spire.',
    `QuestCompletionLog` = 'Return to Azurelle at the entrance of Upper Blackrock Spire.'
    WHERE `ID` = 4768 AND `RequiredItemId1` = 12358 AND `AllowableRaces` = 0
    AND `RewardFactionID1` = 68 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0;

-- Minimum level 57 -> 55, the Finder's (designer 2026-12-28, decision 15 A).
UPDATE `quest_template` SET `MinLevel` = 55 WHERE `ID` = 4768 AND `MinLevel` = 57;

-- Its prerequisite 4769 Vivian Lagrave and the Darkstone Tablet goes, and 4769 no longer names it as its
-- RewardNextQuest or as the quest it is the breadcrumb of (Player::SatisfyQuestNextChain and SatisfyQuestBreadcrumb
-- would lock the two against each other).
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 4768 AND `PrevQuestID` = 4769;
UPDATE `quest_template` SET `RewardNextQuest` = 0 WHERE `ID` = 4769 AND `RewardNextQuest` = 4768;
UPDATE `quest_template_addon` SET `BreadcrumbForQuestId` = 0 WHERE `ID` = 4769 AND `BreadcrumbForQuestId` = 4768;

-- One tablet stands in the Spire, and in stock it is consumed by the first looter and back after 2 minutes. It becomes
-- a chest that is not consumed and restocks after 1 second, as Scourge Data (176249) is, so every player on the quest
-- loots it. Its only loot is the quest item, given to players on the quest alone.
UPDATE `gameobject_template` SET `Data2` = 1, `Data3` = 0
    WHERE `entry` = 175385 AND `Data1` = 12881 AND `Data2` = 0 AND `Data3` = 1;

-- The map marker of the turn-in leads to Vivian Lagrave in Kargath, hostile to Alliance players (on the wrong zone's map in stock), so it goes (quest_poi rows are data of the quest alone).
DELETE FROM `quest_poi_points` WHERE `QuestID` = 4768;
DELETE FROM `quest_poi` WHERE `QuestID` = 4768;

-- ---------------------------------------------------------------------------------------------------------------------
-- 90129 The False Warchief (new)
-- ---------------------------------------------------------------------------------------------------------------------

-- Kill Warchief Rend Blackhand (10429) and General Drakkisath (10363); the heroic bodies keep the normal entries on the
-- object, so either credits. Quest level 60, minimum 55, XP difficulty 7, no money, neutral, QuestSortID 1583
-- (Blackrock Spire), QuestInfoID 81 (Dungeon). Flags 72: sharable (8) and raid (64), because the Upper Spire is a raid
-- entry (Quests.IgnoreRaid is 0). A blue choice of four at item level 60: Warchief's Broken Oath (tank), Fang of the
-- False Warchief (physical), Drape of the Blue Watch (caster), Matron's Wraps (healer). Upsert: quest_template rows are
-- never deleted (codestyle-sql not_delete).
INSERT INTO `quest_template` (`ID`, `QuestType`, `QuestLevel`, `MinLevel`, `QuestSortID`, `QuestInfoID`,
    `RewardXPDifficulty`, `RewardMoney`, `Flags`, `RewardChoiceItemID1`, `RewardChoiceItemQuantity1`,
    `RewardChoiceItemID2`, `RewardChoiceItemQuantity2`, `RewardChoiceItemID3`, `RewardChoiceItemQuantity3`,
    `RewardChoiceItemID4`, `RewardChoiceItemQuantity4`, `AllowableRaces`, `LogTitle`, `LogDescription`,
    `QuestDescription`, `AreaDescription`, `QuestCompletionLog`, `RequiredNpcOrGo1`, `RequiredNpcOrGo2`,
    `RequiredNpcOrGo3`, `RequiredNpcOrGo4`, `RequiredNpcOrGoCount1`, `RequiredNpcOrGoCount2`, `RequiredNpcOrGoCount3`,
    `RequiredNpcOrGoCount4`, `ObjectiveText1`, `ObjectiveText2`, `ObjectiveText3`, `ObjectiveText4`,
    `VerifiedBuild`) VALUES
(90129, 2, 60, 55, 1583, 81, 7, 0, 72, 77630, 1, 77631, 1, 77632, 1, 77633, 1, 0,
    'The False Warchief',
    'Kill Warchief Rend Blackhand and General Drakkisath in Upper Blackrock Spire.',
    'Rend Blackhand calls himself Warchief. He sits on a throne that Nefarian lent him, and General Drakkisath stands behind it to make sure he remembers.$B$BMy kin came here to watch the black flight. Few of us came back. Kill the orc, $N, and then kill the dragon who holds his leash.',
    '',
    'Return to Azurelle at the entrance of Upper Blackrock Spire.',
    10429, 10363, 0, 0, 1, 1, 0, 0, '', '', '', '', 0)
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

-- The fail-closed name guard: without its items the new quest's choice is cleared, never left pointing at another
-- item.
UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0, `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0,
    `RewardChoiceItemID4` = 0, `RewardChoiceItemQuantity4` = 0
    WHERE `ID` = 90129 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77630 AND `name` = 'Warchief''s Broken Oath')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77631 AND `name` = 'Fang of the False Warchief')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77632 AND `name` = 'Drape of the Blue Watch')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77633 AND `name` = 'Matron''s Wraps'));

DELETE FROM `quest_template_addon` WHERE `ID` = 90129;
INSERT INTO `quest_template_addon` (`ID`, `SpecialFlags`) VALUES
(90129, 0);

DELETE FROM `quest_request_items` WHERE `ID` = 90129;
INSERT INTO `quest_request_items` (`ID`, `EmoteOnComplete`, `EmoteOnIncomplete`, `CompletionText`, `VerifiedBuild`)
    VALUES
(90129, 1, 1, 'Do they still live, $N?', 0);

DELETE FROM `quest_offer_reward` WHERE `ID` = 90129;
INSERT INTO `quest_offer_reward` (`ID`, `Emote1`, `RewardText`, `VerifiedBuild`) VALUES
(90129, 1, 'Both of them? Then Nefarian has lost his army and the hand that led it. He will notice. Take this before he does.', 0);

-- ---------------------------------------------------------------------------------------------------------------------
-- The quest NPCs: 302453 Rixi Cogfang (Lower Spire), 302454 Azurelle (Upper Spire)
-- ---------------------------------------------------------------------------------------------------------------------

-- TODO(designer .gps): the spawns wait for the designer's in-game spots. To add them: fill the X, Y, Z, O of each row
-- in from `.gps` and uncomment the block (nothing else changes: the world file already declares the spawns and keeps
-- them off heroic). lib/test_dungeon_quests_60.py skips its spawn check while the block is commented, checks the rows
-- once it is not, and fails with DQ60_REQUIRE_DEPLOY=1 while a spawn is missing.
-- BEGIN SPAWN TODO
-- DELETE FROM `creature` WHERE `guid` IN (3024530, 3024540) AND `id` IN (302453, 302454);
-- INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
--     `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `currentwaypoint`,
--     `curhealth`, `curmana`, `MovementType`, `npcflag`, `unit_flags`, `dynamicflags`, `ScriptName`, `VerifiedBuild`,
--     `CreateObject`, `Comment`) VALUES
-- (3024530, 302453, 229, 0, 0, 1, 1, 0, X, Y, Z, O, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
--     'Blackrock Spire Q60: Rixi Cogfang, the Lower Spire quest giver'),
-- (3024540, 302454, 229, 0, 0, 1, 1, 0, X, Y, Z, O, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
--     'Blackrock Spire Q60: Azurelle, the Upper Spire quest giver');
-- END SPAWN TODO

-- Starters and enders. Marshal Maxwell (9560) no longer gives 5081 but still ends it; the other stock givers and enders
-- keep their rows.
DELETE FROM `creature_queststarter` WHERE `id` = 9560 AND `quest` = 5081;

DELETE FROM `creature_queststarter` WHERE `id` IN (302453, 302454);
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES
(302453, 5081),
(302453, 4701),
(302453, 4862),
(302454, 4768),
(302454, 90129);

DELETE FROM `creature_questender` WHERE `id` IN (302453, 302454);
INSERT INTO `creature_questender` (`id`, `quest`) VALUES
(302453, 5081),
(302453, 4701),
(302453, 4862),
(302454, 4768),
(302454, 90129);
