-- Blackfathom Deeps build, the dungeon quests WP (Q;
-- .agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md 4.Q and section 7 #30 to #33 A; spec: the
-- Dungeon quests walkthrough of docs/dungeons/blackfathom-deeps-rework.md, rulings 59 to 63, and
-- docs/dungeons/boss-rework-systems.md section 14). The entrance shaman (301957 Tarug Deepcaller) and Morridune's
-- column edits (faction 35, quest ender) are apps/dbc-tools source/npcs/blackfathom_deeps/dungeon_quests.py; the eleven
-- new reward items are source/items/blackfathom_deeps_x_quest_rewards.py; the new shapes
-- of the stock rewards (6998, 7000, 7004, 16886, 16887) and the epic turn of the two capstone blues (7001, 7002) are
-- lines of source/items/quest_rewards.lock (the item_template, item_dbc and Item.dbc rows, the creature_template rows
-- and the item ids are the deploy's write run; this file is named so it sorts after every `rev_<digits>.sql`).
-- Everything below is hand-written: the quests' changes, the new quest 90123, the text, the entrance shaman's spawn,
-- the starter and ender rows, the globe's loot condition and item flag, and the condition on Morridune's teleport.
-- The reward items are set by id, never looked up by name (Ragefire Chasm R-Q-m1): the ids are the ones the write run
-- mints for the `bfdq_*` keys of apps/dbc-tools/source/items/item_ids.lock (76834-76844 at the time of writing: the
-- next eleven after the Blackfathom Deeps gear's last, 76833), and
-- apps/dbc-tools/lib/test_blackfathom_deeps_dungeon_quests.py pins them against the lock once the write run has minted
-- them (the deploy gate: run it between the write run and db-import, with BFDQ_REQUIRE_MINTED=1). Each reward UPDATE
-- also carries a fail-closed name guard: it applies only when item_template.entry N already has the expected name, so
-- a shifted id leaves the quest unchanged instead of paying another item. The guard is a check, not a lookup. The stock
-- half of a change (factions, levels, counts, the stock items' slots) is its own UPDATE, guarded on the stock values
-- only, so a shifted id never holds it back.
--
-- Ordering: the deploy's write run must mint items 76834-76844 before db-import applies this file (the name guards fail
-- closed, and AC's updater records the file once it is applied, so a pass before the mint leaves 90123's choice
-- cleared and the new slots of 1199, 1200, 6561 and 6921 empty, and rerunning db-import does not reapply it). Recovery
-- if that ever happens: a new follow-up file that reruns the name-guarded UPDATEs.
--
-- Every UPDATE is guarded on the stock values it replaces, so it changes nothing once applied: a text or value change
-- after the first import goes in a new file, not here.
--
-- Not in this file, on purpose: 1200 and 6561 keep their givers, enders, races, chain, reputation and text (open-world
-- capstones; only their XP and their choice change); 1198, 3765, 6562, 6563 and 6564 stay open world and untouched
-- (3765 and 6564 stay breadcrumbs, the walkthrough's chain lockout note); 908 and 909 stay dead data; the class quests
-- 1740, 1442 and 9692 are untouched; the quest drops stay on their normal loot ids (L's file, rule 54). No C++.

-- ---------------------------------------------------------------------------------------------------------------------
-- The capstones: 1200 Blackfathom Villainy (Alliance, after 1198) and 6561 Blackfathom Villainy (Horde), given by
-- Argent Guard Thaelrid inside (step 1, ruling 59)
-- ---------------------------------------------------------------------------------------------------------------------

-- XP difficulty (RewardXPDifficulty N reads questxp_dbc Difficulty_(N+1)): 7 -> 9, 300% of a normal quest, as Razorfen
-- Kraul's 1101 and 1102.
UPDATE `quest_template` SET `RewardXPDifficulty` = 9 WHERE `ID` IN (1200, 6561) AND `RewardXPDifficulty` = 7;

-- The epic choice of four at item level 32: the stock Gravestone Scepter (7001) and Arctic Buckler (7002) keep slots 1
-- and 2 (made epic and restatted by quest_rewards.lock), and the two new epics take slots 3 and 4: Argent Guard's Blade
-- (Strength) and Dawnwatcher's Cloak (Agility). Guarded on the stock slots and on the new items' names.
UPDATE `quest_template` SET
    `RewardChoiceItemID3` = 76843,
    `RewardChoiceItemQuantity3` = 1,
    `RewardChoiceItemID4` = 76844,
    `RewardChoiceItemQuantity4` = 1
    WHERE `ID` IN (1200, 6561) AND `RewardChoiceItemID1` = 7001 AND `RewardChoiceItemID2` = 7002
    AND `RewardChoiceItemID3` = 0 AND `RewardChoiceItemID4` = 0 AND `RewardChoiceItemID5` = 0
    AND `RewardChoiceItemID6` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76843 AND `name` = 'Argent Guard''s Blade')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76844 AND `name` = 'Dawnwatcher''s Cloak');

-- ---------------------------------------------------------------------------------------------------------------------
-- The dungeon quests (all neutral, no reputation, minimum level 19: the Finder minimum, section 7 #30 A)
-- ---------------------------------------------------------------------------------------------------------------------

-- 971 Knowledge in the Deeps becomes neutral (AllowableRaces 1101, the Alliance races, -> 0) and loses its Ironforge
-- reputation (faction 47, 3; a quest made neutral loses its reputation rewards, shared doc section 14 rule 4); its
-- minimum level is 19 already. Its Sustaining Ring (6743) stays.
UPDATE `quest_template` SET `AllowableRaces` = 0,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0
    WHERE `ID` = 971 AND `AllowableRaces` = 1101 AND `MinLevel` = 19 AND `RewardFactionID1` = 47
    AND `RewardFactionValue1` = 3 AND `RewardFactionID2` = 0;

-- The Lorgalis Manuscript (5359, Quality 1) needs no item change (section 7 #31 A asked for party loot, and the
-- server already gives it): mod-quest-loot-party sets freeforall on every Quality 1 quest drop, so each group member
-- with the quest gets their own copy, and the Pitted Iron Chest (13949, not consumable, personal fill) refills for each
-- player who opens it in turn. An ITEM_FLAG_MULTI_DROP (2048) update on 5359 would be a no-op, so there is none.

-- 1199 Twilight Falls becomes neutral and loses its Argent Dawn (529, 7) and Darnassus (69, 7) reputation; minimum
-- level 20 -> 19; 10 pendants -> 5 (the designer's ruled count; mod-quest-loot-party already gives every holder their
-- own pendant per drop, so supply was never the constraint, section 7 #30 and review R-Q D1). The stock reward
-- gave both items (6998 Nimbus Boots and 7000 Heartwood Girdle, FS flag 18): they become choice slots 1 and 2 (step
-- 4), and the Strength green takes slot 3 (below).
UPDATE `quest_template` SET `AllowableRaces` = 0, `MinLevel` = 19, `RequiredItemCount1` = 5,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `RewardFactionID2` = 0, `RewardFactionValue2` = 0, `RewardFactionOverride2` = 0,
    `RewardItem1` = 0, `RewardAmount1` = 0, `RewardItem2` = 0, `RewardAmount2` = 0,
    `RewardChoiceItemID1` = 6998, `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 7000, `RewardChoiceItemQuantity2` = 1
    WHERE `ID` = 1199 AND `AllowableRaces` = 1101 AND `MinLevel` = 20 AND `RequiredItemId1` = 5879
    AND `RequiredItemCount1` = 10 AND `RewardFactionID1` = 529 AND `RewardFactionValue1` = 7
    AND `RewardFactionID2` = 69 AND `RewardFactionValue2` = 7 AND `RewardFactionID3` = 0
    AND `RewardItem1` = 6998 AND `RewardItem2` = 7000 AND `RewardChoiceItemID1` = 0;

-- 1199's slot 3: Cultbreaker Gauntlets.
UPDATE `quest_template` SET `RewardChoiceItemID3` = 76834, `RewardChoiceItemQuantity3` = 1
    WHERE `ID` = 1199 AND `RewardChoiceItemID1` = 6998 AND `RewardChoiceItemID2` = 7000 AND `RewardChoiceItemID3` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76834 AND `name` = 'Cultbreaker Gauntlets');

-- 1275 Researching the Corruption becomes neutral and loses its Darnassus reputation (69, 5); minimum level 18 -> 19;
-- 8 stems -> 5 (the designer's ruled count, as the pendants). Its prerequisite 3765 (The Corruption Abroad, a talk step
-- in the world) goes: zone context only (shared doc section 14 rule 5). 3765 keeps its RewardNextQuest 1275, so it
-- stays a breadcrumb that can no longer be taken once 1275 is (Player::SatisfyQuestNextChain; the walkthrough's chain
-- note).
-- Its Beetle Clasps (7003) and Prelacy Cape (7004) stay.
UPDATE `quest_template` SET `AllowableRaces` = 0, `MinLevel` = 19, `RequiredItemCount1` = 5,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0
    WHERE `ID` = 1275 AND `AllowableRaces` = 1101 AND `MinLevel` = 18 AND `RequiredItemId1` = 5952
    AND `RequiredItemCount1` = 8 AND `RewardFactionID1` = 69 AND `RewardFactionValue1` = 5 AND `RewardFactionID2` = 0;
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 1275 AND `PrevQuestID` = 3765;

-- 6565 Allegiance to the Old Gods becomes neutral (AllowableRaces 690, the Horde races, -> 0) and loses its Darkspear
-- reputation (530, 7); minimum level 17 -> 19. Its prerequisite 6564 (the Damp Note, which drops outside the portal)
-- goes; 6564 keeps its RewardNextQuest 6565 and stays a breadcrumb, as 3765. Kill Lorgus Jett (12902): his heroic body
-- is a difficulty_entry_1 copy and Creature::InitEntry keeps the normal entry on the object, so a heroic kill credits
-- him (his death ends in BossAI::JustDied). Its Band of the Fist (17694) and Chestnut Mantle (17695) stay.
UPDATE `quest_template` SET `AllowableRaces` = 0, `MinLevel` = 19,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0
    WHERE `ID` = 6565 AND `AllowableRaces` = 690 AND `MinLevel` = 17 AND `RequiredNpcOrGo1` = 12902
    AND `RewardFactionID1` = 530 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0;
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 6565 AND `PrevQuestID` = 6564;

-- 6921 Amongst the Ruins becomes neutral and loses its Darkspear reputation (530, 7); minimum level 21 -> 19. The
-- Fathom Core (16762, party loot already) stays the Fathom Stone's (GO 177964, loot 15100) on the Forgotten Pool floor,
-- Old Serra'kis's (ruling 1): the reason to dive. Its money (4500) stays.
UPDATE `quest_template` SET `AllowableRaces` = 0, `MinLevel` = 19,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0
    WHERE `ID` = 6921 AND `AllowableRaces` = 690 AND `MinLevel` = 21 AND `RequiredItemId1` = 16762
    AND `RewardFactionID1` = 530 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0;

-- 6921's green choice of three (it pays no item today): Deepdiver's Hood, Ruinwalker's Legplates, Fathomstone Loop.
UPDATE `quest_template` SET
    `RewardChoiceItemID1` = 76835, `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 76836, `RewardChoiceItemQuantity2` = 1,
    `RewardChoiceItemID3` = 76837, `RewardChoiceItemQuantity3` = 1
    WHERE `ID` = 6921 AND `RewardChoiceItemID1` = 0 AND `RewardChoiceItemID2` = 0 AND `RewardChoiceItemID3` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76835 AND `name` = 'Deepdiver''s Hood')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76836 AND `name` = 'Ruinwalker''s Legplates')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76837 AND `name` = 'Fathomstone Loop');

-- 6922 Baron Aquanis becomes neutral and loses its Darkspear reputation (530, 7); minimum level 21 -> 19. The Strange
-- Water Globe (16782, Baron's drop, party loot already) still starts it; its Outlaw Sabre (16886) and Witch's Finger
-- (16887) stay (restatted by quest_rewards.lock).
UPDATE `quest_template` SET `AllowableRaces` = 0, `MinLevel` = 19,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0
    WHERE `ID` = 6922 AND `AllowableRaces` = 690 AND `MinLevel` = 21 AND `RequiredItemId1` = 16782
    AND `RewardFactionID1` = 530 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0;

-- The globe's Horde-only loot condition goes (walkthrough check 2: `conditions` source type 1 LOOT_TEMPLATE_CREATURE,
-- group 12876 Baron's lootid, condition 6 TEAM 67 Horde), so both factions loot it; the heroic body's copy of the row
-- (lib/loot_tables.py derive_heroic_copies) never had one. Its required level 21 goes too (stock: below the new quest
-- minimum 19, a level 19 or 20 player could loot the globe but not start the quest with it; ruling 10's "no required
-- level"). The item itself is flagged Horde only (FlagsExtra 1, ITEM_FLAG2_FACTION_HORDE): the loot code hides it from
-- the Alliance and the client refuses it, so the flag goes too (its own guarded UPDATE).
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 1 AND `SourceGroup` = 12876 AND `SourceEntry` = 16782
    AND `ConditionTypeOrReference` = 6 AND `ConditionValue1` = 67;
UPDATE `item_template` SET `RequiredLevel` = 0 WHERE `entry` = 16782 AND `RequiredLevel` = 21;
UPDATE `item_template` SET `FlagsExtra` = 0 WHERE `entry` = 16782 AND `FlagsExtra` = 1;

-- 90123 The Old God's Pet (new; the dungeon_quest block's Blackfathom Deeps id, ids.yaml `blackfathom_deeps`): kill
-- Aku'mai (4829). The objective names the normal entry: her heroic body is a difficulty_entry_1 copy and
-- Creature::InitEntry keeps the normal entry on the object, so a heroic kill credits it (Player::KilledMonsterCredit
-- matches the object's entry); the hard mode (The Void) is the same entry under a script, and her death ends in
-- BossAI::JustDied with a player killer either way. Quest level 27, minimum 19, XP difficulty 7, no money, neutral,
-- sharable (Flags 8), QuestSortID 719 (Blackfathom Deeps), QuestInfoID 81 (Dungeon). The dungeon's blue choice of five
-- at item level 32, one per role: Girdle of the Drowned Temple (tank), Tidebreaker (Strength), Deepfathom Harpoon Gun
-- (Agility), Orb of the Sunken Moon (caster), Vestments of Elune's Tears (healer). Upsert: quest_template rows are
-- never deleted (codestyle-sql not_delete).
INSERT INTO `quest_template` (`ID`, `QuestType`, `QuestLevel`, `MinLevel`, `QuestSortID`, `QuestInfoID`,
    `RewardXPDifficulty`, `RewardMoney`, `Flags`, `RewardChoiceItemID1`, `RewardChoiceItemQuantity1`,
    `RewardChoiceItemID2`, `RewardChoiceItemQuantity2`, `RewardChoiceItemID3`, `RewardChoiceItemQuantity3`,
    `RewardChoiceItemID4`, `RewardChoiceItemQuantity4`, `RewardChoiceItemID5`, `RewardChoiceItemQuantity5`,
    `AllowableRaces`, `LogTitle`, `LogDescription`, `QuestDescription`, `AreaDescription`, `QuestCompletionLog`,
    `RequiredNpcOrGo1`, `RequiredNpcOrGoCount1`, `ObjectiveText1`, `ObjectiveText2`, `ObjectiveText3`,
    `ObjectiveText4`, `VerifiedBuild`) VALUES
(90123, 2, 27, 19, 719, 81, 7, 0, 8, 76838, 1, 76839, 1, 76840, 1, 76841, 1, 76842, 1, 0,
    'The Old God''s Pet',
    'Kill Aku''mai at the Altar of the Deeps in Blackfathom Deeps.',
    'Something old sleeps beneath this temple, $N, and Aku''mai is its pet. The Twilight''s Hammer feeds the beast the lives of the innocent, and every offering makes it stronger and the water fouler.$B$BThe elements here cry out against it. The water itself is sick.$B$BGo past the Moonshrine to the Altar of the Deeps and kill Aku''mai. Without the beast, the Hammer''s worship is only words, and the water may yet heal.',
    '',
    'Return to Tarug Deepcaller at the entrance of Blackfathom Deeps, or to Morridune at the Altar of the Deeps.',
    4829, 1, '', '', '', '', 0)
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
    `RewardChoiceItemQuantity5` = VALUES(`RewardChoiceItemQuantity5`),
    `AllowableRaces` = VALUES(`AllowableRaces`), `LogTitle` = VALUES(`LogTitle`),
    `LogDescription` = VALUES(`LogDescription`), `QuestDescription` = VALUES(`QuestDescription`),
    `AreaDescription` = VALUES(`AreaDescription`), `QuestCompletionLog` = VALUES(`QuestCompletionLog`),
    `RequiredNpcOrGo1` = VALUES(`RequiredNpcOrGo1`), `RequiredNpcOrGoCount1` = VALUES(`RequiredNpcOrGoCount1`);

-- The reward items of 6921 and 90123 exist (the fail-closed name guard): without them the new quest's choice is
-- cleared, never left pointing at another item (6921's slots stay 0 by its own guarded UPDATE above).
UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0, `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0,
    `RewardChoiceItemID4` = 0, `RewardChoiceItemQuantity4` = 0, `RewardChoiceItemID5` = 0,
    `RewardChoiceItemQuantity5` = 0
    WHERE `ID` = 90123 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76838 AND `name` = 'Girdle of the Drowned Temple')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76839 AND `name` = 'Tidebreaker')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76840 AND `name` = 'Deepfathom Harpoon Gun')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76841 AND `name` = 'Orb of the Sunken Moon')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76842 AND `name` = 'Vestments of Elune''s Tears'));

DELETE FROM `quest_template_addon` WHERE `ID` = 90123;
INSERT INTO `quest_template_addon` (`ID`, `SpecialFlags`) VALUES
(90123, 0);

DELETE FROM `quest_request_items` WHERE `ID` = 90123;
INSERT INTO `quest_request_items`
    (`ID`, `EmoteOnComplete`, `EmoteOnIncomplete`, `CompletionText`, `VerifiedBuild`) VALUES
(90123, 6, 6, 'The water still tastes of the Old God, $N. Is Aku''mai dead?', 0);

DELETE FROM `quest_offer_reward` WHERE `ID` = 90123;
INSERT INTO `quest_offer_reward` (`ID`, `Emote1`, `RewardText`, `VerifiedBuild`) VALUES
(90123, 2, 'It is done. I can feel the water settling already.$B$BThe Earthen Ring will not forget this, $N. Choose what serves you best.', 0);

-- ---------------------------------------------------------------------------------------------------------------------
-- Text (HANDOFF 4.Q: light neutral rewrites; the user approves the text before the import). The log and completion
-- lines name the inside enders only (no directions to one faction's city: shared doc section 14, Neutral text); the
-- stock enders keep their rows. Every UPDATE is guarded on the stock text. Stock text that is neutral already stays
-- (1199's and 1275's descriptions and progress text, 1275's and 6565's and 6922's turn-in text, 6565's and 6921's
-- progress text). Locale rows (the `_locale` tables) are not touched.
-- ---------------------------------------------------------------------------------------------------------------------

UPDATE `quest_template` SET `LogDescription` = 'Bring the Lorgalis Manuscript to Tarug Deepcaller at the entrance of Blackfathom Deeps or to Morridune at the Altar of the Deeps.',
    `QuestDescription` = 'There are rumors of an old piece of lore, the Lorgalis Manuscript, at the bottom of Blackfathom Deeps. This place was the dwelling of long-dead elves who held great knowledge before their temple fell to ruin.$B$BGerrig Bonegrip of Ironforge collects such lore. Old lore. Powerful lore. Lore that opens doorways, and lore that can awaken Those Who Sleep. Better it come out into the light than stay down here for the Twilight''s Hammer to find.$B$BSearch the Deeps for the manuscript, $N. Do this, and it will not be forgotten.',
    `QuestCompletionLog` = 'Return to Tarug Deepcaller at the entrance of Blackfathom Deeps, or to Morridune at the Altar of the Deeps.'
    WHERE `ID` = 971 AND `LogDescription` = 'Bring the Lorgalis Manuscript to Gerrig Bonegrip in the Forlorn Cavern in Ironforge.' AND `QuestDescription` LIKE 'As you might know, I collect lore.%' AND `QuestCompletionLog` = 'Return to Gerrig Bonegrip in Dun Morogh.';
UPDATE `quest_request_items` SET `CompletionText` = 'Have you found the Lorgalis Manuscript, $N? It lies somewhere in the deep halls of this temple.'
    WHERE `ID` = 971 AND `CompletionText` = 'The journey to Ashenvale is long, and your task is not easy. But if you get me the manuscript, $N...then your reward will be great.';
UPDATE `quest_offer_reward` SET `RewardText` = 'You found the manuscript! Copies will be made, and the ancient knowledge of Lorgalis will not rot in the dark with the rest of this temple.$B$BYour service is more than you know, $N. Take this as a token of thanks.'
    WHERE `ID` = 971 AND `RewardText` LIKE 'You found the manuscript! What a joyous day this is!%';

UPDATE `quest_template` SET `LogDescription` = 'Bring 5 Twilight Pendants to Tarug Deepcaller at the entrance of Blackfathom Deeps or to Morridune at the Altar of the Deeps.',
    `QuestCompletionLog` = 'Return to Tarug Deepcaller at the entrance of Blackfathom Deeps, or to Morridune at the Altar of the Deeps.'
    WHERE `ID` = 1199 AND `LogDescription` = 'Bring 10 Twilight Pendants to Argent Guard Manados in Darnassus.' AND `QuestCompletionLog` = 'Return to Argent Guard Manados at Craftsmen''s Terrace in Darnassus.';
UPDATE `quest_offer_reward` SET `RewardText` = 'You are no doubt of brave and noble blood, $N. The Twilight''s Hammer will think twice before it gathers here again.'
    WHERE `ID` = 1199 AND `RewardText` = 'You are no doubt of brave and noble blood, $N. The Argent Dawn commends you for your efforts against evil.';

UPDATE `quest_template` SET `LogDescription` = 'Bring 5 Corrupted Brain Stems to Tarug Deepcaller at the entrance of Blackfathom Deeps or to Morridune at the Altar of the Deeps.',
    `QuestCompletionLog` = 'Return to Tarug Deepcaller at the entrance of Blackfathom Deeps, or to Morridune at the Altar of the Deeps.'
    WHERE `ID` = 1275 AND `LogDescription` = 'Gershala Nightwhisper in Auberdine wants 8 Corrupt Brain stems.' AND `QuestCompletionLog` = 'Return to Gershala Nightwhisper at Auberdine in Darkshore.';

UPDATE `quest_template` SET `LogDescription` = 'Kill Lorgus Jett in Blackfathom Deeps, then return to Tarug Deepcaller at the entrance or to Morridune at the Altar of the Deeps.',
    `QuestDescription` = 'This Twilight''s Hammer follower cannot be allowed to complete his plan. The Twilight''s Hammer do not understand the spirits of nature. They believe in the Old Gods, creatures of chaos and destruction that were long ago defeated. This Lorgus cannot be allowed to succeed. You must stop him, $N. I cannot do it myself. I am too weak.$B$BGo deeper into Blackfathom Deeps, find him, and kill him. Return to me when it''s done.',
    `QuestCompletionLog` = 'Return to Tarug Deepcaller at the entrance of Blackfathom Deeps, or to Morridune at the Altar of the Deeps.'
    WHERE `ID` = 6565 AND `LogDescription` = 'Kill Lorgus Jett in Blackfathom Deeps and then return to Je''neu Sancrea in Ashenvale.' AND `QuestDescription` LIKE '%Return to me here at Zoram''gar when it''s done.' AND `QuestCompletionLog` = 'Return to Je''neu Sancrea at Zoram''gar Outpost in Ashenvale.';

UPDATE `quest_template` SET `LogDescription` = 'Bring the Fathom Core to Tarug Deepcaller at the entrance of Blackfathom Deeps or to Morridune at the Altar of the Deeps.',
    `QuestDescription` = 'The Twilight''s Hammer has moved into the Moonshrine Ruins of Blackfathom Deeps. Their presence can only serve to coerce the elements into working against us. If left unchecked, this region will be theirs for good.$B$B$N, find the ruin''s fathom stone. It lies on the floor of the Forgotten Pool, where Old Serra''kis hunts. In it is a fathom core, a device that, when properly read, will relate a history of all elemental activity. If I have it, the Earthen Ring can maybe do something to stop them!',
    `QuestCompletionLog` = 'Return to Tarug Deepcaller at the entrance of Blackfathom Deeps, or to Morridune at the Altar of the Deeps.'
    WHERE `ID` = 6921 AND `LogDescription` = 'Bring the Fathom Core to Je''neu Sancrea at Zoram''gar Outpost, Ashenvale.' AND `QuestDescription` LIKE 'The Twilight''s Hammer has moved into the Moonshrine Ruins of Blackfathom Deeps.%' AND `QuestCompletionLog` = 'Return to Je''neu Sancrea at Zoram''gar Outpost in Ashenvale.';
UPDATE `quest_offer_reward` SET `RewardText` = 'This is exactly what I need! A fathom core is an incredible well of information that we will be able to draw much good from. Whatever the Twilight''s Hammer is up to in there, and believe me when I say it is no good, my comrades and I will now uncover.$b$bYou''ve done well here today; the Earthen Ring looks upon you warmly for assisting us, whatever banner you fight under.'
    WHERE `ID` = 6921 AND `RewardText` LIKE 'This is exactly what I need!%You''ve also helped the Horde as a whole, and for that you should be proud.';

UPDATE `quest_template` SET `LogDescription` = 'Bring the Strange Water Globe to Tarug Deepcaller at the entrance of Blackfathom Deeps or to Morridune at the Altar of the Deeps.',
    `QuestDescription` = 'The defeated water elemental has left behind a strange water globe. You surmise that the object somehow fed the beast energy. Inside the globe, a putrid-looking form of water sloshes about. The globe itself seems impervious to any sort of physical force.$B$BIf anyone can make any sense of this item, it would be the Earthen Ring. Their shaman Tarug Deepcaller waits at the entrance of Blackfathom Deeps.',
    `QuestCompletionLog` = 'Return to Tarug Deepcaller at the entrance of Blackfathom Deeps, or to Morridune at the Altar of the Deeps.'
    WHERE `ID` = 6922 AND `LogDescription` = 'Bring the Strange Water Globe to Je''neu Sancrea at Zoram''gar Outpost, Ashenvale.' AND `QuestDescription` LIKE '%He is located at the Horde''s Zoram''gar Outpost in Ashenvale.' AND `QuestCompletionLog` IS NULL;
UPDATE `quest_request_items` SET `CompletionText` = 'Ah, hello again, $N. I was just reading the waters of this place, much like I always do. What have you brought me?'
    WHERE `ID` = 6922 AND `CompletionText` LIKE 'Ah, hello again $N.  I was just reading the waves the sea%';

-- ---------------------------------------------------------------------------------------------------------------------
-- Morridune's teleport to Darnassus (gossip menu 321, option 0, his stock SmartAI casts 9268 on select): kept for the
-- Alliance only (section 7 #32 A). Now that he is faction 35 and ends the dungeon quests, a Horde player would
-- otherwise be sent into Darnassus. CONDITION_SOURCE_TYPE_GOSSIP_MENU_OPTION (15), condition 6 TEAM 469 (Alliance).
-- ---------------------------------------------------------------------------------------------------------------------

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 15 AND `SourceGroup` = 321 AND `SourceEntry` = 0;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`, `SourceGroup`, `SourceEntry`, `SourceId`, `ElseGroup`,
    `ConditionTypeOrReference`, `ConditionTarget`, `ConditionValue1`, `ConditionValue2`, `ConditionValue3`,
    `NegativeCondition`, `ErrorType`, `ErrorTextId`, `ScriptName`, `Comment`) VALUES
(15, 321, 0, 0, 0, 6, 0, 469, 0, 0, 0, 0, 0, '', 'Morridune - Show the Darnassus teleport option to Alliance players only');

-- ---------------------------------------------------------------------------------------------------------------------
-- The entrance shaman's spawn; the starters and enders
-- ---------------------------------------------------------------------------------------------------------------------

-- Normal difficulty only (spawnMask 1: heroic is level 60 and its quest NPCs are absent, shared doc section 14 rule 7;
-- the heroic call lists 301957 in `normal_only_creatures`, so the generated spawnMask UPDATE leaves it), guid = 10 x
-- entry like the other dungeon builds' hand spawns. Map 48, phase 1, standing still, 300 s respawn. The designer's spot
-- (ruling 62), used as given; measured for the record (3D, SELECT 2026-12-11): 16.5 yd from the Finder arrival
-- (areatrigger 257: -151.89, 106.96, -39.87), the nearest creature a Murkshallow Snapclaw (guid 18716, wander 5) at
-- 45.2 yd, the nearest patrol path (262980) at 383.9 yd. Morridune has no spawn: the Altar of the Deeps summons him.
DELETE FROM `creature` WHERE `guid` = 3019570 AND `id` = 301957;
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
    `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `currentwaypoint`,
    `curhealth`, `curmana`, `MovementType`, `npcflag`, `unit_flags`, `dynamicflags`, `ScriptName`, `VerifiedBuild`,
    `CreateObject`, `Comment`) VALUES
(3019570, 301957, 48, 0, 0, 1, 1, 0, -161.936, 94.394, -43.664, 0.678, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
    'Blackfathom Deeps Q: Tarug Deepcaller, the entrance quest giver (ruling 62)');

-- Starters: the entrance shaman gives every dungeon quest but 6922 (the globe starts it): 971, 1199, 1275, 6565, 6921
-- and 90123. The stock givers keep theirs: Gerrig Bonegrip 2786 (971), Argent Guard Manados 4784 (1199), Gershala
-- Nightwhisper 8997 (1275), Je'neu Sancrea 12736 (6565, 6921). Morridune gives nothing (he stands past the last boss).
DELETE FROM `creature_queststarter` WHERE `id` IN (301957, 6729);
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES
(301957, 971),
(301957, 1199),
(301957, 1275),
(301957, 6565),
(301957, 6921),
(301957, 90123);

-- Enders: the entrance shaman and Morridune (both faction 35, friendly to both factions) end all seven; the stock
-- enders (Gerrig, Manados, Gershala, Je'neu Sancrea) keep their rows.
DELETE FROM `creature_questender` WHERE `id` IN (301957, 6729);
INSERT INTO `creature_questender` (`id`, `quest`) VALUES
(301957, 971),
(301957, 1199),
(301957, 1275),
(301957, 6565),
(301957, 6921),
(301957, 6922),
(301957, 90123),
(6729, 971),
(6729, 1199),
(6729, 1275),
(6729, 6565),
(6729, 6921),
(6729, 6922),
(6729, 90123);
