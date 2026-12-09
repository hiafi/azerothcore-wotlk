-- Wailing Caverns build, the dungeon quests WP (Q; .agents/plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md
-- 4.Q and section 7 #32 A; spec: the Dungeon quests walkthrough of docs/dungeons/wailing-caverns-rework.md, rulings 5 to
-- 9 and 67 to 69, and docs/dungeons/boss-rework-systems.md section 14). The two quest givers (301760 Disciple Tamra,
-- 301761 Disciple Halwen) and their displays are apps/dbc-tools source/npcs/wailing_caverns/dungeon_quests.py; the seven
-- new reward items are source/items/wailing_caverns_x_quest_rewards.py; the stock rewards' new stats and the two epics
-- of 914 (6481, 10919, 6504, 6505) are lines of source/items/quest_rewards.lock (the item_template, item_dbc and
-- Item.dbc rows, the creature_template rows and the item ids are the deploy's write run; this file is named so it
-- sorts after every `rev_<digits>.sql` and after rev_crafting_c7_retire.sql). Everything below is hand-written: the
-- quests' changes, the new quest 90120 and the revived 1500, the text, the spawns, the starter and ender rows, Mad
-- Magglish's move. The reward items are set by id, never looked up by name (Ragefire Chasm R-Q-m1): the ids are the
-- ones the write run mints for the `wcq_*` keys of apps/dbc-tools/source/items/item_ids.lock (76370-76376 at the time
-- of writing: the next seven after the Wailing Caverns gear's 76121-76369), and
-- apps/dbc-tools/lib/test_wailing_caverns_dungeon_quests.py pins them against the lock once the write run has minted
-- them (the deploy gate: run it between the write run and db-import, with WCQ_REQUIRE_MINTED=1). Each reward UPDATE
-- also carries a fail-closed name guard: it applies only when item_template.entry N already has the expected name, so
-- a shifted id leaves the quest unchanged instead of paying another item. The guard is a check, not a lookup.
--
-- Every UPDATE is guarded on the stock (or stub) values it replaces, so it changes nothing once applied: a text or
-- value change after the first import goes in a new file, not here (R-Q n3).
--
-- The C++ half is one hook in modules/mod-dungeon-bosses/src/WailingCaverns/npc_naralex_awakening_rework.cpp:
-- Naralex (3679) carries the quest giver flag (his template npcflag stays 0) only on normal and only once Mutanus's
-- slot is DONE, so his ender row below works exactly when he is awake at his bed on normal.
--
-- Not in this file, on purpose: 914 Leaders of the Fang keeps its chain (1490), its giver and ender (Nara Wildmane),
-- its faction (Horde) and its text; 6981 The Glowing Shard, 3369 and 3370 In Nightmares stay stock (their step is in
-- Ratchet); 999 and 3366 stay dead stubs.

-- ---------------------------------------------------------------------------------------------------------------------
-- 914 Leaders of the Fang, the open-world quest (rulings 6 and 9; Horde only, chain and faction stock)
-- ---------------------------------------------------------------------------------------------------------------------

-- XP difficulty (RewardXPDifficulty N reads questxp_dbc Difficulty_(N+1)): 7 -> 9, 300% of a normal quest (quest level
-- 22: 5,250 against 2,600).
UPDATE `quest_template` SET `RewardXPDifficulty` = 9 WHERE `ID` = 914 AND `RewardXPDifficulty` = 7;

-- The epic choice of four at item level 27: the stock Crescent Staff (6505) and Wingblade (6504) keep slots 1 and 2 (made
-- epic and restatted by quest_rewards.lock), and the two new epics take slots 3 and 4: Moonshield of the Fang (tank)
-- and Dreamer's Branch (healer). Guarded on the stock slots and on the new items' names.
UPDATE `quest_template` SET
    `RewardChoiceItemID3` = 76370,
    `RewardChoiceItemQuantity3` = 1,
    `RewardChoiceItemID4` = 76371,
    `RewardChoiceItemQuantity4` = 1
    WHERE `ID` = 914 AND `RewardChoiceItemID1` = 6505 AND `RewardChoiceItemID2` = 6504
    AND `RewardChoiceItemID3` = 0 AND `RewardChoiceItemID4` = 0 AND `RewardChoiceItemID5` = 0 AND `RewardChoiceItemID6` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76370 AND `name` = 'Moonshield of the Fang')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76371 AND `name` = 'Dreamer''s Branch');

-- ---------------------------------------------------------------------------------------------------------------------
-- The dungeon quests (all neutral, minimum level 15, the walkthrough's counts)
-- ---------------------------------------------------------------------------------------------------------------------

-- Minimum level inside the Finder band (walkthrough check 5: the band opens at 15). Quest levels stay, except 1500's
-- below.
UPDATE `quest_template` SET `MinLevel` = 15 WHERE `ID` IN (1486, 1491) AND `MinLevel` = 13;
UPDATE `quest_template` SET `MinLevel` = 15 WHERE `ID` IN (959, 962) AND `MinLevel` = 14;

-- 1486 Deviate Hides: 20 -> 5 hides (ruling 5). The stock choice stays (Slick Deviate Leggings 6480, Deviate Hide Pack
-- 918).
UPDATE `quest_template` SET `RequiredItemCount1` = 5
    WHERE `ID` = 1486 AND `RequiredItemId1` = 6443 AND `RequiredItemCount1` = 20;

-- 1487 Deviate Eradication becomes the north half: 4 Deviate Ravagers (3636) and 4 Deviate Vipers (5755); the Shamblers
-- and Dreadfangs move to the south twin, 90120 (the walkthrough: Vipers stand only in the north, Shamblers and
-- Dreadfangs only in the south, so one quest could never finish in one section).
UPDATE `quest_template` SET `RequiredNpcOrGoCount1` = 4, `RequiredNpcOrGoCount2` = 4,
    `RequiredNpcOrGo3` = 0, `RequiredNpcOrGoCount3` = 0, `RequiredNpcOrGo4` = 0, `RequiredNpcOrGoCount4` = 0
    WHERE `ID` = 1487 AND `RequiredNpcOrGo1` = 3636 AND `RequiredNpcOrGoCount1` = 7 AND `RequiredNpcOrGo2` = 5755
    AND `RequiredNpcOrGoCount2` = 7 AND `RequiredNpcOrGo3` = 5761 AND `RequiredNpcOrGoCount3` = 7
    AND `RequiredNpcOrGo4` = 5056 AND `RequiredNpcOrGoCount4` = 7;

-- 1487's rewards: the crafting rework (C7, decision 1e) retired Pattern: Deviate Scale Belt (6476 now "no longer teaches
-- anything") and disabled 1487 for it (rev_crafting_c7_retire.sql). Ruling 68 brings 1487 back as a dungeon quest, so
-- the retired pattern leaves the choice (Sizzle Stick 8071 and Dagmire Gauntlets 6481 move up to slots 1 and 2; user
-- ruling Q1 A: a choice of two) and the disable row goes. Crafting C7's data no longer lists 1487
-- (apps/dbc-tools/lib/crafting_retire_data.py), so its regenerated file neither inserts the row nor brings it back;
-- this DELETE covers a database where the older C7 file already inserted it.
UPDATE `quest_template` SET `RewardChoiceItemID1` = 8071, `RewardChoiceItemID2` = 6481, `RewardChoiceItemID3` = 0,
    `RewardChoiceItemQuantity3` = 0
    WHERE `ID` = 1487 AND `RewardChoiceItemID1` = 6476 AND `RewardChoiceItemID2` = 8071 AND `RewardChoiceItemID3` = 6481
    AND `RewardChoiceItemID4` = 0;
DELETE FROM `disables` WHERE `sourceType` = 1 AND `entry` = 1487
    AND `comment` = 'Crafting C7: rewarded a retired recipe (Deviate Eradication)';

-- 1491 Smart Drinks: 6 -> 1 Wailing Essence (ruling 5); its prerequisite 865 Raptor Horns (a Barrens quest, zone
-- context only) is removed so the Disciples can offer it. 865 points at nothing (NextQuestID 0, RewardNextQuest 0), and
-- no quest of this file is another quest's RewardNextQuest, breadcrumb or exclusive group. Ratchet reputation stays.
UPDATE `quest_template` SET `RequiredItemCount1` = 1
    WHERE `ID` = 1491 AND `RequiredItemId1` = 6464 AND `RequiredItemCount1` = 6;
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 1491 AND `PrevQuestID` = 865;

-- 962 Serpentbloom becomes neutral (AllowableRaces 690, the Horde races, -> 0) and loses its Undercity reputation
-- (faction 68, 5; a quest made neutral loses its reputation rewards, shared doc section 14 rule 4); 10 -> 3 blooms
-- (ruling 5). The stock reward stays (10919 Apothecary Gloves, restatted Intellect / Crit by quest_rewards.lock, and the
-- 10 silver).
UPDATE `quest_template` SET `AllowableRaces` = 0,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `RewardFactionID2` = 0, `RewardFactionValue2` = 0, `RewardFactionOverride2` = 0,
    `RewardFactionID3` = 0, `RewardFactionValue3` = 0, `RewardFactionOverride3` = 0,
    `RewardFactionID4` = 0, `RewardFactionValue4` = 0, `RewardFactionOverride4` = 0,
    `RewardFactionID5` = 0, `RewardFactionValue5` = 0, `RewardFactionOverride5` = 0
    WHERE `ID` = 962 AND `AllowableRaces` = 690 AND `RewardFactionID1` = 68 AND `RewardFactionValue1` = 5;
UPDATE `quest_template` SET `RequiredItemCount1` = 3
    WHERE `ID` = 962 AND `RequiredItemId1` = 5339 AND `RequiredItemCount1` = 10;

-- 959 Trouble at the Docks: no data change; Mad Magglish carries the port inside now (below).

-- 90120 The Chasm's Brood (new; the dungeon_quest block's Wailing Caverns slice 90120-90129, ids.yaml): the south twin
-- of 1487, 4 Deviate Shamblers (5761) and 4 Deviate Dreadfangs (5056). Quest level 21 and money as 1487, minimum level
-- 15, XP difficulty 7 (1487's), neutral, sharable (Flags 8), QuestSortID 718 (Wailing Caverns), QuestInfoID 81
-- (Dungeon). The green choice of two: Mossback Legguards (tank) and Shambler-moss Wraps (healer), item level 26. Upsert:
-- quest_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `quest_template` (`ID`, `QuestType`, `QuestLevel`, `MinLevel`, `QuestSortID`, `QuestInfoID`,
    `RewardXPDifficulty`, `RewardMoney`, `Flags`, `RewardChoiceItemID1`, `RewardChoiceItemQuantity1`,
    `RewardChoiceItemID2`, `RewardChoiceItemQuantity2`, `AllowableRaces`, `LogTitle`, `LogDescription`,
    `QuestDescription`, `AreaDescription`, `QuestCompletionLog`, `RequiredNpcOrGo1`, `RequiredNpcOrGo2`,
    `RequiredNpcOrGoCount1`, `RequiredNpcOrGoCount2`, `ObjectiveText1`, `ObjectiveText2`, `ObjectiveText3`,
    `ObjectiveText4`, `VerifiedBuild`) VALUES
(90120, 2, 21, 15, 718, 81, 7, 2500, 8, 76375, 1, 76376, 1, 0,
    'The Chasm''s Brood',
    'Kill 4 Deviate Shamblers and 4 Deviate Dreadfangs in the Wailing Caverns.',
    'The deviates breed fastest down here in the chasm, $N. The Shamblers root themselves in the wet stone, and the Dreadfangs hunt anything that moves near them. Every one we leave standing brings Naralex''s nightmare closer to the surface.$B$BThin them out for me. Four of each will give the Disciples room to work.',
    '',
    'Return to Disciple Halwen or Disciple Tamra in the Wailing Caverns.',
    5761, 5056, 4, 4, '', '', '', '', 0)
    ON DUPLICATE KEY UPDATE `QuestType` = VALUES(`QuestType`), `QuestLevel` = VALUES(`QuestLevel`),
    `MinLevel` = VALUES(`MinLevel`), `QuestSortID` = VALUES(`QuestSortID`), `QuestInfoID` = VALUES(`QuestInfoID`),
    `RewardXPDifficulty` = VALUES(`RewardXPDifficulty`), `RewardMoney` = VALUES(`RewardMoney`),
    `Flags` = VALUES(`Flags`), `RewardChoiceItemID1` = VALUES(`RewardChoiceItemID1`),
    `RewardChoiceItemQuantity1` = VALUES(`RewardChoiceItemQuantity1`),
    `RewardChoiceItemID2` = VALUES(`RewardChoiceItemID2`),
    `RewardChoiceItemQuantity2` = VALUES(`RewardChoiceItemQuantity2`),
    `AllowableRaces` = VALUES(`AllowableRaces`), `LogTitle` = VALUES(`LogTitle`),
    `LogDescription` = VALUES(`LogDescription`), `QuestDescription` = VALUES(`QuestDescription`),
    `AreaDescription` = VALUES(`AreaDescription`), `QuestCompletionLog` = VALUES(`QuestCompletionLog`),
    `RequiredNpcOrGo1` = VALUES(`RequiredNpcOrGo1`), `RequiredNpcOrGo2` = VALUES(`RequiredNpcOrGo2`),
    `RequiredNpcOrGoCount1` = VALUES(`RequiredNpcOrGoCount1`),
    `RequiredNpcOrGoCount2` = VALUES(`RequiredNpcOrGoCount2`);

-- The reward items of 90120 exist (the fail-closed name guard): without them the choice is cleared, never left
-- pointing at another item.
UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0
    WHERE `ID` = 90120 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76375 AND `name` = 'Mossback Legguards')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76376 AND `name` = 'Shambler-moss Wraps'));

DELETE FROM `quest_template_addon` WHERE `ID` = 90120;
INSERT INTO `quest_template_addon` (`ID`, `SpecialFlags`) VALUES (90120, 0);

-- 1500 Waking Naralex, revived from the empty stub (no giver, ender, objective or text live): kill Mutanus the
-- Devourer (3654), the full clear's quest (Mutanus needs all four Fang lords, so it finishes in neither Finder section
-- alone). The objective names the normal entry: his heroic body is a difficulty_entry_1 copy and Creature::InitEntry
-- keeps 3654 on the object, so a heroic kill credits it with no KillCredit row (Player::KilledMonsterCredit matches
-- the object's entry); the hard mode (Wake Him All at Once) is the same entry, and both kills end in BossAI::JustDied
-- with a player killer. Quest level 25 -> 22, minimum 10 -> 15, XP difficulty 7, QuestType 0 (autocomplete) -> 2,
-- QuestInfoID 1 (Group) -> 81 (Dungeon); neutral and sharable already. Two UPDATEs (R-Q m1): the quest itself, guarded
-- only on the stub's empty columns, so the Disciples never offer the empty autocomplete stub (QuestType 0 turns in at
-- once, for nothing, and a dungeon quest pays once); then its blue choice of three at item level 27, Bulwark of the
-- Waking (tank), Dreamtender's Vestments (healer) and Band of the Waking Dream (damage dealer), guarded on the revived
-- quest, its empty slots and the new items' names. If the ids moved, the quest still pays its XP with no item (as
-- 90120), never another item; the deploy gate (WCQ_REQUIRE_MINTED=1) catches that before the import.
UPDATE `quest_template` SET `QuestType` = 2, `QuestLevel` = 22, `MinLevel` = 15, `QuestInfoID` = 81,
    `RewardXPDifficulty` = 7, `RequiredNpcOrGo1` = 3654, `RequiredNpcOrGoCount1` = 1,
    `LogDescription` = 'Defeat the four Fang lords, help the Disciple of Naralex wake Naralex, and slay Mutanus the Devourer in the Wailing Caverns.',
    `QuestDescription` = 'Naralex sleeps in the deepest chamber of these caverns, and his dream has turned to nightmare. Everything twisted you see down here grows out of it.$B$BThe Fang lords feed on that dream. While Cobrahn, Anacondra, Pythas and Serpentis live, the nightmare holds him. Put them down, and the Disciple of Naralex can begin the waking.$B$BSomething in the nightmare will not let Naralex go quietly, $N. When it shows itself, destroy it.',
    `AreaDescription` = '',
    `QuestCompletionLog` = 'Return to Naralex, or to Disciple Tamra or Disciple Halwen in the Wailing Caverns.'
    WHERE `ID` = 1500 AND `QuestType` = 0 AND `RequiredNpcOrGo1` = 0 AND `RewardChoiceItemID1` = 0
    AND `LogDescription` = '' AND `QuestDescription` = '';
UPDATE `quest_template` SET
    `RewardChoiceItemID1` = 76372, `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 76373, `RewardChoiceItemQuantity2` = 1,
    `RewardChoiceItemID3` = 76374, `RewardChoiceItemQuantity3` = 1
    WHERE `ID` = 1500 AND `QuestType` = 2 AND `RequiredNpcOrGo1` = 3654
    AND `RewardChoiceItemID1` = 0 AND `RewardChoiceItemID2` = 0 AND `RewardChoiceItemID3` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76372 AND `name` = 'Bulwark of the Waking')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76373 AND `name` = 'Dreamtender''s Vestments')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76374 AND `name` = 'Band of the Waking Dream');

DELETE FROM `quest_request_items` WHERE `ID` IN (1500, 90120);
INSERT INTO `quest_request_items` (`ID`, `EmoteOnComplete`, `EmoteOnIncomplete`, `CompletionText`, `VerifiedBuild`) VALUES
(1500, 1, 1, 'Does Naralex still sleep, $N? Even here, I can feel the nightmare pulling at him.', 0),
(90120, 6, 6, 'Are there fewer Shamblers and Dreadfangs in the chasm than there were, $N?', 0);

DELETE FROM `quest_offer_reward` WHERE `ID` IN (1500, 90120);
INSERT INTO `quest_offer_reward` (`ID`, `Emote1`, `RewardText`, `VerifiedBuild`) VALUES
(1500, 4, 'The nightmare that held Naralex is broken, and the caverns already feel lighter. The Disciples of Naralex will not forget what you did here, $N. Take one of these, with our thanks.', 0),
(90120, 2, 'The chasm is quieter already. Take one of these, with the Disciples'' thanks.', 0);

-- ---------------------------------------------------------------------------------------------------------------------
-- Text (HANDOFF 4.Q: light neutral rewrites; the user approves the text before the import). The log and completion
-- lines name the inside Disciples first, then the stock ender; 1491 loses its Raptor Horns opening (no longer its
-- prerequisite); 962 loses the Undercity and the Dark Lady (its voice was the Forsaken's). Every UPDATE is guarded on
-- the stock text. 914 and the other stock texts stay. Locale rows (the `_locale` tables) are not touched.
-- ---------------------------------------------------------------------------------------------------------------------

UPDATE `quest_template` SET `LogDescription` = 'Bring 5 Deviate Hides to Disciple Tamra or Disciple Halwen in the Wailing Caverns, or to Nalpak above the cave.',
    `QuestCompletionLog` = 'Return to Disciple Tamra or Disciple Halwen in the Wailing Caverns, or to Nalpak above the cave in the Barrens.'
    WHERE `ID` = 1486 AND `LogDescription` = 'Nalpak in the Wailing Caverns wants 20 Deviate Hides.' AND `QuestCompletionLog` = 'Return to Nalpak in The Barrens.';
UPDATE `quest_template` SET `LogDescription` = 'Kill 4 Deviate Ravagers and 4 Deviate Vipers in the Wailing Caverns, then report to Disciple Tamra or Disciple Halwen inside, or to Ebru above the cave.',
    `QuestCompletionLog` = 'Return to Disciple Tamra or Disciple Halwen in the Wailing Caverns, or to Ebru above the cave in the Barrens.'
    WHERE `ID` = 1487 AND `LogDescription` = 'Ebru in the Wailing Caverns wants you to kill 7 Deviate Ravagers, 7 Deviate Vipers, 7 Deviate Shamblers and 7 Deviate Dreadfangs.' AND `QuestCompletionLog` = 'Return to Ebru in The Barrens.';
UPDATE `quest_template` SET `LogDescription` = 'Bring a portion of Wailing Essence to Disciple Tamra or Disciple Halwen in the Wailing Caverns, or to Mebok Mizzyrix in Ratchet.',
    `QuestDescription` = 'I think I found something that''ll make my smart drinks work at last!$B$BThere is a substance called Wailing Essence, and I think it is the cause of the strange plants and animals in the Barrens.  Get me some and I''ll try it in my drink!$B$BI heard the essence gathers in ectoplasmic creatures in the Wailing Caverns.  Hunt those creatures and gather the essence.',
    `QuestCompletionLog` = 'Return to Disciple Tamra or Disciple Halwen in the Wailing Caverns, or to Mebok Mizzyrix in Ratchet.'
    WHERE `ID` = 1491 AND `LogDescription` = 'Bring 6 portions of Wailing Essence to Mebok Mizzyrix in Ratchet.' AND `QuestDescription` = 'Ok, so the raptor horns didn''t work so well.  But that''s all right -- no one got rich on their first try!  And besides, I think I found something that''ll work even better in my smart drinks!$B$BThere is a substance called Wailing Essence, and I think it is the cause of the strange plants and animals in the Barrens.  Get me some and I''ll try it in my drink!$B$BI heard the essence gathers in ectoplasmic creatures in the Wailing Caverns to the west.  Hunt those creatures and gather the essence.' AND `QuestCompletionLog` = 'Return to Mebok Mizzyrix in The Barrens.';
UPDATE `quest_template` SET `LogDescription` = 'Crane Operator Bigglefuzz in Ratchet wants you to retrieve the bottle of 99-Year-Old Port from Mad Magglish, who is hiding in the southern chasm of the Wailing Caverns.',
    `QuestCompletionLog` = 'Return to Disciple Halwen or Disciple Tamra in the Wailing Caverns, or to Crane Operator Bigglefuzz at Ratchet in the Barrens.'
    WHERE `ID` = 959 AND `LogDescription` = 'Crane Operator Bigglefuzz in Ratchet wants you to retrieve the bottle of 99-Year-Old Port from Mad Magglish who is hiding in the Wailing Caverns.' AND `QuestCompletionLog` = 'Return to Crane Operator Bigglefuzz at Ratchet in the Barrens.';
UPDATE `quest_template` SET `LogDescription` = 'Collect 3 Serpentbloom in the Wailing Caverns for Disciple Halwen or Disciple Tamra, or for Apothecary Zamah in Thunder Bluff.',
    `QuestDescription` = 'The Royal Apothecary Society has sent me here for a very specific study, $n. Perhaps you wish to aid me in it.$b$bRecently I studied a rare specimen of flora named Serpentbloom. I believe in greater quantities this herb has great potential.$b$bUnfortunately Serpentbloom can only be found in the darkest recesses of the Wailing Caverns, a dangerous cave system located in the Barrens.',
    `QuestCompletionLog` = 'Return to Disciple Halwen or Disciple Tamra in the Wailing Caverns, or to Apothecary Zamah in Thunder Bluff.'
    WHERE `ID` = 962 AND `LogDescription` = 'Apothecary Zamah in Thunder Bluff wants you to collect 10 Serpentbloom.' AND `QuestDescription` = 'The Royal Apothecary Society, based in the great Undercity of Lordaeron, has sent me here for a very specific service, $n. Perhaps you wish to aid me, and in turn The Dark Lady in our efforts to advance the Forsaken.$b$bRecently I studied a rare specimen of flora named Serpentbloom. I believe in greater quantities this herb has great potential.$b$bUnfortunately Serpentbloom can only be found in the darkest recesses of the Wailing Caverns, a dangerous cave system located in the Barrens.' AND `QuestCompletionLog` = 'Return to Apothecary Zamah in Mulgore.';

-- ---------------------------------------------------------------------------------------------------------------------
-- The two Disciples: spawns, equipment, starters and enders; Naralex's ender row
-- ---------------------------------------------------------------------------------------------------------------------

-- Spawns, normal difficulty only (spawnMask 1: heroic is level 60 and its quest NPCs are absent, shared doc section 14
-- rule 7; the heroic call lists both in `normal_only_creatures`, so the generated spawnMask UPDATE leaves them), guid =
-- 10 x entry like the other dungeon builds' hand spawns. Map 43, phase 1, standing still, 300 s respawn (the stock
-- Disciple's). The positions are the designer's in-game spots, used as given (z is the floor) and not moved by the
-- measurements below, which are for the record only (3D; SELECT 2026-12-09 with the S0 rev's hidden Shambler applied;
-- the patrol distance is to the nearest point of each `waypoint_data` path of a map 43 spawn, creature_addon.path_id or
-- guid x 10, closing segment included):
--   301760 Disciple Tamra (ruling 69): -135.8897, 121.39569, -77.37568, o 2.7276762 (floor -77.404274). 30.1 yd from
--     the Finder arrival (areatrigger 228: -163.49, 132.9, -73.66); the stock Disciple of Naralex (18675) at 4.2 yd, a
--     Snake (critter, faction 190) at 29.0 yd, no hostile within 45 yd; nearest patrol path 381160 (a Deviate
--     Shambler) at 48.5 yd.
--   301761 Disciple Halwen (ruling 67): -100.75859, -106.67863, -77.65221, o 2.3114429 (floor -77.651955). 39.0 yd from
--     the section 2 start (-118.1, -73.1, -68.1). The Shambler 45724 that stood 21.2 yd away is hidden by the S0 rev
--     (s7 #24 A); the next hostile is a Deviate Shambler (49413, level 19, wander 2) at 31.8 yd and 10.6 yd higher:
--     at least 29.8 yd, outside a level 15 player's 24 yd aggro radius against it (detection 20 + 4 levels); an
--     Evolving Ectoplasm (85900, wander 5) at 43.8 yd; nearest patrol path 859630 (a Deviate Shambler) at 70.7 yd.
DELETE FROM `creature` WHERE `id` IN (301760, 301761) AND `guid` IN (3017600, 3017610);
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
    `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `MovementType`, `VerifiedBuild`,
    `CreateObject`, `Comment`) VALUES
(3017600, 301760, 43, 0, 0, 1, 1, 1, -135.8897, 121.39569, -77.37568, 2.7276762, 300, 0, 12340, 0,
    'Disciple Tamra - Wailing Caverns entrance quest giver'),
(3017610, 301761, 43, 0, 0, 1, 1, 1, -100.75859, -106.67863, -77.65221, 2.3114429, 300, 0, 12340, 0,
    'Disciple Halwen - Wailing Caverns southern chasm quest giver');

-- Their staff is Nalpak's and Ebru's (5767 / 5768 ID 1: item 1908, SELECT 2026-12-09), the look they copy. The rows are
-- their own (creature_equip_template is keyed by creature and ID); the spawns above point at ID 1.
DELETE FROM `creature_equip_template` WHERE `CreatureID` IN (301760, 301761) AND `ID` = 1;
INSERT INTO `creature_equip_template` (`CreatureID`, `ID`, `ItemID1`, `ItemID2`, `ItemID3`, `VerifiedBuild`) VALUES
(301760, 1, 1908, 0, 0, 0),
(301761, 1, 1908, 0, 0, 0);

-- Starters: Tamra (the entrance) gives the north and shared quests, Halwen (the south) the south and shared ones; 1500
-- from both. The stock givers keep theirs (Nalpak 5767, Ebru 5768, Mebok Mizzyrix 3446, Crane Operator Bigglefuzz 3665,
-- Apothecary Zamah 3419).
DELETE FROM `creature_queststarter` WHERE `id` IN (301760, 301761);
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES
(301760, 1486),
(301760, 1487),
(301760, 1491),
(301760, 1500),
(301761, 1486),
(301761, 90120),
(301761, 1491),
(301761, 959),
(301761, 962),
(301761, 1500);

-- Enders: both Disciples end every dungeon quest (a quest taken at one end or in town can be handed in at either, and
-- faction 35 is friendly to both factions, so a Horde Serpentbloom and an Alliance one both turn in inside). The stock
-- enders keep theirs; Apothecary Zamah (faction 68) is Horde, so Alliance players hand Serpentbloom in inside.
DELETE FROM `creature_questender` WHERE `id` IN (301760, 301761);
INSERT INTO `creature_questender` (`id`, `quest`) VALUES
(301760, 1486),
(301760, 1487),
(301760, 90120),
(301760, 1491),
(301760, 959),
(301760, 962),
(301760, 1500),
(301761, 1486),
(301761, 1487),
(301761, 90120),
(301761, 1491),
(301761, 959),
(301761, 962),
(301761, 1500);

-- Naralex (3679, faction 35) ends Waking Naralex at his bed. The quest giver flag that makes the row usable is set by
-- npc_naralex_rework only on normal and only once Mutanus's slot is DONE (s10 U11 B keeps him awake on heroic too, but
-- he is the ender on normal only); his template npcflag stays 0.
DELETE FROM `creature_questender` WHERE `id` = 3679 AND `quest` = 1500;
INSERT INTO `creature_questender` (`id`, `quest`) VALUES
(3679, 1500);

-- ---------------------------------------------------------------------------------------------------------------------
-- Mad Magglish moves inside (rulings 8 and 67; HANDOFF s7 #32 A)
-- ---------------------------------------------------------------------------------------------------------------------

-- His one spawn (guid 14055, map 1 in the outer cave at -658.948, -2006.91, 61.816) moves to the designer's spot in the
-- southern chasm: map 43, -107.91991, -327.27588, -61.726917, o 1.8205192 (floor -61.726974), the same guid, both
-- difficulties (spawnMask 3: a heroic run still loots the port; no outside copy). 86,400 s respawn as every map 43
-- spawn. Measured for the record (3D, SELECT 2026-12-09): four Druids of the Fang at 14.4, 14.6, 17.9 and 22.6 yd
-- (stationary, faction 270, hostile to players), a Deviate Dreadfang at 24.5 yd (wander 5), a Deviate Venomwing at 30.0
-- yd; nearest patrol path 859630 at 217.7 yd; 254.5 yd from the section 2 start. He is faction 14 and the druids 270:
-- neutral to each other (FactionTemplate 14 and 270 share no friend or enemy group), so neither fights nor assists the
-- other (CanAssistTo needs IsFriendlyTo); a group that reaches him still meets the druids, who aggro on proximity.
-- No formation, pool, game event, linked respawn, SmartAI by guid or movement override names guid 14055.
DELETE FROM `creature` WHERE `guid` = 14055 AND `id` = 3655;
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
    `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `MovementType`, `VerifiedBuild`,
    `CreateObject`, `Comment`) VALUES
(14055, 3655, 43, 0, 0, 3, 1, 1, -107.91991, -327.27588, -61.726917, 1.8205192, 86400, 0, 12340, 0,
    'Mad Magglish - Wailing Caverns southern chasm (moved inside, ruling 67)');

-- He drops his stealth inside so Finder players and bots find him (s7 #32 A): his spawn's addon row (bytes1 131072,
-- the creeping stand flag) goes, and his SmartAI row 0 (out of combat: cast Sneak 22766) goes. Row 1 (Smoke Bomb 7964
-- every 9 s in combat) stays. He has no other spawn.
DELETE FROM `creature_addon` WHERE `guid` = 14055;
DELETE FROM `smart_scripts` WHERE `entryorguid` = 3655 AND `source_type` = 0 AND `id` = 0 AND `action_param1` = 22766;
