-- Dire Maul dungeon quests, the level 60 set (stage Q60-B;
-- docs/plans/dungeon-quests/dungeon-quests.STAGE-Q60-HANDOFF.md; spec: "Dungeon quests added" in
-- docs/dungeons/dire-maul-rework.md, approved 2026-12-28, and docs/dungeons/boss-rework-systems.md section 14).
-- rev_dungeon_quests_dire_maul.sql is the earlier, applied file (the Lethtendris's Web capstone); this one sorts after
-- it. The quest NPCs (302455 Keeper Thalwen, 302456 Archivist Ildreth, 302457 Grubnok the Unkinged) are apps/dbc-tools
-- source/npcs/dire_maul/dungeon_quests.py; the ten new reward items are source/items/x_dungeon_quests_60_d_dire_maul.py
-- (the `dmaulq60_*` keys, predicted ids 77637-77646). The write run, the name guards, the ordering, the deploy gate and
-- the rule that a later change goes in a new file are rev_dungeon_quests_stratholme.sql's.
--
-- Not in this file, on purpose: the stock givers and enders keep their rows (Azj'Tordin 14355, the Shen'dralar Ancient
-- 14358, the Treasure's chest 179517), and the Treasure (7462, 7877) keeps its steps: the Ancient still gives it,
-- beside Archivist Ildreth, and its chest still ends it.

-- ---------------------------------------------------------------------------------------------------------------------
-- 7441 Pusillin and the Elder Azj'Tordin (East): a dungeon quest
-- ---------------------------------------------------------------------------------------------------------------------

-- The Shen'dralar reputation (809, 7) goes; the text no longer speaks as the robbed elder, so it suits Keeper Thalwen
-- and Azj'Tordin both. The book, the money and the two greens stay.
UPDATE `quest_template` SET
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `LogDescription` = 'Recover Azj''Tordin''s Book of Incantations from the imp Pusillin in Dire Maul.',
    `QuestDescription` = 'A single careless moment was all it took, stranger. During the escape from the fallen Prince, a most foul demon, the imp Pusillin, pilfered Azj''Tordin''s book of incantations and the key to the once great halls of Eldre''Thalas.$B$BThe key no longer matters, now that immortality has been exchanged for freedom, but the book of incantations is desperately needed.$B$BFind the imp, Pusillin, and recover the book.$B$BSearch the Warpwood Quarter of Dire Maul for Pusillin.',
    `QuestCompletionLog` = 'Return to Keeper Thalwen at the East entrance of Dire Maul, or to Azj''Tordin in Feralas.'
    WHERE `ID` = 7441 AND `RequiredItemId1` = 18261 AND `AllowableRaces` = 0
    AND `RewardFactionID1` = 809 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0
    AND `QuestDescription` LIKE 'I had let my guard down for only one moment, stranger.%';

UPDATE `quest_request_items` SET `CompletionText` = 'The Queen has long since passed, stranger, and the works of the Shen''dralar have been marred by the madness of Prince Tortheldrin. Has the book been found?'
    WHERE `ID` = 7441 AND `CompletionText` LIKE 'I regret nothing, stranger. The Queen has long since passed.%';

UPDATE `quest_offer_reward` SET `RewardText` = 'You have found it! A curse upon that miserable imp. Alas, there is little to give in return, but you may choose from what there is.'
    WHERE `ID` = 7441 AND `RewardText` LIKE 'You have found it!%my material possessions are meager at best%';

-- ---------------------------------------------------------------------------------------------------------------------
-- 90130 The Root of the Rot (East, new)
-- ---------------------------------------------------------------------------------------------------------------------

-- Kill Alzzin the Wildshaper (11492); the heroic body keeps the normal entry on the object, so either credits. Quest
-- level 60, minimum 55, XP difficulty 7, no money, neutral, sharable (Flags 8), QuestSortID 2557 (Dire Maul),
-- QuestInfoID 81 (Dungeon). A blue choice of four at item level 60: Keeper's Rootband (tank), Satyrhorn Pendant
-- (physical), Cloak of the Clean Grove (caster), Bough-Warden's Wraps (healer). Upsert: quest_template rows are never
-- deleted (codestyle-sql not_delete).
INSERT INTO `quest_template` (`ID`, `QuestType`, `QuestLevel`, `MinLevel`, `QuestSortID`, `QuestInfoID`,
    `RewardXPDifficulty`, `RewardMoney`, `Flags`, `RewardChoiceItemID1`, `RewardChoiceItemQuantity1`,
    `RewardChoiceItemID2`, `RewardChoiceItemQuantity2`, `RewardChoiceItemID3`, `RewardChoiceItemQuantity3`,
    `RewardChoiceItemID4`, `RewardChoiceItemQuantity4`, `AllowableRaces`, `LogTitle`, `LogDescription`,
    `QuestDescription`, `AreaDescription`, `QuestCompletionLog`, `RequiredNpcOrGo1`, `RequiredNpcOrGo2`,
    `RequiredNpcOrGo3`, `RequiredNpcOrGo4`, `RequiredNpcOrGoCount1`, `RequiredNpcOrGoCount2`, `RequiredNpcOrGoCount3`,
    `RequiredNpcOrGoCount4`, `ObjectiveText1`, `ObjectiveText2`, `ObjectiveText3`, `ObjectiveText4`,
    `VerifiedBuild`) VALUES
(90130, 2, 60, 55, 2557, 81, 7, 0, 8, 77637, 1, 77638, 1, 77639, 1, 77640, 1, 0,
    'The Root of the Rot',
    'Kill Alzzin the Wildshaper in Dire Maul.',
    'This grove was alive once. The satyr Alzzin found it, and everything that grows here now grows wrong.$B$BWe could spend a hundred years cutting back the vines, or you could go in and cut out the root. Kill Alzzin, $N.',
    '',
    'Return to Keeper Thalwen at the East entrance of Dire Maul.',
    11492, 0, 0, 0, 1, 0, 0, 0, '', '', '', '', 0)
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
    WHERE `ID` = 90130 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77637 AND `name` = 'Keeper''s Rootband')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77638 AND `name` = 'Satyrhorn Pendant')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77639 AND `name` = 'Cloak of the Clean Grove')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77640 AND `name` = 'Bough-Warden''s Wraps'));

DELETE FROM `quest_template_addon` WHERE `ID` = 90130;
INSERT INTO `quest_template_addon` (`ID`, `SpecialFlags`) VALUES
(90130, 0);

DELETE FROM `quest_request_items` WHERE `ID` = 90130;
INSERT INTO `quest_request_items` (`ID`, `EmoteOnComplete`, `EmoteOnIncomplete`, `CompletionText`, `VerifiedBuild`)
    VALUES
(90130, 1, 1, 'Is the root cut out, $N?', 0);

DELETE FROM `quest_offer_reward` WHERE `ID` = 90130;
INSERT INTO `quest_offer_reward` (`ID`, `Emote1`, `RewardText`, `VerifiedBuild`) VALUES
(90130, 1, 'I can feel it already. The ground is quiet. It will be a long time healing, but it can start now.', 0);

-- ---------------------------------------------------------------------------------------------------------------------
-- 7461 The Madness Within (West): a dungeon quest
-- ---------------------------------------------------------------------------------------------------------------------

-- Neutral, and with no reputation or item reward, in stock. The body and the turn-in name no speaker and stay; the log
-- drops the way back to the Shen'dralar Ancient, and the completion line names both enders.
UPDATE `quest_template` SET
    `LogDescription` = 'You must destroy the guardians surrounding the 5 Pylons that power the Prison of Immol''thar. Once the Pylons have powered down, the force field surrounding Immol''thar will have dissipated.$B$BEnter the Prison of Immol''thar and eradicate the foul demon that stands at its heart. Finally, confront Prince Tortheldrin in Athenaeum.',
    `QuestCompletionLog` = 'Return to Archivist Ildreth at the West entrance of Dire Maul, or to the Shen''dralar Ancient in the courtyard.'
    WHERE `ID` = 7461 AND `RequiredNpcOrGo1` = 11496 AND `RequiredNpcOrGo2` = 11486 AND `AllowableRaces` = 0
    AND `RewardFactionID1` = 0 AND `LogDescription` LIKE '%Return to the Shen''dralar Ancient in the courtyard%';

-- Minimum level 56 -> 55, the Finder's, for it and the Treasure it opens (designer 2026-12-28, decision 15 A).
UPDATE `quest_template` SET `MinLevel` = 55 WHERE `ID` = 7461 AND `MinLevel` = 56;
UPDATE `quest_template` SET `MinLevel` = 55 WHERE `ID` = 7462 AND `MinLevel` = 56;
UPDATE `quest_template` SET `MinLevel` = 55 WHERE `ID` = 7877 AND `MinLevel` = 56;

-- Its three stock objective markers put Dire Maul's coordinates on the wrong map (Silverpine Forest): they go.
DELETE FROM `quest_poi_points` WHERE `QuestID` = 7461;
DELETE FROM `quest_poi` WHERE `QuestID` = 7461;

-- ---------------------------------------------------------------------------------------------------------------------
-- 7462 and 7877 The Treasure of the Shen'dralar (West): two more choices
-- ---------------------------------------------------------------------------------------------------------------------

-- The two faction copies stay a pair; beside the three stock blues come a tank shield (4) and healer slippers (5).
UPDATE `quest_template` SET
    `RewardChoiceItemID4` = 77641, `RewardChoiceItemQuantity4` = 1,
    `RewardChoiceItemID5` = 77642, `RewardChoiceItemQuantity5` = 1
    WHERE `ID` = 7462 AND `RewardChoiceItemID1` = 18420 AND `RewardChoiceItemID2` = 18421
    AND `RewardChoiceItemID3` = 18424
    AND `RewardChoiceItemID4` = 0 AND `RewardChoiceItemID5` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77641 AND `name` = 'Shen''dralar Bulwark')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77642 AND `name` = 'Athenaeum Slippers');

UPDATE `quest_template` SET
    `RewardChoiceItemID4` = 77641, `RewardChoiceItemQuantity4` = 1,
    `RewardChoiceItemID5` = 77642, `RewardChoiceItemQuantity5` = 1
    WHERE `ID` = 7877 AND `RewardChoiceItemID1` = 18420 AND `RewardChoiceItemID2` = 18421
    AND `RewardChoiceItemID3` = 18424
    AND `RewardChoiceItemID4` = 0 AND `RewardChoiceItemID5` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77641 AND `name` = 'Shen''dralar Bulwark')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77642 AND `name` = 'Athenaeum Slippers');

-- ---------------------------------------------------------------------------------------------------------------------
-- 90131 A Crown for Nobody (North, new)
-- ---------------------------------------------------------------------------------------------------------------------

-- Kill King Gordok (11501), whoever of his court yielded; the heroic body keeps the normal entry on the object, so
-- either credits. Quest level 60, minimum 55, XP difficulty 7, no money, neutral, sharable (Flags 8), QuestSortID 2557
-- (Dire Maul), QuestInfoID 81 (Dungeon). A blue choice of four at item level 60: Kingsbane Band (tank), Gordok Tooth
-- Necklace (physical), Cape of the New King (caster), Ogre Tamer's Wraps (healer). Upsert: quest_template rows are
-- never deleted (codestyle-sql not_delete).
INSERT INTO `quest_template` (`ID`, `QuestType`, `QuestLevel`, `MinLevel`, `QuestSortID`, `QuestInfoID`,
    `RewardXPDifficulty`, `RewardMoney`, `Flags`, `RewardChoiceItemID1`, `RewardChoiceItemQuantity1`,
    `RewardChoiceItemID2`, `RewardChoiceItemQuantity2`, `RewardChoiceItemID3`, `RewardChoiceItemQuantity3`,
    `RewardChoiceItemID4`, `RewardChoiceItemQuantity4`, `AllowableRaces`, `LogTitle`, `LogDescription`,
    `QuestDescription`, `AreaDescription`, `QuestCompletionLog`, `RequiredNpcOrGo1`, `RequiredNpcOrGo2`,
    `RequiredNpcOrGo3`, `RequiredNpcOrGo4`, `RequiredNpcOrGoCount1`, `RequiredNpcOrGoCount2`, `RequiredNpcOrGoCount3`,
    `RequiredNpcOrGoCount4`, `ObjectiveText1`, `ObjectiveText2`, `ObjectiveText3`, `ObjectiveText4`,
    `VerifiedBuild`) VALUES
(90131, 2, 60, 55, 2557, 81, 7, 0, 8, 77643, 1, 77644, 1, 77645, 1, 77646, 1, 0,
    'A Crown for Nobody',
    'Kill King Gordok in Dire Maul.',
    'Grubnok was king. Four whole days! Then Gordok hit Grubnok, and now Gordok is king.$B$BGrubnok not want crown back. Crown is heavy. Grubnok just want Gordok to not have it. You go hit Gordok, yes?',
    '',
    'Return to Grubnok the Unkinged at the North entrance of Dire Maul.',
    11501, 0, 0, 0, 1, 0, 0, 0, '', '', '', '', 0)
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
    WHERE `ID` = 90131 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77643 AND `name` = 'Kingsbane Band')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77644 AND `name` = 'Gordok Tooth Necklace')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77645 AND `name` = 'Cape of the New King')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77646 AND `name` = 'Ogre Tamer''s Wraps'));

DELETE FROM `quest_template_addon` WHERE `ID` = 90131;
INSERT INTO `quest_template_addon` (`ID`, `SpecialFlags`) VALUES
(90131, 0);

DELETE FROM `quest_request_items` WHERE `ID` = 90131;
INSERT INTO `quest_request_items` (`ID`, `EmoteOnComplete`, `EmoteOnIncomplete`, `CompletionText`, `VerifiedBuild`)
    VALUES
(90131, 1, 1, 'Gordok still king?', 0);

DELETE FROM `quest_offer_reward` WHERE `ID` = 90131;
INSERT INTO `quest_offer_reward` (`ID`, `Emote1`, `RewardText`, `VerifiedBuild`) VALUES
(90131, 1, 'Ha! Now nobody is king! Wait. Are YOU king? Take this, king. Do not hit Grubnok.', 0);

-- ---------------------------------------------------------------------------------------------------------------------
-- The quest NPCs: 302455 Keeper Thalwen (East), 302456 Archivist Ildreth (West), 302457 Grubnok the Unkinged (North)
-- ---------------------------------------------------------------------------------------------------------------------

-- TODO(designer .gps): the spawns wait for the designer's in-game spots. To add them: fill the X, Y, Z, O of each row
-- in from `.gps` and uncomment the block (nothing else changes: the world file already declares the spawns and keeps
-- them off heroic). lib/test_dungeon_quests_60.py skips its spawn check while the block is commented, checks the rows
-- once it is not, and fails with DQ60_REQUIRE_DEPLOY=1 while a spawn is missing.
-- BEGIN SPAWN TODO
-- DELETE FROM `creature` WHERE `guid` IN (3024550, 3024560, 3024570) AND `id` IN (302455, 302456, 302457);
-- INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
--     `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `currentwaypoint`,
--     `curhealth`, `curmana`, `MovementType`, `npcflag`, `unit_flags`, `dynamicflags`, `ScriptName`, `VerifiedBuild`,
--     `CreateObject`, `Comment`) VALUES
-- (3024550, 302455, 429, 0, 0, 1, 1, 0, X, Y, Z, O, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
--     'Dire Maul Q60: Keeper Thalwen, the East quest giver'),
-- (3024560, 302456, 429, 0, 0, 1, 1, 0, X, Y, Z, O, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
--     'Dire Maul Q60: Archivist Ildreth, the West quest giver'),
-- (3024570, 302457, 429, 0, 0, 1, 1, 0, X, Y, Z, O, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
--     'Dire Maul Q60: Grubnok the Unkinged, the North quest giver');
-- END SPAWN TODO

-- Starters and enders. The stock givers and enders keep their rows. Ildreth also gives the Treasure (7462, 7877), which
-- 7461 opens, so a player who turns 7461 in to her is offered it (designer 2026-12-28, decision 16 A); the chest ends it.
DELETE FROM `creature_queststarter` WHERE `id` IN (302455, 302456, 302457);
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES
(302455, 7441),
(302455, 90130),
(302456, 7461),
(302456, 7462),
(302456, 7877),
(302457, 90131);

DELETE FROM `creature_questender` WHERE `id` IN (302455, 302456, 302457);
INSERT INTO `creature_questender` (`id`, `quest`) VALUES
(302455, 7441),
(302455, 90130),
(302456, 7461),
(302457, 90131);
