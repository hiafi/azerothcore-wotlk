-- Scarlet Monastery dungeon quests, second set ("Dungeon quests" in docs/dungeons/scarlet-monastery-rework.md, the quest
-- list and rewards approved 2027-01-02): every wing gets three quests of its own beside Hearts of Zeal. Two stock quests
-- change (1051 Vorrel's Revenge moves inside, 1048 Into The Scarlet Monastery becomes a Library quest) and seven are
-- new (90132-90138). rev_dungeon_quests_scarlet_monastery.sql is the first, applied set; this file sorts after it.
-- The 23 reward items are apps/dbc-tools source/items/x_dungeon_quests_sm2_scarlet_monastery.py (77647-77669); the
-- client rows of the four quest items 70940-70943 are source/items.csv. The four agents (300923-300926) are live.

-- ---------------------------------------------------------------------------------------------------------------------
-- 1051 Vorrel's Revenge (Graveyard): moved inside
-- ---------------------------------------------------------------------------------------------------------------------

-- Stock: Horde only, and the ring drops from Nancy Vishas (3984) at Lordamere Lake. Now Vishas (3983) wears it, both
-- factions can take it from Agent Hale or Vorrel, and Hale ends it beside Monika Sengutz (3982, Tarren Mill). The
-- Undercity reputation goes. The text is a note in Vorrel's words, so it reads right from either giver. Nancy keeps
-- her stock drop.
UPDATE `quest_template` SET `AllowableRaces` = 0, `QuestInfoID` = 81,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `LogDescription` = 'Take Vorrel Sengutz''s wedding ring from Interrogator Vishas in the Graveyard of the Scarlet Monastery.',
    `QuestDescription` = '<The note is written on a strip of torn cloth, in a shaking hand.>$B$BMy name is Vorrel Sengutz. I have not long left. Interrogator Vishas has had me in his chamber for weeks, and he enjoys his work.$B$BHe took my wedding ring. Now he wears it while he asks his questions, so that I have to look at it.$B$BKill him. Take the ring off his hand, and see that it finds its way home to my wife, Monika.$B$BHeed my last wishes....',
    `QuestCompletionLog` = 'Return to Agent Corwin Hale at the Graveyard entrance of the Scarlet Monastery, or to Monika Sengutz in Tarren Mill.'
    WHERE `ID` = 1051 AND `AllowableRaces` = 690 AND `RewardFactionID1` = 68 AND `RewardFactionID2` = 0
    AND `RequiredItemId1` = 5538;

UPDATE `quest_request_items` SET `CompletionText` = 'Do you have the ring?'
    WHERE `ID` = 1051 AND `CompletionText` = 'What do you want, stranger?';

UPDATE `quest_offer_reward` SET `RewardText` = 'Vorrel''s ring. He deserved far better than that room.$B$BThere is some comfort in what you did to the man who put him there. Thank you, $N. Please, take something for your trouble.'
    WHERE `ID` = 1051 AND `RewardText` LIKE 'Vorrel led such a troubled existence.%';

-- Its map marker for the ring points at Lordamere Lake; the turn-in marker (Tarren Mill, id 1) stays.
DELETE FROM `quest_poi_points` WHERE `QuestID` = 1051 AND `Idx1` = 0;
DELETE FROM `quest_poi` WHERE `QuestID` = 1051 AND `id` = 0;

-- Vorrel (3981) is faction 68 (Undercity), hostile to Alliance players: 35 is friendly to both.
UPDATE `creature_template` SET `faction` = 35 WHERE `entry` = 3981 AND `faction` = 68;

-- The ring: 100%, quest only, on the normal body (dbc-tools copies it to the heroic one). It is party loot (Flags 2048).
DELETE FROM `creature_loot_template` WHERE `Entry` = 3983 AND `Item` = 5538;
INSERT INTO `creature_loot_template` (`Entry`, `Item`, `Reference`, `Chance`, `QuestRequired`, `LootMode`, `GroupId`, `MinCount`, `MaxCount`, `Comment`) VALUES
(3983, 5538, 0, 100, 1, 1, 0, 1, 1, 'Interrogator Vishas - Vorrel''s Wedding Ring');

-- ---------------------------------------------------------------------------------------------------------------------
-- 1048 Into The Scarlet Monastery: a Library quest
-- ---------------------------------------------------------------------------------------------------------------------

-- It asked for Loksey (Library) and Herod (Armory), so no wing finished it. Doan (6487) replaces Herod, who gets his own
-- quest (90136). Captain Ashe (Armory) stops giving and ending it; Archivist Merrow and Varimathras keep it.
UPDATE `quest_template` SET `RequiredNpcOrGo2` = 6487,
    `LogDescription` = 'Kill Houndmaster Loksey and Arcanist Doan in the Library, then report to the Argent Dawn agent at the Library entrance, or to Varimathras in the Undercity.',
    `QuestDescription` = 'The Scarlet Crusade has made the Monastery in Tirisfal Glades its fortress, $N, and the Library is where it does its thinking. Houndmaster Loksey breeds the hounds that run down anyone who flees. Arcanist Doan decides which books the Crusade reads and which it burns.$B$BTravel to the Monastery, $c, and lay waste to them both.',
    `QuestCompletionLog` = 'Return to the Argent Dawn agent at the Library entrance of the Scarlet Monastery, or to Varimathras at the Royal Quarter in the Undercity.'
    WHERE `ID` = 1048 AND `RequiredNpcOrGo1` = 3974 AND `RequiredNpcOrGo2` = 3975;

UPDATE `quest_request_items` SET `CompletionText` = 'Is it done, $c? Houndmaster Loksey and Arcanist Doan must both fall. Do not come back until it is done.'
    WHERE `ID` = 1048 AND `CompletionText` LIKE 'Is it done, $c? Houndmaster Loksey and Herod, the Scarlet Champion, must both fall.%';

UPDATE `quest_offer_reward` SET `RewardText` = 'Well done, $c. ''Twas no small task I asked of you.$B$BThe Crusade''s grip on the Library is broken, and your tenacity in combat will be remembered.'
    WHERE `ID` = 1048 AND `RewardText` LIKE '%grip on the Library and the Armory is broken%';

DELETE FROM `creature_queststarter` WHERE `id` = 300925 AND `quest` = 1048;
DELETE FROM `creature_questender` WHERE `id` = 300925 AND `quest` = 1048;

-- ---------------------------------------------------------------------------------------------------------------------
-- The four quest items
-- ---------------------------------------------------------------------------------------------------------------------

-- Class 12, Flags 2048 (party loot: every player on the quest loots one), Bind Quest, unique. Each drops at 100% from its
-- boss's normal body, quest only. Upsert: item_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `item_template` (`entry`, `class`, `subclass`, `SoundOverrideSubclass`, `name`, `displayid`, `Quality`,
    `Flags`, `BuyCount`, `BuyPrice`, `SellPrice`, `InventoryType`, `AllowableClass`, `AllowableRace`, `ItemLevel`,
    `RequiredLevel`, `maxcount`, `stackable`, `bonding`, `description`, `Material`, `sheath`, `VerifiedBuild`) VALUES
(70940, 12, 0, -1, 'Forgemaster''s Order Book', 1143, 1, 2048, 1, 0, 0, 0, -1, -1, 43, 0, 1, 1, 4, 'Every blade and breastplate, and who paid for it.', -1, 0, 0),
(70941, 12, 0, -1, 'Halden''s Muster Roll', 811, 1, 2048, 1, 0, 0, 0, -1, -1, 43, 0, 1, 1, 4, 'Page after page of names. Most of them signed with a mark.', -1, 0, 0),
(70942, 12, 0, -1, 'Pouch of Blessed Seed', 20505, 1, 2048, 1, 0, 0, 0, -1, -1, 45, 0, 1, 1, 4, 'The seeds are warm to the touch.', -1, 0, 0),
(70943, 12, 0, -1, 'Fairbanks''s Sealed Confession', 9148, 1, 2048, 1, 0, 0, 0, -1, -1, 45, 0, 1, 1, 4, 'The wax is stamped with an inquisitor''s ring.', -1, 0, 0)
    ON DUPLICATE KEY UPDATE `class` = VALUES(`class`), `subclass` = VALUES(`subclass`),
    `SoundOverrideSubclass` = VALUES(`SoundOverrideSubclass`), `name` = VALUES(`name`),
    `displayid` = VALUES(`displayid`), `Quality` = VALUES(`Quality`), `Flags` = VALUES(`Flags`),
    `BuyCount` = VALUES(`BuyCount`), `BuyPrice` = VALUES(`BuyPrice`), `SellPrice` = VALUES(`SellPrice`),
    `InventoryType` = VALUES(`InventoryType`), `AllowableClass` = VALUES(`AllowableClass`),
    `AllowableRace` = VALUES(`AllowableRace`), `ItemLevel` = VALUES(`ItemLevel`),
    `RequiredLevel` = VALUES(`RequiredLevel`), `maxcount` = VALUES(`maxcount`), `stackable` = VALUES(`stackable`),
    `bonding` = VALUES(`bonding`), `description` = VALUES(`description`), `Material` = VALUES(`Material`),
    `sheath` = VALUES(`sheath`);

DELETE FROM `creature_loot_template` WHERE `Entry` = 300940 AND `Item` = 70940;
DELETE FROM `creature_loot_template` WHERE `Entry` = 300942 AND `Item` = 70941;
DELETE FROM `creature_loot_template` WHERE `Entry` = 300946 AND `Item` = 70942;
DELETE FROM `creature_loot_template` WHERE `Entry` = 4542 AND `Item` = 70943;
INSERT INTO `creature_loot_template` (`Entry`, `Item`, `Reference`, `Chance`, `QuestRequired`, `LootMode`, `GroupId`, `MinCount`, `MaxCount`, `Comment`) VALUES
(300940, 70940, 0, 100, 1, 1, 0, 1, 1, 'Forgemaster Gideon Crell - Forgemaster''s Order Book'),
(300942, 70941, 0, 100, 1, 1, 0, 1, 1, 'Drillmaster Corin Halden - Halden''s Muster Roll'),
(300946, 70942, 0, 100, 1, 1, 0, 1, 1, 'Brother Aldous Thorne - Pouch of Blessed Seed'),
(4542, 70943, 0, 100, 1, 1, 0, 1, 1, 'High Inquisitor Fairbanks - Fairbanks''s Sealed Confession');

-- The client's hint that these bodies hold a quest item (Vishas already lists the heart, 5805, at 0).
DELETE FROM `creature_questitem` WHERE `CreatureEntry` = 3983 AND `Idx` = 1;
DELETE FROM `creature_questitem` WHERE `CreatureEntry` IN (4542, 300940, 300942, 300946) AND `Idx` = 0;
INSERT INTO `creature_questitem` (`CreatureEntry`, `Idx`, `ItemId`, `VerifiedBuild`) VALUES
(3983, 1, 5538, 0),
(4542, 0, 70943, 0),
(300940, 0, 70940, 0),
(300942, 0, 70941, 0),
(300946, 0, 70942, 0);

-- ---------------------------------------------------------------------------------------------------------------------
-- The seven new quests
-- ---------------------------------------------------------------------------------------------------------------------

-- Neutral, sharable (Flags 8), dungeon (QuestInfoID 81), QuestSortID 796 (Scarlet Monastery), no money. Quest level 33, 38
-- and 40 by wing, minimum level the wing's Finder minimum. XP difficulty 7 for the two boss quests with a blue choice
-- (90133, 90136) and 5 for the rest. Upsert: quest_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `quest_template` (`ID`, `QuestType`, `QuestLevel`, `MinLevel`, `QuestSortID`, `QuestInfoID`,
    `RewardXPDifficulty`, `RewardMoney`, `Flags`, `RewardChoiceItemID1`, `RewardChoiceItemQuantity1`,
    `RewardChoiceItemID2`, `RewardChoiceItemQuantity2`, `RewardChoiceItemID3`, `RewardChoiceItemQuantity3`,
    `RewardChoiceItemID4`, `RewardChoiceItemQuantity4`, `RewardChoiceItemID5`, `RewardChoiceItemQuantity5`,
    `AllowableRaces`, `LogTitle`, `LogDescription`, `QuestDescription`, `AreaDescription`, `QuestCompletionLog`,
    `RequiredNpcOrGo1`, `RequiredNpcOrGo2`, `RequiredNpcOrGoCount1`, `RequiredNpcOrGoCount2`, `RequiredItemId1`,
    `RequiredItemCount1`, `ObjectiveText1`, `ObjectiveText2`, `ObjectiveText3`, `ObjectiveText4`, `VerifiedBuild`)
    VALUES
(90132, 2, 33, 27, 796, 81, 5, 0, 8, 77647, 1, 77648, 1, 77649, 1, 0, 0, 0, 0, 0,
    'Unquiet Graves',
    'Lay 10 Unfettered Spirits and 5 Anguished Dead to rest in the Graveyard of the Scarlet Monastery.',
    'The Crusade buries its victims out in the yard, $N. No names, no rites. It should surprise nobody that they have not stayed down.$B$BThey are not our enemies. They are just tired. Go out among the graves and give them the rest they were owed.',
    '',
    'Return to Agent Corwin Hale at the Graveyard entrance of the Scarlet Monastery.',
    4308, 6426, 10, 5, 0, 0, '', '', '', '', 0),
(90133, 2, 33, 27, 796, 81, 7, 0, 8, 77650, 1, 77651, 1, 77652, 1, 0, 0, 0, 0, 0,
    'The Blood Mage',
    'Kill Bloodmage Thalnos in the crypt below the Graveyard of the Scarlet Monastery.',
    'There is a crypt under the graveyard, and Bloodmage Thalnos is in it. He served the Crusade when he was alive, and he drew his power from the blood of the people buried above him.$B$BHe is dead now too, and it has only made him hungrier. Every spirit in that yard is one he has already fed on. Put him down, $N, or the rest of them will never sleep.',
    '',
    'Return to Agent Corwin Hale at the Graveyard entrance of the Scarlet Monastery.',
    4543, 0, 1, 0, 0, 0, '', '', '', '', 0),
(90134, 2, 38, 32, 796, 81, 5, 0, 8, 77653, 1, 77654, 1, 77655, 1, 0, 0, 0, 0, 0,
    'Cold Iron',
    'Bring back the Forgemaster''s Order Book from Forgemaster Gideon Crell in the Armory of the Scarlet Monastery.',
    'An army needs steel, $N, and steel costs gold. The Crusade should have run out of both years ago.$B$BForgemaster Gideon Crell outfits every soldier in this wing, and he writes down every order. Somebody pays for all of it. Bring me his order book and I will find out who.',
    '',
    'Return to Captain Dorrin Ashe at the Armory entrance of the Scarlet Monastery.',
    0, 0, 0, 0, 70940, 1, '', '', '', '', 0),
(90135, 2, 38, 32, 796, 81, 5, 0, 8, 77656, 1, 77657, 1, 77658, 1, 0, 0, 0, 0, 0,
    'The Muster Roll',
    'Bring back Halden''s Muster Roll from Drillmaster Corin Halden in the Armory of the Scarlet Monastery.',
    'Drillmaster Corin Halden takes farm boys and turns them into zealots. Most of them were told they would be fighting the undead. Nobody told them about the people in the cells.$B$BHe keeps a roll of every recruit he has trained. I want it, $N. Those boys have mothers, and somebody ought to write to them.',
    '',
    'Return to Captain Dorrin Ashe at the Armory entrance of the Scarlet Monastery.',
    0, 0, 0, 0, 70941, 1, '', '', '', '', 0),
(90136, 2, 38, 32, 796, 81, 7, 0, 8, 77659, 1, 77660, 1, 77661, 1, 77662, 1, 77663, 1, 0,
    'The Champion of the Crusade',
    'Kill Herod in the Armory of the Scarlet Monastery.',
    'Herod calls himself the Champion of the Crusade, and his soldiers believe it. They have watched him win every fight he ever picked.$B$BI could break this garrison with a hundred soldiers, or you could walk into that hall and show them that their champion bleeds like anyone else. Kill Herod, $N.',
    '',
    'Return to Captain Dorrin Ashe at the Armory entrance of the Scarlet Monastery.',
    3975, 0, 1, 0, 0, 0, '', '', '', '', 0),
(90137, 2, 40, 35, 796, 81, 5, 0, 8, 77664, 1, 77665, 1, 77666, 1, 0, 0, 0, 0, 0,
    'Bitter Harvest',
    'Bring back the Pouch of Blessed Seed from Brother Aldous Thorne in the Cathedral gardens of the Scarlet Monastery.',
    'Brother Aldous Thorne keeps the Cathedral garden. He blesses every seed he plants, and he believes that anything not grown inside these walls is a weed. That includes you and me.$B$BThe Crusade has been sending his seed out to the villages. It grows thorns, $N, and nothing else will grow beside it. Bring me his pouch so I can burn it.',
    '',
    'Return to Father Anselm Gray at the Cathedral entrance of the Scarlet Monastery.',
    0, 0, 0, 0, 70942, 1, '', '', '', '', 0),
(90138, 2, 40, 35, 796, 81, 5, 0, 8, 77667, 1, 77668, 1, 77669, 1, 0, 0, 0, 0, 0,
    'Beyond the Torch',
    'Find High Inquisitor Fairbanks behind the torch in the Cathedral of the Scarlet Monastery and bring back his sealed confession.',
    'High Inquisitor Fairbanks has not been seen in months, and when I ask after him the brothers change the subject. One of them finally told me something useful: near the altar in the Cathedral there is a torch that moves when you pull it.$B$BSomebody went to a lot of trouble to hide that man, $N. Find him. If he wrote anything down, I want to read it.',
    '',
    'Return to Father Anselm Gray at the Cathedral entrance of the Scarlet Monastery.',
    0, 0, 0, 0, 70943, 1, '', '', '', '', 0)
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
    `RewardChoiceItemID5` = VALUES(`RewardChoiceItemID5`),
    `RewardChoiceItemQuantity5` = VALUES(`RewardChoiceItemQuantity5`), `AllowableRaces` = VALUES(`AllowableRaces`),
    `LogTitle` = VALUES(`LogTitle`), `LogDescription` = VALUES(`LogDescription`),
    `QuestDescription` = VALUES(`QuestDescription`), `AreaDescription` = VALUES(`AreaDescription`),
    `QuestCompletionLog` = VALUES(`QuestCompletionLog`), `RequiredNpcOrGo1` = VALUES(`RequiredNpcOrGo1`),
    `RequiredNpcOrGo2` = VALUES(`RequiredNpcOrGo2`), `RequiredNpcOrGoCount1` = VALUES(`RequiredNpcOrGoCount1`),
    `RequiredNpcOrGoCount2` = VALUES(`RequiredNpcOrGoCount2`), `RequiredItemId1` = VALUES(`RequiredItemId1`),
    `RequiredItemCount1` = VALUES(`RequiredItemCount1`), `ObjectiveText1` = VALUES(`ObjectiveText1`),
    `ObjectiveText2` = VALUES(`ObjectiveText2`), `ObjectiveText3` = VALUES(`ObjectiveText3`),
    `ObjectiveText4` = VALUES(`ObjectiveText4`);

-- The fail-closed name guards: without its items a quest's choice is cleared, never left pointing at another item.
UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0, `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0
    WHERE `ID` = 90132 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77647 AND `name` = 'Sexton''s Girdle')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77648 AND `name` = 'Gravedigger''s Belt')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77649 AND `name` = 'Mourner''s Sash'));

UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0, `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0
    WHERE `ID` = 90133 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77650 AND `name` = 'Ring of Spilled Blood')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77651 AND `name` = 'Ring of Stilled Blood')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77652 AND `name` = 'Ring of the Quiet Crypt'));

UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0, `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0
    WHERE `ID` = 90134 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77653 AND `name` = 'Crell''s Unissued Blade')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77654 AND `name` = 'Garrison Recurve')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77655 AND `name` = 'Forge-Stoker''s Staff'));

UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0, `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0
    WHERE `ID` = 90135 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77656 AND `name` = 'Deserter''s Cloak')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77657 AND `name` = 'Cape of the Broken Drill')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77658 AND `name` = 'Letter-Bearer''s Cloak'));

UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0, `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0, `RewardChoiceItemID4`
    = 0, `RewardChoiceItemQuantity4` = 0, `RewardChoiceItemID5` = 0, `RewardChoiceItemQuantity5` = 0
    WHERE `ID` = 90136 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77659 AND `name` = 'Legplates of the Last Bout')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77660 AND `name` = 'Legguards of the Held Line')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77661 AND `name` = 'Breeches of the Broken Blade')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77662 AND `name` = 'Trousers of the Empty Hall')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77663 AND `name` = 'Leggings of Answered Prayer'));

UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0, `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0
    WHERE `ID` = 90137 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77664 AND `name` = 'Seedburner''s Wraps')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77665 AND `name` = 'Briarcut Bracers')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77666 AND `name` = 'Thornproof Vambraces'));

UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0, `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0
    WHERE `ID` = 90138 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77667 AND `name` = 'Torchlit Pendant')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77668 AND `name` = 'Locket of the Hidden Room')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77669 AND `name` = 'Silenced Inquisitor''s Chain'));

DELETE FROM `quest_template_addon` WHERE `ID` IN (90132, 90133, 90134, 90135, 90136, 90137, 90138);
INSERT INTO `quest_template_addon` (`ID`, `SpecialFlags`) VALUES
(90132, 0),
(90133, 0),
(90134, 0),
(90135, 0),
(90136, 0),
(90137, 0),
(90138, 0);

DELETE FROM `quest_request_items` WHERE `ID` IN (90132, 90133, 90134, 90135, 90136, 90137, 90138);
INSERT INTO `quest_request_items` (`ID`, `EmoteOnComplete`, `EmoteOnIncomplete`, `CompletionText`, `VerifiedBuild`) VALUES
(90132, 1, 1, 'Is the yard quiet yet, $N?', 0),
(90133, 1, 1, 'Does he still feed on them, $N?', 0),
(90134, 1, 1, 'Do you have Crell''s order book?', 0),
(90135, 1, 1, 'Did you find the roll, $N?', 0),
(90136, 1, 1, 'Is he still standing?', 0),
(90137, 1, 1, 'Do you have the seed, $N?', 0),
(90138, 1, 1, 'Did you find what is behind the torch?', 0);

DELETE FROM `quest_offer_reward` WHERE `ID` IN (90132, 90133, 90134, 90135, 90136, 90137, 90138);
INSERT INTO `quest_offer_reward` (`ID`, `Emote1`, `RewardText`, `VerifiedBuild`) VALUES
(90132, 1, 'It is quieter out there. I can hear the difference from here.$B$BNobody will ever carve their names, but somebody put them to rest. That counts for something. Take one of these, $N.', 0),
(90133, 1, 'Then it is finished. He had a great many people to answer to, and I hope he meets every one of them.$B$BThese came out of the yard. Nobody is left to claim them. Choose one, $N, and wear it for them.', 0),
(90134, 1, 'Let me see. Swords, breastplates, two hundred helms... and here are the names. Some of these people give speeches about peace.$B$BI will be paying them a visit. Take something from the forge, $N. It will serve you better than it served them.', 0),
(90135, 1, 'So many names. Half of these villages are not even there anymore.$B$BI will start writing tonight. Thank you, $N. Take one of these, the nights are cold up here.', 0),
(90136, 1, 'They are already whispering about it. You can hear it all the way out here: the champion is dead.$B$BThat did more than a hundred soldiers could have. Choose what you like, $N.', 0),
(90137, 1, 'Such small things. You would never guess what they turn into.$B$BInto the fire they go. Somewhere out there, a field will grow wheat next spring instead of thorns. Thank you, $N.', 0),
(90138, 1, '<Father Gray breaks the seal and reads for a long time.>$B$BHe was not hiding. They locked him in there because of what he knew. He writes about the Ashbringer, and how a hero does not always fall to his enemies.$B$BHe does not give a name. I think he was afraid to. Keep this to yourself for now, $N. I have a feeling we are not done with it.', 0);

-- ---------------------------------------------------------------------------------------------------------------------
-- Starters and enders
-- ---------------------------------------------------------------------------------------------------------------------

DELETE FROM `creature_queststarter` WHERE `id` = 300923 AND `quest` IN (1051, 90132, 90133);
DELETE FROM `creature_queststarter` WHERE `id` = 300925 AND `quest` IN (90134, 90135, 90136);
DELETE FROM `creature_queststarter` WHERE `id` = 300926 AND `quest` IN (90137, 90138);
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES
(300923, 1051),
(300923, 90132),
(300923, 90133),
(300925, 90134),
(300925, 90135),
(300925, 90136),
(300926, 90137),
(300926, 90138);

DELETE FROM `creature_questender` WHERE `id` = 300923 AND `quest` IN (1051, 90132, 90133);
DELETE FROM `creature_questender` WHERE `id` = 300925 AND `quest` IN (90134, 90135, 90136);
DELETE FROM `creature_questender` WHERE `id` = 300926 AND `quest` IN (90137, 90138);
INSERT INTO `creature_questender` (`id`, `quest`) VALUES
(300923, 1051),
(300923, 90132),
(300923, 90133),
(300925, 90134),
(300925, 90135),
(300925, 90136),
(300926, 90137),
(300926, 90138);
