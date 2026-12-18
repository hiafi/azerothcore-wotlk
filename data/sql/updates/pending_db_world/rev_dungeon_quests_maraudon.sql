-- Maraudon build, the dungeon quests WP (Q; .agents/plans/maraudon-build/maraudon-build.HANDOFF.md 4.Q and section 7
-- #29 A; spec: the Dungeon quests walkthrough of docs/dungeons/maraudon-rework.md, decisions 44 to 50, its Designer's
-- points and checks 1 to 10, and docs/dungeons/boss-rework-systems.md section 14). The four dryads (302112 the Orange
-- end dryad, 302113-302115 the section dryads) are apps/dbc-tools source/npcs/maraudon/dungeon_quests.py; the sixteen
-- new reward items are source/items/maraudon_x_quest_rewards.py (stock shapes only, no new shape); the new shapes,
-- item levels and qualities of the stock rewards (17705, 17743, 17753, 17774, 17775, 17777) are lines of
-- source/items/quest_rewards.lock (the item_template, item_dbc and Item.dbc rows, the creature_template rows and the
-- item ids are the deploy's write run; this file is named so it sorts after every `rev_<digits>.sql`). Everything
-- below is hand-written: the quests' changes, the new quest 90125, the text, the Shadowshard Fragment drops on
-- Purple's satyrs, the Vylestem Vine's faction, the three section dryads' spawns, the starter and ender rows and the
-- dryads' replacement Amulet of Spirits gossip.
-- The reward items are set by id, never looked up by name (Ragefire Chasm R-Q-m1): the ids are the ones the write run
-- mints for the `maraq_*` keys of apps/dbc-tools/source/items/item_ids.lock (77208-77223 at the time of writing: the
-- next sixteen after the Maraudon gear's last, 77207), and apps/dbc-tools/lib/test_mara_dungeon_quests.py pins them
-- against the lock once the write run has minted them (the deploy gate: run it between the write run and db-import,
-- with MARAQ_REQUIRE_MINTED=1). Each reward UPDATE also carries a fail-closed name guard: it applies only when
-- item_template.entry N already has the expected name, so a shifted id leaves the slots empty instead of paying
-- another item. The guard is a check, not a lookup. The stock half of a change (races, levels, reputation, a stock
-- item's slot) is its own UPDATE, guarded on the stock values only, so a shifted id never holds it back.
--
-- Ordering: the deploy's write run must mint items 77208-77223 before db-import applies this file (the name guards fail
-- closed, and AC's updater records the file once it is applied, so a pass before the mint leaves the new slots empty
-- and 90125's choice cleared, and rerunning db-import does not reapply it). Recovery if that ever happens: a new
-- follow-up file that reruns the name-guarded UPDATEs.
--
-- Every UPDATE is guarded on the stock values it replaces, so it changes nothing once applied: a text or value change
-- after the first import goes in a new file, not here.
--
-- Not in this file, on purpose: the three Alliance copies (7041 Vyletongue Corruption, 7065 Corruption of Earth and
-- Seed, 7070 Shadowshard Fragments) keep their givers, enders, races, reputation, text and fill step (each joins its
-- neutral twin's exclusive group; 7065 also takes 7064's new rewards, below); the stock city and Desolace givers and
-- enders keep their rows (Willow, Vark Battlescar, Cavindra, Selendra, Centaur Pariah, Uthel'nay); 7066 Seed of Life
-- keeps its chain, giver (Zaetar's Spirit), ender (Keeper Remulos), text, money and Cenarion Circle reputation (shared
-- doc section 14 rule 1); the quest drops of the bosses and trash (the Theradric Crystal Carving, the Celebrian Rod and
-- Diamond, white and quest required; mod-quest-loot-party gives every holder a copy) and the Khans' gems (party loot as
-- stock) stay as they are (L's file keeps them). The Orange end dryad has no spawn: the instance summons it where
-- Razorlash falls, normal only (instance_maraudon_rework.cpp RefreshOrangeEndDryad); Celebras the Redeemed 13716 and
-- Zaetar's Spirit 12238 are the instance's summons on both difficulties.

-- ---------------------------------------------------------------------------------------------------------------------
-- 7028 Twisted Evils: every section (already neutral, no reputation)
-- ---------------------------------------------------------------------------------------------------------------------

-- Count 15 -> 10 and minimum level 41 -> 39 (check 5: Purple's Finder floor). Willow 13656 stays its Desolace giver
-- and ender. Its stock choice of four greens stays (two restatted by quest_rewards.lock: Acumen Robes Spirit /
-- Versatility, Relentless Chain Intellect / Proc).
UPDATE `quest_template` SET `MinLevel` = 39, `RequiredItemCount1` = 10
    WHERE `ID` = 7028 AND `MinLevel` = 41 AND `RequiredItemId1` = 17684 AND `RequiredItemCount1` = 15
    AND `AllowableRaces` = 0;

-- Slot 5: Carvingbreaker Cloak (tank).
UPDATE `quest_template` SET `RewardChoiceItemID5` = 77208, `RewardChoiceItemQuantity5` = 1
    WHERE `ID` = 7028 AND `RewardChoiceItemID1` = 17775 AND `RewardChoiceItemID2` = 17776
    AND `RewardChoiceItemID3` = 17777 AND `RewardChoiceItemID4` = 17779 AND `RewardChoiceItemID5` = 0
    AND `RewardChoiceItemID6` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77208 AND `name` = 'Carvingbreaker Cloak');

-- ---------------------------------------------------------------------------------------------------------------------
-- 7029 Vyletongue Corruption: the merged neutral Orange quest
-- ---------------------------------------------------------------------------------------------------------------------

-- Neutral (AllowableRaces 690, the Horde races, -> 0; no reputation reward). It starts with the Filled Cerulean Vial
-- (17696) in place of the Coated one (17693): the orange crystal pool is outside the portal (check 3). Its objective
-- stays (8 Noxxious Scions 13696, the Filled Vial in the bags at turn-in); the vial's Heal Vylestem Vine (21885) makes
-- two Scions at the vine on each of Orange's 11 vines (the vine's stock SmartAI row 0 summons a third at the map's
-- origin, 0 0 0, kept stock by designer ruling 14 A), and Scion kills credit the group: 8 kills need 4 of the 11 vines.
-- Minimum level 41 stays (Orange's floor).
-- Vark Battlescar 11823 stays its Shadowprey giver and ender. Its stock choice of three greens stays.
UPDATE `quest_template` SET `AllowableRaces` = 0, `StartItem` = 17696
    WHERE `ID` = 7029 AND `AllowableRaces` = 690 AND `StartItem` = 17693 AND `RequiredItemId2` = 17696
    AND `RequiredNpcOrGo1` = 13696 AND `RewardFactionID1` = 0;

-- The mirrored pair (check 6): 7029 and the Alliance's 7041 (stock, Talendria) share a positive ExclusiveGroup, so a
-- player takes one of the two: Player::SatisfyQuestExclusiveGroup refuses a quest of the group while another of it is
-- in the log or rewarded. A player mid-quest keeps the one held.
UPDATE `quest_template_addon` SET `ExclusiveGroup` = 7029 WHERE `ID` IN (7029, 7041) AND `ExclusiveGroup` = 0;

-- The Vylestem Vines (check 1, the walkthrough's ruling): faction 114 -> 0, so the vine is no side's object.
UPDATE `gameobject_template_addon` SET `faction` = 0 WHERE `entry` = 178908 AND `faction` = 114;

-- ---------------------------------------------------------------------------------------------------------------------
-- 7044 Legends of Maraudon and 7046 The Scepter of Celebras (kept whole, decision 45)
-- ---------------------------------------------------------------------------------------------------------------------

-- Minimum level 41 -> 39 (check 5). 7044 stays given by Cavindra (and the three dryads, below), ended by Celebras the
-- Redeemed; 7046 stays his (given and ended), after 7044 (both inside: the prerequisite stays).
UPDATE `quest_template` SET `MinLevel` = 39 WHERE `ID` = 7044 AND `MinLevel` = 41 AND `RequiredItemId1` = 17703;
UPDATE `quest_template` SET `MinLevel` = 39 WHERE `ID` = 7046 AND `MinLevel` = 41 AND `RewardItem1` = 17191;

-- 7046: the Scepter (RewardItem1 17191) stays the reward everyone gets; the dungeon's blue choice of five: Graven Oath
-- Legguards (Strength), Uncursed Bulwark Belt (tank), Lakewarden's Jerkin (Agility), Redeemer's Silk Wraps (healer),
-- Keeper's Insight Band (caster).
UPDATE `quest_template` SET
    `RewardChoiceItemID1` = 77213, `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 77214, `RewardChoiceItemQuantity2` = 1,
    `RewardChoiceItemID3` = 77215, `RewardChoiceItemQuantity3` = 1,
    `RewardChoiceItemID4` = 77216, `RewardChoiceItemQuantity4` = 1,
    `RewardChoiceItemID5` = 77217, `RewardChoiceItemQuantity5` = 1
    WHERE `ID` = 7046 AND `RewardItem1` = 17191 AND `RewardChoiceItemID1` = 0 AND `RewardChoiceItemID2` = 0
    AND `RewardChoiceItemID3` = 0 AND `RewardChoiceItemID4` = 0 AND `RewardChoiceItemID5` = 0
    AND `RewardChoiceItemID6` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77213 AND `name` = 'Graven Oath Legguards')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77214 AND `name` = 'Uncursed Bulwark Belt')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77215 AND `name` = 'Lakewarden''s Jerkin')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77216 AND `name` = 'Redeemer''s Silk Wraps')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77217 AND `name` = 'Keeper''s Insight Band');

-- ---------------------------------------------------------------------------------------------------------------------
-- 7064 Corruption of Earth and Seed: the merged neutral Pristine lead-in to Seed of Life (decision 44)
-- ---------------------------------------------------------------------------------------------------------------------

-- Neutral (690 -> 0), its Cenarion Circle reputation (609, 7) goes (shared doc section 14 rule 4), minimum level 45 ->
-- 43 (Pristine's Finder floor). Its three stock rares (Thrash Blade, Resurgence Rod, Verdant Keeper's Aim) move to
-- Seed of Life (below); the stock half clears them. Selendra 13699 stays its giver and ender.
UPDATE `quest_template` SET `AllowableRaces` = 0, `MinLevel` = 43,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0,
    `RewardChoiceItemID2` = 0, `RewardChoiceItemQuantity2` = 0,
    `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0
    WHERE `ID` = 7064 AND `AllowableRaces` = 690 AND `MinLevel` = 45 AND `RequiredNpcOrGo1` = 12201
    AND `RewardFactionID1` = 609 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0
    AND `RewardChoiceItemID1` = 17705 AND `RewardChoiceItemID2` = 17743 AND `RewardChoiceItemID3` = 17753;

-- The Alliance's 7065 (Keeper Marandis, stock races and reputation) shares 7064's rewards (the walkthrough): its three
-- stock rares move to Seed of Life too.
UPDATE `quest_template` SET
    `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0,
    `RewardChoiceItemID2` = 0, `RewardChoiceItemQuantity2` = 0,
    `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0
    WHERE `ID` = 7065 AND `AllowableRaces` = 1101 AND `RequiredNpcOrGo1` = 12201
    AND `RewardChoiceItemID1` = 17705 AND `RewardChoiceItemID2` = 17743 AND `RewardChoiceItemID3` = 17753;

-- Both: the blue choice of four cloaks (decision 50): Earthwarden's Drape (Agility), Seedkeeper's Shawl (healer and
-- caster), Shroud of Riven Stone (tank), Cape of the Cleansed Earth (Strength).
UPDATE `quest_template` SET
    `RewardChoiceItemID1` = 77218, `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 77219, `RewardChoiceItemQuantity2` = 1,
    `RewardChoiceItemID3` = 77220, `RewardChoiceItemQuantity3` = 1,
    `RewardChoiceItemID4` = 77221, `RewardChoiceItemQuantity4` = 1
    WHERE `ID` IN (7064, 7065) AND `RequiredNpcOrGo1` = 12201 AND `RewardChoiceItemID1` = 0
    AND `RewardChoiceItemID2` = 0 AND `RewardChoiceItemID3` = 0 AND `RewardChoiceItemID4` = 0
    AND `RewardChoiceItemID5` = 0 AND `RewardChoiceItemID6` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77218 AND `name` = 'Earthwarden''s Drape')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77219 AND `name` = 'Seedkeeper''s Shawl')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77220 AND `name` = 'Shroud of Riven Stone')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77221 AND `name` = 'Cape of the Cleansed Earth');

-- The mirrored pair (check 6): 7064 and 7065 share a positive ExclusiveGroup.
UPDATE `quest_template_addon` SET `ExclusiveGroup` = 7064 WHERE `ID` IN (7064, 7065) AND `ExclusiveGroup` = 0;

-- ---------------------------------------------------------------------------------------------------------------------
-- 7066 Seed of Life: the open-world capstone (decision 44 B; shared doc section 14 rule 1)
-- ---------------------------------------------------------------------------------------------------------------------

-- XP difficulty 7 -> 9 (questxp_dbc column 9: 300% of a normal quest). Zaetar's Spirit gives it when Theradras dies,
-- Keeper Remulos ends it in Moonglade (stock); its money and Cenarion Circle reputation stay. The epic choice: the
-- three stock rares from Corruption of Earth and Seed (epic by quest_rewards.lock) in slots 1-3.
UPDATE `quest_template` SET `RewardXPDifficulty` = 9,
    `RewardChoiceItemID1` = 17705, `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 17743, `RewardChoiceItemQuantity2` = 1,
    `RewardChoiceItemID3` = 17753, `RewardChoiceItemQuantity3` = 1
    WHERE `ID` = 7066 AND `RewardXPDifficulty` = 7 AND `StartItem` = 17760 AND `RequiredItemId1` = 17760
    AND `RewardChoiceItemID1` = 0 AND `RewardChoiceItemID2` = 0 AND `RewardChoiceItemID3` = 0;

-- Slots 4-5: Moonglade Claymore (Strength), Bulwark of the Sleeping Seed (tank).
UPDATE `quest_template` SET
    `RewardChoiceItemID4` = 77222, `RewardChoiceItemQuantity4` = 1,
    `RewardChoiceItemID5` = 77223, `RewardChoiceItemQuantity5` = 1
    WHERE `ID` = 7066 AND `RewardChoiceItemID1` = 17705 AND `RewardChoiceItemID4` = 0 AND `RewardChoiceItemID5` = 0
    AND `RewardChoiceItemID6` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77222 AND `name` = 'Moonglade Claymore')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77223 AND `name` = 'Bulwark of the Sleeping Seed');

-- ---------------------------------------------------------------------------------------------------------------------
-- 7067 The Pariah's Instructions: every section, reshaped (decision 49 A, with the combine kept)
-- ---------------------------------------------------------------------------------------------------------------------

-- It starts with the Amulet of Spirits (17757, in place of the letter 17781: no trip to the Nameless Prophet;
-- ProvidedItemCount stays 1). The gems still combine into the Amulet of Union (17758), which the quest still asks for.
-- The five spirits are inside: Veng (stock 12243) and Gelk (D9H 302108) in Orange, Maraudos (stock 12242) and Kolk
-- (D9H 302109) in Purple, Magra (D9H 302110) in Pristine; D9H's three ghosts and the four dryads (the gossip at the
-- end of this file, designer ruling 12 A) hand an Amulet of Spirits to a player who has none. A player who already
-- holds one accepts as usual and keeps the one (Player::CanAddQuest takes EQUIP_ERR_CANT_CARRY_MORE_OF_THIS for a
-- source item as a success); abandoning the quest destroys it (TakeQuestSourceItem), and a dryad or ghost gives
-- another. Already neutral, no reputation, minimum 39. The Centaur Pariah 13717 stays its Desolace giver and ender.
-- Its reward, Mark of the Chosen (17774), turns blue (quest_rewards.lock).
UPDATE `quest_template` SET `StartItem` = 17757
    WHERE `ID` = 7067 AND `StartItem` = 17781 AND `RequiredItemId1` = 17758 AND `AllowableRaces` = 0;

-- ---------------------------------------------------------------------------------------------------------------------
-- 7068 Shadowshard Fragments: the merged neutral Purple quest (designer 2026-12-13)
-- ---------------------------------------------------------------------------------------------------------------------

-- Neutral (690 -> 0), its Darkspear reputation (530, 7) goes. Minimum level 39 stays. Uthel'nay 7311 stays its
-- Orgrimmar giver and ender. Its stock choice of two green necks stays.
UPDATE `quest_template` SET `AllowableRaces` = 0,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0
    WHERE `ID` = 7068 AND `AllowableRaces` = 690 AND `RequiredItemId1` = 17756 AND `RequiredItemCount1` = 10
    AND `RewardFactionID1` = 530 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0;

-- The mirrored pair (check 6): 7068 and the Alliance's 7070 (stock, Archmage Tervosh) share a positive ExclusiveGroup.
UPDATE `quest_template_addon` SET `ExclusiveGroup` = 7068 WHERE `ID` IN (7068, 7070) AND `ExclusiveGroup` = 0;

-- The fragments move to Purple's satyrs (check 3): Putridus Satyr 11790 (16 spawns), Putridus Trickster 11791 (22) and
-- Putridus Shadowstalker 11792 (7), 50%, quest only (QuestRequired 1), ungrouped (group 0, beside their stock
-- Theradric Crystal Carving row), on each one's own lootid. Their heroic bodies (310880-310882) read the normal
-- lootid (source/world/dungeons/maraudon.py: only the nine bosses get their own), so heroic satyrs drop them too.
-- 45 satyrs at 50% give about 22 fragments a run, and the fragment is a white quest drop that mod-quest-loot-party
-- frees for every holder (check 4). The Shadowshard Rumbler and Smasher outside keep their stock 80% rows.
DELETE FROM `creature_loot_template` WHERE `Entry` IN (11790, 11791, 11792) AND `Item` = 17756;
INSERT INTO `creature_loot_template` (`Entry`, `Item`, `Reference`, `Chance`, `QuestRequired`, `LootMode`, `GroupId`,
    `MinCount`, `MaxCount`, `Comment`) VALUES
(11790, 17756, 0, 50, 1, 1, 0, 1, 1, 'Putridus Satyr - Shadowshard Fragment'),
(11791, 17756, 0, 50, 1, 1, 0, 1, 1, 'Putridus Trickster - Shadowshard Fragment'),
(11792, 17756, 0, 50, 1, 1, 0, 1, 1, 'Putridus Shadowstalker - Shadowshard Fragment');

-- ---------------------------------------------------------------------------------------------------------------------
-- 90125 The Princess's Court (new; decision 46 A; the dungeon_quest block's Maraudon id, ids.yaml `maraudon`)
-- ---------------------------------------------------------------------------------------------------------------------

-- Kill Rotgrip (13596), Landslide (12203) and Tinkerer Gizlock (13601), the Pristine Waters' three bosses before
-- Theradras. The objectives name the normal entries: the heroic bodies are difficulty_entry_1 copies and
-- Creature::InitEntry keeps the normal entry on the object, so heroic kills credit too, and each boss dies through
-- Unit::Kill with the player's group as the killer (no fake death, no entry swap; Player::RewardPlayerAndGroupAtKill
-- credits the group). Quest level 50, minimum 43 (Pristine's Finder floor), XP difficulty 6, no money, neutral,
-- sharable (Flags 8), QuestSortID 2100 (Maraudon), QuestInfoID 81 (Dungeon). A green choice of four at item level 55:
-- Tombwater Slippers (healer), Gearcrusher Bracers (tank), Stonecourt Cape (Agility), Siltstone Loop (caster and
-- Strength). Upsert: quest_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `quest_template` (`ID`, `QuestType`, `QuestLevel`, `MinLevel`, `QuestSortID`, `QuestInfoID`,
    `RewardXPDifficulty`, `RewardMoney`, `Flags`, `RewardChoiceItemID1`, `RewardChoiceItemQuantity1`,
    `RewardChoiceItemID2`, `RewardChoiceItemQuantity2`, `RewardChoiceItemID3`, `RewardChoiceItemQuantity3`,
    `RewardChoiceItemID4`, `RewardChoiceItemQuantity4`, `AllowableRaces`, `LogTitle`, `LogDescription`,
    `QuestDescription`, `AreaDescription`, `QuestCompletionLog`, `RequiredNpcOrGo1`, `RequiredNpcOrGo2`,
    `RequiredNpcOrGo3`, `RequiredNpcOrGoCount1`, `RequiredNpcOrGoCount2`, `RequiredNpcOrGoCount3`, `ObjectiveText1`,
    `ObjectiveText2`, `ObjectiveText3`, `ObjectiveText4`, `VerifiedBuild`) VALUES
(90125, 2, 50, 43, 2100, 81, 6, 0, 8, 77209, 1, 77210, 1, 77211, 1, 77212, 1, 0,
    'The Princess''s Court',
    'Kill Rotgrip, Landslide and Tinkerer Gizlock in the Pristine Waters of Maraudon, then return to Merindra at the entrance of the Pristine Waters or to Zaetar''s Spirit.',
    'Princess Theradras does not hold these waters alone. Rotgrip, a great crocolisk grown fat in the shallows, guards the way in. Landslide, a giant of living stone, guards the cavern beyond. And a goblin named Tinkerer Gizlock has dug in and claimed her crystals for himself, and mined the ground to keep everyone else out.$B$BThe princess draws strength from all of them. Bring down her court, $N, and she will stand alone.',
    '',
    'Return to Merindra at the entrance of the Pristine Waters, or to Zaetar''s Spirit once Princess Theradras has fallen.',
    13596, 12203, 13601, 1, 1, 1, '', '', '', '', 0)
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
    `RequiredNpcOrGo3` = VALUES(`RequiredNpcOrGo3`), `RequiredNpcOrGoCount1` = VALUES(`RequiredNpcOrGoCount1`),
    `RequiredNpcOrGoCount2` = VALUES(`RequiredNpcOrGoCount2`),
    `RequiredNpcOrGoCount3` = VALUES(`RequiredNpcOrGoCount3`);

-- The reward items of 90125 exist (the fail-closed name guard): without them the new quest's choice is cleared, never
-- left pointing at another item.
UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0, `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0,
    `RewardChoiceItemID4` = 0, `RewardChoiceItemQuantity4` = 0
    WHERE `ID` = 90125 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77209 AND `name` = 'Tombwater Slippers')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77210 AND `name` = 'Gearcrusher Bracers')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77211 AND `name` = 'Stonecourt Cape')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77212 AND `name` = 'Siltstone Loop'));

DELETE FROM `quest_template_addon` WHERE `ID` = 90125;
INSERT INTO `quest_template_addon` (`ID`, `SpecialFlags`) VALUES
(90125, 0);

DELETE FROM `quest_request_items` WHERE `ID` = 90125;
INSERT INTO `quest_request_items`
    (`ID`, `EmoteOnComplete`, `EmoteOnIncomplete`, `CompletionText`, `VerifiedBuild`) VALUES
(90125, 1, 1, 'Does the princess still keep her court, $N?', 0);

DELETE FROM `quest_offer_reward` WHERE `ID` = 90125;
INSERT INTO `quest_offer_reward` (`ID`, `Emote1`, `RewardText`, `VerifiedBuild`) VALUES
(90125, 2, 'Rotgrip, Landslide and the goblin, all fallen. Theradras will feel that.$B$BTake one of these, $N, and finish what you started.', 0);

-- ---------------------------------------------------------------------------------------------------------------------
-- Text (HANDOFF section 7 #29 A: Q drafts, the user approves the whole batch before the deploy;
-- .agents/plans/maraudon-build/maraudon-build.QUEST-TEXT.md). Neutral, and naming the inside enders only (no directions
-- to one faction's city: shared doc section 14, Neutral text); the stock enders keep their rows. The quest text is
-- one row for every giver, so it reads from the stock giver too. Every UPDATE is guarded on the stock text. Stock text
-- that still fits stays. Locale rows (the `_locale` tables) are not touched.
-- ---------------------------------------------------------------------------------------------------------------------

-- 7028 Twisted Evils
UPDATE `quest_template` SET `LogDescription` = 'Collect 10 Theradric Crystal Carvings in Maraudon and bring them to Cavindra''s kin in Maraudon, to Celebras the Redeemed or to Zaetar''s Spirit.',
    `QuestDescription` = 'The crystal caverns of Terramok lie deep within Maraudon. It is an ancient place with much history, and relics of the old gods lie hidden behind its giant doors.$B$BIf you are willing to brave the twisted evils found in Maraudon, I can make it worth your time, $c. Collect the theradric crystal carvings you find and bring them to me. They are safer out of Maraudon than in it.',
    `QuestCompletionLog` = 'Return to Cavindra''s kin in Maraudon, to Celebras the Redeemed or to Zaetar''s Spirit.'
    WHERE `ID` = 7028 AND `LogDescription` = 'Collect 15 Theradric Crystal Carvings for Willow in Desolace.' AND `QuestDescription` LIKE 'The crystal caverns of Terramok lie to the west, deep within Maraudon...%' AND `QuestCompletionLog` = 'Return to Willow in Desolace.';
UPDATE `quest_request_items` SET `CompletionText` = 'Have you gathered the carvings, $N?'
    WHERE `ID` = 7028 AND `CompletionText` = 'Don''t ask questions!$B$BYou have my request.';
UPDATE `quest_offer_reward` SET `RewardText` = 'You found them. These carvings hold more than they show, $N, and they are safer out of Maraudon than in it.$B$BTake this for your trouble.'
    WHERE `ID` = 7028 AND `RewardText` LIKE 'Ha ha ha! I knew you''d be back.%So easy to convince.%';

-- 7029 Vyletongue Corruption (progress and turn-in text unchanged: neutral already)
UPDATE `quest_template` SET `LogDescription` = 'Use the Filled Cerulean Vial on the Vylestem Vines in the orange caverns of Maraudon to force the corrupted Noxxious Scions to emerge.$B$BHeal 8 plants by killing these Noxxious Scions, then return to Aurindra in the orange caverns of Maraudon.',
    `QuestDescription` = 'A satyr known as Vyletongue has corrupted the caverns of Maraudon, stunting the growth of many of the plants inside.$B$BTake this vial, $N. It is already filled from the orange crystal pool, and the coating inside the vial counters the toxins, turning the water into a healing agent.$B$BFind the Vylestem vines inside the orange caverns, and use the purified liquid on them. The corruption will be purged from the plant, but do know that Vyletongue will still control it. He may use it against you...',
    `QuestCompletionLog` = 'Return to Aurindra in the orange caverns of Maraudon.'
    WHERE `ID` = 7029 AND `LogDescription` LIKE 'Fill the Coated Cerulean Vial at the orange crystal pool in Maraudon.%Vark Battlescar in Shadowprey Village.' AND `QuestDescription` LIKE 'A satyr known as Vyletongue has corrupted the caverns of Maraudon%Fill it at the orange crystal pool found inside the caverns;%' AND `QuestCompletionLog` = 'Return to Vark Battlescar at Gelkis Village in Desolace.';

-- 7044 Legends of Maraudon and 7046 The Scepter of Celebras: the stock completion line sent players to Silverpine
-- Forest; the rest stays (Cavindra's and Celebras's own words).
UPDATE `quest_template` SET `QuestCompletionLog` = 'Return to Celebras the Redeemed in Maraudon, once his curse is lifted.'
    WHERE `ID` = 7044 AND `QuestCompletionLog` = 'Return to Celebras the Redeemed at Lordamere Lake in Silverpine Forest.';
UPDATE `quest_template` SET `QuestCompletionLog` = 'Return to Celebras the Redeemed in Maraudon.'
    WHERE `ID` = 7046 AND `QuestCompletionLog` = 'Return to Celebras the Redeemed at Lordamere Lake in Silverpine Forest.';

-- 7064 Corruption of Earth and Seed (progress text unchanged)
UPDATE `quest_template` SET `LogDescription` = 'Slay Princess Theradras in Maraudon, then return to Merindra at the entrance of the Pristine Waters or to Zaetar''s Spirit.',
    `QuestDescription` = 'Deep in Maraudon lives an evil creature of chaos: Princess Theradras, an elemental force of earth related to the Old Gods. Ages ago, she and Zaetar, first son of Cenarius, began a relationship. The offspring of their time together became known to the people of Kalimdor as centaur. Ever-thankful creatures, the centaur killed Zaetar, and Theradras now keeps his remains.$B$BWe need those powerful enough to slay Theradras, so that Zaetar''s remains may rest at last.',
    `QuestCompletionLog` = 'Return to Merindra at the entrance of the Pristine Waters, or to Zaetar''s Spirit once Princess Theradras has fallen.'
    WHERE `ID` = 7064 AND `LogDescription` = 'Slay Princess Theradras and return to Selendra near Shadowprey Village in Desolace.' AND `QuestDescription` LIKE 'Deep in Maraudon lives an evil creature of chaos--Princess Theradras%before returning to Stonetalon.' AND `QuestCompletionLog` = 'Return to Selendra at Sar''theris Strand in Desolace.';
UPDATE `quest_offer_reward` SET `RewardText` = 'This is most wonderful news, $N! Thank you!$B$BTheradras has fallen, and the grave in the Pristine Waters is free of her at last. You have overcome the hardest of the tasks.$B$BThese were set aside as tokens for those who aided us. You may choose one.'
    WHERE `ID` = 7064 AND `RewardText` LIKE 'This is most wonderful news, $N! Thank you!%I will speak with Marandis%';

-- 7067 The Pariah's Instructions (a new objective text, the walkthrough's check 10)
UPDATE `quest_template` SET `LogDescription` = 'Use the Amulet of Spirits on the spirits of the five Khans in Maraudon and take a gem from each Khan. Join the gems with the amulet to make the Amulet of Union, then bring it to Cavindra''s kin in Maraudon, to Celebras the Redeemed or to Zaetar''s Spirit.',
    `QuestDescription` = 'Though exiled as a heretic, my beliefs still ring true--that alone drives me onward. But for my destiny to be complete, I need the aid of an outsider... one not of any centaur tribe.$B$BThe task requires someone to enter the holy halls of Maraudon--a tomb my people protect, and only the most devout are ever allowed to enter.$B$BIf you agree to aid me, then you need only nod. Take this amulet: the spirits of the five Khans walk Maraudon, Veng and Gelk in the orange caverns, Maraudos and Kolk in the purple, and Magra in the Pristine Waters. Show it to each spirit, and its Khan will answer.',
    `QuestCompletionLog` = 'Return to Cavindra''s kin in Maraudon, to Celebras the Redeemed or to Zaetar''s Spirit.'
    WHERE `ID` = 7067 AND `LogDescription` LIKE 'Read the Pariah''s Instructions.%' AND `QuestDescription` LIKE 'Though exiled as a heretic%I will pass you a parchment with my instructions on it.%' AND `QuestCompletionLog` = 'Return to Centaur Pariah at The Twin Colossals in Feralas.';
UPDATE `quest_request_items` SET `CompletionText` = 'Have you joined the gems of the five Khans, $N?'
    WHERE `ID` = 7067 AND `CompletionText` LIKE 'What did you decide, $N? Can you help me?%';
UPDATE `quest_offer_reward` SET `RewardText` = 'The Amulet of Union! The spirits of the five Khans are joined again, and the tribes may yet be one.$B$BTake this for your efforts, $N.'
    WHERE `ID` = 7067 AND `RewardText` LIKE 'This is it, $R! This is it!%';

-- 7068 Shadowshard Fragments (the fragments come from the satyrs now: a new objective text)
UPDATE `quest_template` SET `LogDescription` = 'Collect 10 Shadowshard Fragments from the Putridus satyrs in the purple caverns of Maraudon, then return to Lavendra at the entrance of the purple caverns or to Celebras the Redeemed.',
    `QuestDescription` = 'Strong magic lies in Maraudon, the holy place of the centaur. The Putridus satyrs who infest its purple caverns hoard shadowshard, purple crystals full of arcane power, and they carry fragments of it on them.$B$BBring me ten of those fragments and I will make you something for your time. The place is dangerous, so bring some friends.',
    `QuestCompletionLog` = 'Return to Lavendra at the entrance of the purple caverns of Maraudon, or to Celebras the Redeemed.'
    WHERE `ID` = 7068 AND `LogDescription` = 'Collect 10 Shadowshard Fragments from Maraudon and return them to Uthel''nay in Orgrimmar.' AND `QuestDescription` LIKE 'Strong magics be found in the centaur holy place%' AND `QuestCompletionLog` = 'Return to Uthel''nay in Orgrimmar.';
UPDATE `quest_request_items` SET `CompletionText` = 'Have you found the crystals yet? Shadowshard is useful in all kinds of arcane magic.'
    WHERE `ID` = 7068 AND `CompletionText` LIKE 'You find the crystals yet?%';
UPDATE `quest_offer_reward` SET `RewardText` = 'Ah, these will do nicely. Here, take one of these trinkets for your trouble.'
    WHERE `ID` = 7068 AND `RewardText` LIKE 'Ah, these be perfect for me magics.%';

-- ---------------------------------------------------------------------------------------------------------------------
-- The section dryads' spawns; the starters and enders
-- ---------------------------------------------------------------------------------------------------------------------

-- Normal difficulty only (spawnMask 1: heroic is level 60 and has no dungeon quests, rule 142; the heroic call lists
-- 302112-302115 in `normal_only_creatures`, so the generated spawnMask UPDATE leaves them), guid = 10 x entry like the
-- other dungeon builds' hand spawns. Map 349, phase 1, standing still, 300 s respawn. The designer's points
-- (2026-12-13, MaraudonRework.h kDryadOrange, kDryadPurple, kDryadPristine), as given, z the floor. Measured for the
-- record (3D, SELECT 2026-12-17): Orange 15.5 yd from the Finder arrival (lfg_dungeon_template 26), no hostile within
-- 40 yd (the Spirit of Veng 36.4 yd, a Barbed Lasher 41.9 yd), the nearest patrol path 539700 (Veng's) at 35.5 yd;
-- Purple 22.9 yd from its arrival (272), a Poison Sprite 36.0 yd, the nearest path 550870 (a Corruptor) at 33.1 yd;
-- Pristine 9.7 yd from its arrival (273), a wandering Stolid Snapjaw (faction 7, not aggressive) 15.3 yd, the nearest
-- path 551180 at 82.3 yd. The Orange end dryad has no spawn (the instance's summon).
DELETE FROM `creature` WHERE `guid` IN (3021130, 3021140, 3021150) AND `id` IN (302113, 302114, 302115);
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
    `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `currentwaypoint`,
    `curhealth`, `curmana`, `MovementType`, `npcflag`, `unit_flags`, `dynamicflags`, `ScriptName`, `VerifiedBuild`,
    `CreateObject`, `Comment`) VALUES
(3021130, 302113, 349, 0, 0, 1, 1, 0, 1028.94, -445.9, -43.32, 3.754, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
    'Maraudon Q: Aurindra, the Orange Crystals quest giver'),
(3021140, 302114, 349, 0, 0, 1, 1, 0, 759.16, -594.54, -33.22, 4.461, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
    'Maraudon Q: Lavendra, the Purple Crystals quest giver'),
(3021150, 302115, 349, 0, 0, 1, 1, 0, 488.9, 24.31, -96.31, 0.176, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
    'Maraudon Q: Merindra, the Pristine Waters quest giver');

-- Starters: each section dryad gives its section's quests (the walkthrough's Dungeon quests table): Orange 7028, 7029,
-- 7044, 7067; Purple 7028, 7044, 7067, 7068; Pristine 7028, 7044, 7064, 7067, 90125. The Orange end dryad gives
-- nothing; Celebras the Redeemed keeps 7046 and Zaetar's Spirit 7066 (stock). The stock givers keep their rows.
DELETE FROM `creature_queststarter` WHERE `id` IN (302112, 302113, 302114, 302115);
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES
(302113, 7028),
(302113, 7029),
(302113, 7044),
(302113, 7067),
(302114, 7028),
(302114, 7044),
(302114, 7067),
(302114, 7068),
(302115, 7028),
(302115, 7044),
(302115, 7064),
(302115, 7067),
(302115, 90125);

-- Enders: Twisted Evils and The Pariah's Instructions at every dryad and both stock end NPCs; Vyletongue Corruption at
-- the two Orange dryads; Shadowshard Fragments at the Purple dryad and Celebras the Redeemed; Corruption of Earth and
-- Seed and The Princess's Court at the Pristine dryad and Zaetar's Spirit. The dryads are faction 35 and Celebras the
-- Redeemed and Zaetar's Spirit 35 (live), all friendly to both factions (check 1). The stock enders keep their rows
-- (Celebras the Redeemed 7044 and 7046, Willow, Vark Battlescar, Selendra, Centaur Pariah, Uthel'nay); Vark (104) and
-- Uthel'nay (126) are hostile to the Alliance, so the dryads double them.
DELETE FROM `creature_questender` WHERE `id` IN (302112, 302113, 302114, 302115);
DELETE FROM `creature_questender` WHERE `id` = 13716 AND `quest` IN (7028, 7067, 7068);
DELETE FROM `creature_questender` WHERE `id` = 12238 AND `quest` IN (7028, 7064, 7067, 90125);
INSERT INTO `creature_questender` (`id`, `quest`) VALUES
(302112, 7028),
(302112, 7029),
(302112, 7067),
(302113, 7028),
(302113, 7029),
(302113, 7067),
(302114, 7028),
(302114, 7067),
(302114, 7068),
(302115, 7028),
(302115, 7064),
(302115, 7067),
(302115, 90125),
(13716, 7028),
(13716, 7067),
(13716, 7068),
(12238, 7028),
(12238, 7064),
(12238, 7067),
(12238, 90125);

-- ---------------------------------------------------------------------------------------------------------------------
-- The dryads' replacement Amulet of Spirits (designer ruling 12 A, 2026-12-18)
-- ---------------------------------------------------------------------------------------------------------------------

-- 7067 still starts with the Amulet of Spirits (17757). A player who lost it (destroyed it, or abandoned the quest,
-- which takes the source item) asks any of the four dryads for another: their shared menu 5300070 (greeting 900194, Q's
-- first ids after D9H's 5300068-5300069 and 900192-900193; free live and in every worktree's pending SQL, SELECT
-- 2026-12-18) has one option. The amulet feeds the hard mode trigger, the same item D9H's ghosts 302108-302110 hand out
-- (theradras_hard_mode.cpp npc_mara_khan_ghost_rework, a code option). Data only here: the dryads are SmartAI (AIName
-- and npcflag gossip + quest giver are dungeon_quests.py's), so the quest lists still show under the greeting.
-- The option shows only to a player holding no Amulet of Spirits, bags or bank (condition 2 negated, bank 1: the
-- ghosts' HasItemCount(17757, 1, true)); the add itself is guarded the same way (a double click lands there), and the
-- menu closes either way. Bots: the engine has no bot condition; playerbots select a gossip option only on a master's
-- explicit `gossip hello <n>` whisper (GossipHelloAction) or in ICC's Gunship script, never on their own, and
-- mod-dungeon-clear selects none here, so no bot takes an amulet unless its human tells it to.
DELETE FROM `npc_text` WHERE `ID` = 900194;
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`, `BroadcastTextID0`, `lang0`, `Probability0`) VALUES (900194,
    'The dryad watches the caverns with quiet eyes. The spirits of the Khans still walk Maraudon, and they '
    'answer only to the Amulet of Spirits.',
    'The dryad watches the caverns with quiet eyes. The spirits of the Khans still walk Maraudon, and they '
    'answer only to the Amulet of Spirits.', 0, 0, 1);

DELETE FROM `gossip_menu` WHERE `MenuID` = 5300070;
INSERT INTO `gossip_menu` (`MenuID`, `TextID`) VALUES
(5300070, 900194);

DELETE FROM `gossip_menu_option` WHERE `MenuID` = 5300070;
INSERT INTO `gossip_menu_option` (`MenuID`, `OptionID`, `OptionIcon`, `OptionText`, `OptionBroadcastTextID`,
    `OptionType`, `OptionNpcFlag`, `ActionMenuID`, `ActionPoiID`, `BoxCoded`, `BoxMoney`, `BoxText`,
    `BoxBroadcastTextID`, `VerifiedBuild`) VALUES
(5300070, 0, 0, 'I have lost my Amulet of Spirits.', 0, 1, 1, 0, 0, 0, 0, '', 0, 0);

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 15 AND `SourceGroup` = 5300070;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceEntry` IN (302112, 302113, 302114, 302115);
INSERT INTO `conditions` (`SourceTypeOrReferenceId`, `SourceGroup`, `SourceEntry`, `SourceId`, `ElseGroup`,
    `ConditionTypeOrReference`, `ConditionTarget`, `ConditionValue1`, `ConditionValue2`, `ConditionValue3`,
    `NegativeCondition`, `ErrorType`, `ErrorTextId`, `ScriptName`, `Comment`) VALUES
(15, 5300070, 0, 0, 0, 2, 0, 17757, 1, 1, 1, 0, 0, '', 'Maraudon dryads - amulet option: no Amulet of Spirits held'),
(22, 1, 302112, 0, 0, 2, 0, 17757, 1, 1, 1, 0, 0, '', 'Aurindra (Orange end) - add amulet: none held'),
(22, 1, 302113, 0, 0, 2, 0, 17757, 1, 1, 1, 0, 0, '', 'Aurindra - add amulet: none held'),
(22, 1, 302114, 0, 0, 2, 0, 17757, 1, 1, 1, 0, 0, '', 'Lavendra - add amulet: none held'),
(22, 1, 302115, 0, 0, 2, 0, 17757, 1, 1, 1, 0, 0, '', 'Merindra - add amulet: none held');

DELETE FROM `smart_scripts` WHERE `entryorguid` IN (302112, 302113, 302114, 302115) AND `source_type` = 0;
INSERT INTO `smart_scripts` (`entryorguid`, `source_type`, `id`, `link`, `event_type`, `event_phase_mask`,
    `event_chance`, `event_flags`, `event_param1`, `event_param2`, `event_param3`, `event_param4`, `event_param5`,
    `event_param6`, `action_type`, `action_param1`, `action_param2`, `action_param3`, `action_param4`,
    `action_param5`, `action_param6`, `target_type`, `target_param1`, `target_param2`, `target_param3`,
    `target_param4`, `target_x`, `target_y`, `target_z`, `target_o`, `comment`) VALUES
(302112, 0, 0, 0, 62, 0, 100, 0, 5300070, 0, 0, 0, 0, 0, 56, 17757, 1, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0,
    'Aurindra (Orange end) - On Gossip Option 0 Selected - Add Item Amulet of Spirits'),
(302112, 0, 1, 0, 62, 0, 100, 0, 5300070, 0, 0, 0, 0, 0, 72, 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0,
    'Aurindra (Orange end) - On Gossip Option 0 Selected - Close Gossip'),
(302113, 0, 0, 0, 62, 0, 100, 0, 5300070, 0, 0, 0, 0, 0, 56, 17757, 1, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0,
    'Aurindra - On Gossip Option 0 Selected - Add Item Amulet of Spirits'),
(302113, 0, 1, 0, 62, 0, 100, 0, 5300070, 0, 0, 0, 0, 0, 72, 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0,
    'Aurindra - On Gossip Option 0 Selected - Close Gossip'),
(302114, 0, 0, 0, 62, 0, 100, 0, 5300070, 0, 0, 0, 0, 0, 56, 17757, 1, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0,
    'Lavendra - On Gossip Option 0 Selected - Add Item Amulet of Spirits'),
(302114, 0, 1, 0, 62, 0, 100, 0, 5300070, 0, 0, 0, 0, 0, 72, 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0,
    'Lavendra - On Gossip Option 0 Selected - Close Gossip'),
(302115, 0, 0, 0, 62, 0, 100, 0, 5300070, 0, 0, 0, 0, 0, 56, 17757, 1, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0,
    'Merindra - On Gossip Option 0 Selected - Add Item Amulet of Spirits'),
(302115, 0, 1, 0, 62, 0, 100, 0, 5300070, 0, 0, 0, 0, 0, 72, 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0,
    'Merindra - On Gossip Option 0 Selected - Close Gossip');
