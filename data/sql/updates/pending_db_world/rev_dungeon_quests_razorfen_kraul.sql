-- Razorfen Kraul build, the dungeon quests WP (Q; .agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md
-- 4.Q and section 7 #37 to #40 A; spec: the Dungeon quests walkthrough of docs/dungeons/razorfen-kraul-rework.md,
-- rulings 37 to 40, and docs/dungeons/boss-rework-systems.md section 14). The two quest goblins (301875 Kizzik
-- Bramblegrind at the entrance, 301876 Zazzi Bramblegrind summoned at the end), Willix's and Heralath's column edits
-- are apps/dbc-tools source/npcs/razorfen_kraul/dungeon_quests.py; the fourteen new reward items are
-- source/items/razorfen_kraul_x_quest_rewards.py; the epic turn and new shapes of the three stock capstone blues (4197,
-- 6742, 6725) are lines of source/items/quest_rewards.lock (the item_template, item_dbc and Item.dbc rows, the
-- creature_template rows and the item ids are the deploy's write run; this file is named so it sorts after every
-- `rev_<digits>.sql`). Everything below is hand-written: the quests' changes, the two new quests 90121 and 90122, the
-- text, the entrance goblin's spawn, the gossip rows, the starter and ender rows and Willix's stock escort removed.
-- The reward items are set by id, never looked up by name (Ragefire Chasm R-Q-m1): the ids are the ones the write run
-- mints for the `rfkq_*` keys of apps/dbc-tools/source/items/item_ids.lock (76593-76606 at the time of writing: the
-- next fourteen after the Razorfen Kraul gear's last, 76592), and
-- apps/dbc-tools/lib/test_razorfen_kraul_dungeon_quests.py pins them against the lock once the write run has minted
-- them (the deploy gate: run it between the write run and db-import, with RFKQ_REQUIRE_MINTED=1). Each reward UPDATE
-- also carries a fail-closed name guard: it applies only when item_template.entry N already has the expected name, so
-- a shifted id leaves the quest unchanged instead of paying another item. The guard is a check, not a lookup.
--
-- Every UPDATE is guarded on the stock values it replaces, so it changes nothing once applied: a text or value change
-- after the first import goes in a new file, not here.
--
-- The C++ half is modules/mod-dungeon-bosses/src/RazorfenKraul/npc_willix_defense_rework.cpp: Willix's defense (his
-- quest's credit, its failure, the waves) and the entrance goblin's Blueleaf Tubers kit option.
--
-- Not in this file, on purpose: 1101 and 1102 keep their givers, enders, races, chain and text (open-world capstones;
-- only their XP and their choice change); 1144 keeps its rewards (the three stock rings) and its `SpecialFlags` 2
-- (QUEST_SPECIAL_FLAGS_EXPLORATION_OR_EVENT: without it a quest with no objective is complete on accept, so the
-- defense's AreaExploredOrEventHappens is its only way to finish; the Q report's designer question 1).

-- ---------------------------------------------------------------------------------------------------------------------
-- The capstones: 1101 The Crone of the Kraul (Alliance, Falfindel Waywarder) and 1102 A Vengeful Fate (Horde, Auld
-- Stonespire), the open-world quests for Charlga (ruling 40)
-- ---------------------------------------------------------------------------------------------------------------------

-- XP difficulty (RewardXPDifficulty N reads questxp_dbc Difficulty_(N+1)): 7 -> 9, 300% of a normal quest, as Wailing
-- Caverns' 914.
UPDATE `quest_template` SET `RewardXPDifficulty` = 9 WHERE `ID` IN (1101, 1102) AND `RewardXPDifficulty` = 7;

-- The epic choice of five at item level 36: the stock Berylline Pads (4197), Stonefist Girdle (6742) and Marbled
-- Buckler (6725) keep slots 1 to 3 (made epic and restatted by quest_rewards.lock), and the two new epics take slots 4
-- and 5: Crone's End Handwraps (healer) and Vengeful Vambraces (Strength). Guarded on the stock slots and on the new
-- items' names.
UPDATE `quest_template` SET
    `RewardChoiceItemID4` = 76593,
    `RewardChoiceItemQuantity4` = 1,
    `RewardChoiceItemID5` = 76594,
    `RewardChoiceItemQuantity5` = 1
    WHERE `ID` IN (1101, 1102) AND `RewardChoiceItemID1` = 4197 AND `RewardChoiceItemID2` = 6742
    AND `RewardChoiceItemID3` = 6725 AND `RewardChoiceItemID4` = 0 AND `RewardChoiceItemID5` = 0
    AND `RewardChoiceItemID6` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76593 AND `name` = 'Crone''s End Handwraps')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76594 AND `name` = 'Vengeful Vambraces');

-- ---------------------------------------------------------------------------------------------------------------------
-- The dungeon quests (all neutral, minimum level 20 to 22, the walkthrough's counts)
-- ---------------------------------------------------------------------------------------------------------------------

-- 1142 Mortality Wanes becomes neutral (AllowableRaces 1101, the Alliance races, -> 0) and loses its Darnassus
-- reputation (faction 69, 7; a quest made neutral loses its reputation rewards, shared doc section 14 rule 4); minimum
-- level 25 -> 22 (inside the Finder band, check 5). It ends inside, not in Darnassus (the walkthrough): the goblins end
-- it, and Treshala Fallowbrook's ender row goes (below).
UPDATE `quest_template` SET `AllowableRaces` = 0, `MinLevel` = 22,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0
    WHERE `ID` = 1142 AND `AllowableRaces` = 1101 AND `MinLevel` = 25 AND `RewardFactionID1` = 69
    AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0;

-- 1142's choice: the stock Mourning Shawl (6751) and Lancer Boots (6752) keep slots 1 and 2; the healer's Fallowbrook
-- Sash takes slot 3.
UPDATE `quest_template` SET `RewardChoiceItemID3` = 76595, `RewardChoiceItemQuantity3` = 1
    WHERE `ID` = 1142 AND `RewardChoiceItemID1` = 6751 AND `RewardChoiceItemID2` = 6752 AND `RewardChoiceItemID3` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76595 AND `name` = 'Fallowbrook Sash');

-- 1109 Going, Going, Guano! becomes neutral (AllowableRaces 690, the Horde races, -> 0) and loses its Undercity
-- reputation (faction 68, 7). Its RewardNextQuest 1113 (Hearts of Zeal) stays: Faranell offers it when he is the ender;
-- a goblin is no starter of 1113, so it offers nothing after the turn-in (Player::GetNextQuest).
UPDATE `quest_template` SET `AllowableRaces` = 0,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0
    WHERE `ID` = 1109 AND `AllowableRaces` = 690 AND `RewardFactionID1` = 68 AND `RewardFactionValue1` = 7
    AND `RewardFactionID2` = 0;

-- 1109's green choice of three (it pays no item today): Guano-stained Grips, Batwing Cuffs, Cave Crawler Sabatons.
UPDATE `quest_template` SET
    `RewardChoiceItemID1` = 76596, `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 76597, `RewardChoiceItemQuantity2` = 1,
    `RewardChoiceItemID3` = 76598, `RewardChoiceItemQuantity3` = 1
    WHERE `ID` = 1109 AND `RewardChoiceItemID1` = 0 AND `RewardChoiceItemID2` = 0 AND `RewardChoiceItemID3` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76596 AND `name` = 'Guano-stained Grips')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76597 AND `name` = 'Batwing Cuffs')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76598 AND `name` = 'Cave Crawler Sabatons');

-- 1221 Blueleaf Tubers: 6 -> 2 tubers (the designer, walkthrough check 4: 15 dig points on a 300 s respawn give 10 for
-- five players). It is neutral already; its Ratchet reputation (470) and A Small Container of Gems (6755) stay (a
-- goblin cartel reputation, not a faction's).
UPDATE `quest_template` SET `RequiredItemCount1` = 2
    WHERE `ID` = 1221 AND `RequiredItemId1` = 5876 AND `RequiredItemCount1` = 6;

-- 90121 The Kraul's War Band (new; the dungeon_quest block's Razorfen Kraul slice, ids.yaml): kill Roogug (6168), Death
-- Speaker Jargba (4428), Aggem Thorncurse (4424) and Overlord Ramtusk (4420), one each. The objectives name the normal
-- entries: a heroic body is a difficulty_entry_1 copy and Creature::InitEntry keeps the normal entry on the object, so
-- a heroic kill credits it (Player::KilledMonsterCredit matches the object's entry); every one of the four ends in
-- BossAI::JustDied with a player killer. Quest level 27, minimum 22, XP difficulty 7, no money, neutral, sharable
-- (Flags 8), QuestSortID 1717 (Razorfen Kraul), QuestInfoID 81 (Dungeon). The green choice of three at item level 32:
-- War Band Pauldrons (tank), Kraulwatcher's Slippers (healer), Band of the Broken Kraul (anyone). Upsert: quest_template
-- rows are never deleted (codestyle-sql not_delete).
INSERT INTO `quest_template` (`ID`, `QuestType`, `QuestLevel`, `MinLevel`, `QuestSortID`, `QuestInfoID`,
    `RewardXPDifficulty`, `RewardMoney`, `Flags`, `RewardChoiceItemID1`, `RewardChoiceItemQuantity1`,
    `RewardChoiceItemID2`, `RewardChoiceItemQuantity2`, `RewardChoiceItemID3`, `RewardChoiceItemQuantity3`,
    `AllowableRaces`, `LogTitle`, `LogDescription`, `QuestDescription`, `AreaDescription`, `QuestCompletionLog`,
    `RequiredNpcOrGo1`, `RequiredNpcOrGo2`, `RequiredNpcOrGo3`, `RequiredNpcOrGo4`, `RequiredNpcOrGoCount1`,
    `RequiredNpcOrGoCount2`, `RequiredNpcOrGoCount3`, `RequiredNpcOrGoCount4`, `ObjectiveText1`, `ObjectiveText2`,
    `ObjectiveText3`, `ObjectiveText4`, `VerifiedBuild`) VALUES
(90121, 2, 27, 22, 1717, 81, 7, 0, 8, 76599, 1, 76600, 1, 76601, 1, 0,
    'The Kraul''s War Band',
    'Kill Roogug, Death Speaker Jargba, Aggem Thorncurse and Overlord Ramtusk in Razorfen Kraul.',
    'Mebok''s buyers can''t work the Kraul while the quilboar war band holds it, $N.$B$BRoogug, Death Speaker Jargba, Aggem Thorncurse and Overlord Ramtusk lead the warriors between here and Charlga''s roost. Put all four down, and the tubers, the guano and every other thing worth a copper in this pig pen is ours to haul out.$B$BThe Steamwheedle pay for results, and so do I.',
    '',
    'Return to Kizzik Bramblegrind at the entrance of Razorfen Kraul, or to Zazzi Bramblegrind near Charlga Razorflank''s roost.',
    6168, 4428, 4424, 4420, 1, 1, 1, 1, '', '', '', '', 0)
    ON DUPLICATE KEY UPDATE `QuestType` = VALUES(`QuestType`), `QuestLevel` = VALUES(`QuestLevel`),
    `MinLevel` = VALUES(`MinLevel`), `QuestSortID` = VALUES(`QuestSortID`), `QuestInfoID` = VALUES(`QuestInfoID`),
    `RewardXPDifficulty` = VALUES(`RewardXPDifficulty`), `RewardMoney` = VALUES(`RewardMoney`),
    `Flags` = VALUES(`Flags`), `RewardChoiceItemID1` = VALUES(`RewardChoiceItemID1`),
    `RewardChoiceItemQuantity1` = VALUES(`RewardChoiceItemQuantity1`),
    `RewardChoiceItemID2` = VALUES(`RewardChoiceItemID2`),
    `RewardChoiceItemQuantity2` = VALUES(`RewardChoiceItemQuantity2`),
    `RewardChoiceItemID3` = VALUES(`RewardChoiceItemID3`),
    `RewardChoiceItemQuantity3` = VALUES(`RewardChoiceItemQuantity3`),
    `AllowableRaces` = VALUES(`AllowableRaces`), `LogTitle` = VALUES(`LogTitle`),
    `LogDescription` = VALUES(`LogDescription`), `QuestDescription` = VALUES(`QuestDescription`),
    `AreaDescription` = VALUES(`AreaDescription`), `QuestCompletionLog` = VALUES(`QuestCompletionLog`),
    `RequiredNpcOrGo1` = VALUES(`RequiredNpcOrGo1`), `RequiredNpcOrGo2` = VALUES(`RequiredNpcOrGo2`),
    `RequiredNpcOrGo3` = VALUES(`RequiredNpcOrGo3`), `RequiredNpcOrGo4` = VALUES(`RequiredNpcOrGo4`),
    `RequiredNpcOrGoCount1` = VALUES(`RequiredNpcOrGoCount1`),
    `RequiredNpcOrGoCount2` = VALUES(`RequiredNpcOrGoCount2`),
    `RequiredNpcOrGoCount3` = VALUES(`RequiredNpcOrGoCount3`),
    `RequiredNpcOrGoCount4` = VALUES(`RequiredNpcOrGoCount4`);

-- 90122 Blood Gone Bad (new): kill The Tainted Blood (301898, the mini boss of the lower caves; its heroic body 310801
-- is a difficulty_entry_1 copy, so a heroic kill credits 301898 as above; its death ends in BossAI::JustDied). Quest
-- level 27, minimum 22, as 90121. The dungeon's blue choice of five at item level 32, one per role: Bloodcleansed
-- Breastplate (Strength), Clotguard Shoulderpads (Agility), Hood of the Clean Well (caster), Purified Treads (healer),
-- Cloak of the Boar God's Mercy (tank).
INSERT INTO `quest_template` (`ID`, `QuestType`, `QuestLevel`, `MinLevel`, `QuestSortID`, `QuestInfoID`,
    `RewardXPDifficulty`, `RewardMoney`, `Flags`, `RewardChoiceItemID1`, `RewardChoiceItemQuantity1`,
    `RewardChoiceItemID2`, `RewardChoiceItemQuantity2`, `RewardChoiceItemID3`, `RewardChoiceItemQuantity3`,
    `RewardChoiceItemID4`, `RewardChoiceItemQuantity4`, `RewardChoiceItemID5`, `RewardChoiceItemQuantity5`,
    `AllowableRaces`, `LogTitle`, `LogDescription`, `QuestDescription`, `AreaDescription`, `QuestCompletionLog`,
    `RequiredNpcOrGo1`, `RequiredNpcOrGoCount1`, `ObjectiveText1`, `ObjectiveText2`, `ObjectiveText3`,
    `ObjectiveText4`, `VerifiedBuild`) VALUES
(90122, 2, 27, 22, 1717, 81, 7, 0, 8, 76602, 1, 76603, 1, 76604, 1, 76605, 1, 76606, 1, 0,
    'Blood Gone Bad',
    'Kill The Tainted Blood in the lower caves of Razorfen Kraul.',
    'Something foul is pooling in the lower caves, $N. The quilboar call it a gift of Agamaggan. I call it bad for business: the boars that get near it go mad, and Mebok''s gophers won''t dig within a hundred yards of it.$B$BAnd the pool moves. The quilboar have a name for that too: The Tainted Blood.$B$BGo down there and kill it. Maybe then the caves calm down long enough for honest folk to turn a profit.',
    '',
    'Return to Kizzik Bramblegrind at the entrance of Razorfen Kraul, or to Zazzi Bramblegrind near Charlga Razorflank''s roost.',
    301898, 1, '', '', '', '', 0)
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

-- The reward items of 90121 and 90122 exist (the fail-closed name guard): without them the choice is cleared, never
-- left pointing at another item.
UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0, `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0
    WHERE `ID` = 90121 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76599 AND `name` = 'War Band Pauldrons')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76600 AND `name` = 'Kraulwatcher''s Slippers')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76601 AND `name` = 'Band of the Broken Kraul'));
UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0, `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0,
    `RewardChoiceItemID4` = 0, `RewardChoiceItemQuantity4` = 0, `RewardChoiceItemID5` = 0,
    `RewardChoiceItemQuantity5` = 0
    WHERE `ID` = 90122 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76602 AND `name` = 'Bloodcleansed Breastplate')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76603 AND `name` = 'Clotguard Shoulderpads')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76604 AND `name` = 'Hood of the Clean Well')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76605 AND `name` = 'Purified Treads')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76606 AND `name` = 'Cloak of the Boar God''s Mercy'));

DELETE FROM `quest_template_addon` WHERE `ID` IN (90121, 90122);
INSERT INTO `quest_template_addon` (`ID`, `SpecialFlags`) VALUES
(90121, 0),
(90122, 0);

DELETE FROM `quest_request_items` WHERE `ID` IN (90121, 90122);
INSERT INTO `quest_request_items` (`ID`, `EmoteOnComplete`, `EmoteOnIncomplete`, `CompletionText`, `VerifiedBuild`) VALUES
(90121, 6, 6, 'Is the war band broken yet, $N? Four of them, remember. I can count.', 0),
(90122, 6, 6, 'Is that blood thing in the lower caves dead yet, $N?', 0);

DELETE FROM `quest_offer_reward` WHERE `ID` IN (90121, 90122);
INSERT INTO `quest_offer_reward` (`ID`, `Emote1`, `RewardText`, `VerifiedBuild`) VALUES
(90121, 4, 'All four of them? Business is looking up already! Take your pick, partner. Mebok can afford it.', 0),
(90122, 2, 'Dead, and the caves already smell less like a butcher''s floor. You earned this one, $N. Pick whatever suits you.', 0);

-- ---------------------------------------------------------------------------------------------------------------------
-- Text (HANDOFF 4.Q: light neutral rewrites; the user approves the text before the import). The log and completion
-- lines name the inside goblins first, then the stock ender; 1142 ends inside now (Heralath asks for the goblins, who
-- carry the pendant home, and the turn-in texts become theirs); 1109 loses its Undercity voice; 1144 is a defense, not
-- an escort. Every UPDATE is guarded on the stock text. 1101, 1102 and the other stock texts stay. Locale rows (the
-- `_locale` tables) are not touched.
-- ---------------------------------------------------------------------------------------------------------------------

UPDATE `quest_template` SET `LogDescription` = 'Find Treshala''s Pendant in Razorfen Kraul and bring it to Kizzik Bramblegrind or Zazzi Bramblegrind, who will see it home to Treshala Fallowbrook in Darnassus.',
    `QuestDescription` = 'I have not long to live... so... so... weak.$b$b...the b-b-brave dwarf, Lonebrow, has been sent to w-w-warn Falfindel...$b$bBut before I... d-d-die...$b$b...my wife, Treshala... her pendant of bonding to me... stolen... by one of the f-f-foul aggressors...$b$bFind it p-p-please... the goblins of this place... they trade with Darnassus... give it to them... they will carry it home to Treshala...$b$b...along with w-w-word of my lonely... death.',
    `QuestCompletionLog` = 'Return to Kizzik Bramblegrind at the entrance of Razorfen Kraul, or to Zazzi Bramblegrind near Charlga Razorflank''s roost.'
    WHERE `ID` = 1142 AND `LogDescription` = 'Find and return Treshala''s Pendant to Treshala Fallowbrook in Darnassus.' AND `QuestDescription` = 'I have not long to live... so... so... weak.$b$b...the b-b-brave dwarf, Lonebrow, has been sent to w-w-warn Falfindel...$b$bBut before I... d-d-die...$b$b...my wife, Treshala... her pendant of bonding to me... stolen... by one of the f-f-foul aggressors...$b$bFind it p-p-please... and return it to Treshala in Darnassus...$b$b...along with w-w-word of my lonely... death.' AND `QuestCompletionLog` = 'Return to Treshala Fallowbrook at Cenarion Enclave in Darnassus.';
UPDATE `quest_request_items` SET `CompletionText` = 'Find anything shiny down there, $N? Heralath''s pendant, maybe?'
    WHERE `ID` = 1142 AND `CompletionText` = 'What brings you to my home, $R?';
UPDATE `quest_offer_reward` SET `RewardText` = 'That''s the pendant, all right. Poor Heralath.$B$BI''ll see it gets to Treshala in Darnassus with the next caravan, along with word of what happened down here. No charge. Some deliveries you just make.$B$BHere, take something for your trouble, $N.'
    WHERE `ID` = 1142 AND `RewardText` = 'No!$B$B''Tis not fair. Oh, cruel and intolerable world!$B$BI must now carry this burden of grief and not let Heralath''s work die with him.$B$BYou were brave to journey from such a dangerous place, $N. But please leave me now.$B$BIn solitude I shall mourn.';

UPDATE `quest_template` SET `LogDescription` = 'Bring 1 pile of Kraul Guano to Kizzik Bramblegrind or Zazzi Bramblegrind in Razorfen Kraul, or to Master Apothecary Faranell in the Undercity.',
    `QuestDescription` = 'The Royal Apothecary Society is up to some very.... interesting experiments, $n, and its Master is paying for an ingredient nobody else wants to touch.$b$bIt''s foul material; it comes from a rare species of bat found only in the muck-hole known as Razorfen Kraul. Bring the guano from the Kraul Bats, and the Society''s coin is yours, whoever you fight for.',
    `QuestCompletionLog` = 'Return to Kizzik Bramblegrind or Zazzi Bramblegrind in Razorfen Kraul, or to Master Apothecary Faranell at the Apothecarium in Undercity.'
    WHERE `ID` = 1109 AND `LogDescription` = 'Bring 1 pile of Kraul Guano to Master Apothecary Faranell in the Undercity.' AND `QuestDescription` = 'As you can see, $n, we''re up to some very.... interesting experiments at the Royal Apothecary Society.$b$bAs the Master here, it is my job to oversee the most ambitious of our alchemical attempts. So much work and so little time!$b$bYou look well traveled for a $c. Perhaps you can aid me.$b$bI''m in need of a rare substance. It''s foul material; it comes from a rare species of bats only found in the muck-hole known as Razorfen Kraul. Bring to me the guano from the Kraul Bats so we can begin our work...' AND `QuestCompletionLog` = 'Return to Master Apothecary Faranell at the Apothecarium in Undercity.';

UPDATE `quest_template` SET `LogDescription` = 'Grab a Crate with Holes.$BGrab a Snufflenose Command Stick.$BGrab and read the Snufflenose Owner''s Manual.$BMebok''s crates in Ratchet hold all three, and Kizzik Bramblegrind at the entrance of Razorfen Kraul hands out the kit too.$B$BIn Razorfen Kraul, use the Crate with Holes to summon a Snufflenose Gopher, and use the Command Stick on the gopher to make it search for Tubers.$B$BBring 2 Blueleaf Tubers, the Snufflenose Command Stick and the Crate with Holes to Kizzik Bramblegrind, or to Mebok Mizzyrix in Ratchet.',
    `QuestCompletionLog` = 'Return to Kizzik Bramblegrind at the entrance of Razorfen Kraul, or to Mebok Mizzyrix in Ratchet.'
    WHERE `ID` = 1221 AND `LogDescription` = 'Grab a Crate with Holes.$BGrab a Snufflenose Command Stick.$BGrab and read the Snufflenose Owner''s Manual.$B$BIn Razorfen Kraul, use the Crate with Holes to summon a Snufflenose Gopher, and use the Command Stick on the gopher to make it search for Tubers.$B$BBring 6 Blueleaf Tubers, the Snufflenose Command Stick and the Crate with Holes to Mebok Mizzyrix in Ratchet.' AND `QuestCompletionLog` = 'Return to Mebok Mizzyrix in The Barrens.';

UPDATE `quest_template` SET `LogDescription` = 'Keep Willix the Importer alive while the Raging Agam''ar come for him in Razorfen Kraul.',
    `QuestDescription` = 'At last, help has arrived!$b$bYou have no clue how long I''ve been held prisoner here. I can''t remember the last time I saw the outside of this place.$b$bYou see, I am an entrepreneur. Always out for a copper, as they say. I caught wind that Mebok Mizzyrix was paying well for Blueleaf Tuber from this here pig pen. I figured it would be an easy in, easy out kind of affair. As you can see, I was a bit wrong!$b$bAnd now the boars have smelled that foul blood down here. They come in through the cave mouth, mad as anything, and they come for me. If you''d be so kind as to keep them off me, I''ll make it worth your while.',
    `AreaDescription` = 'Defend Willix the Importer',
    `QuestCompletionLog` = 'Speak to Willix the Importer in Razorfen Kraul.'
    WHERE `ID` = 1144 AND `LogDescription` = 'Escort Willix the Importer to the exit of Razorfen Kraul.' AND `AreaDescription` = 'Help Willix the Importer escape from Razorfen Kraul' AND `QuestCompletionLog` = 'Speak to Willix the Importer at the exit of Razorfen Kraul.';

-- ---------------------------------------------------------------------------------------------------------------------
-- Willix the Importer: the stock escort goes (ruling 37; the defense is npc_willix_defense_rework, bound by
-- dungeon_quests.py, which also sets his AIName to '')
-- ---------------------------------------------------------------------------------------------------------------------

-- His SmartAI (rows 0-19: the escort on path 4508, faction 113, the ambush summons of 4514 and his lines), the
-- condition on its row 19 (SourceType 22 SMART_EVENT, group 19 = row id + 1: "Raging agamar must invoke event") and
-- path 4508 (47 rows of `waypoints`, read only by that escort). His creature_text (groups 0-10) stays (group 0
-- rewritten below): the defense speaks groups 0, 2 and 9. The conditions with SourceType 14/15 and group 4508 belong
-- to an unrelated gossip menu 4508 and stay.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 4508 AND `source_type` = 0;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 19 AND `SourceEntry` = 4508
    AND `SourceId` = 0 AND `ConditionTypeOrReference` = 31 AND `ConditionValue2` = 4514;
DELETE FROM `waypoints` WHERE `entry` = 4508;

-- His start line (group 0) fits the defense, not the escort (user text approval 2026-12-11). BroadcastTextId 0 so the
-- creature_text row speaks, not stock broadcast 1482.
UPDATE `creature_text` SET `Text` = 'They\'re coming! Keep those boars off me!', `BroadcastTextId` = 0
    WHERE `CreatureID` = 4508 AND `GroupID` = 0 AND `ID` = 0;

-- 1144's ender row stays Willix (stock): the hand-in is on the spot, the moment the last wave dies.

-- ---------------------------------------------------------------------------------------------------------------------
-- Gossip: the entrance goblin's greeting (his template's menu 5300064) and Willix's start menu (5300065, sent by his
-- AI only to a holder of 1144 whose earlier defense was cut short). The option texts are C++ constants
-- (WillixDefenseLogic.h).
-- ---------------------------------------------------------------------------------------------------------------------

DELETE FROM `npc_text` WHERE `ID` IN (900123, 900124);
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`, `Probability0`) VALUES
(900123, 'Kizzik Bramblegrind, field buyer for Mebok Mizzyrix of Ratchet. Steamwheedle business, $c: tubers, guano, anything worth a copper in this pig pen. You want work, I''ve got work.', 'Kizzik Bramblegrind, field buyer for Mebok Mizzyrix of Ratchet. Steamwheedle business, $c: tubers, guano, anything worth a copper in this pig pen. You want work, I''ve got work.', 1),
(900124, 'You came back! Those boars are still out there, and they''ll come through the cave mouth again the moment they smell me. Say the word and we''ll finish this.', 'You came back! Those boars are still out there, and they''ll come through the cave mouth again the moment they smell me. Say the word and we''ll finish this.', 1);

DELETE FROM `gossip_menu` WHERE `MenuID` IN (5300064, 5300065);
INSERT INTO `gossip_menu` (`MenuID`, `TextID`) VALUES
(5300064, 900123),
(5300065, 900124);

-- ---------------------------------------------------------------------------------------------------------------------
-- The entrance goblin's spawn; the starters and enders
-- ---------------------------------------------------------------------------------------------------------------------

-- Normal difficulty only (spawnMask 1: heroic is level 60 and its quest NPCs are absent, shared doc section 14 rule 7;
-- the heroic call lists 301875 in `normal_only_creatures`, so the generated spawnMask UPDATE leaves it), guid = 10 x
-- entry like the other dungeon builds' hand spawns. Map 47, phase 1, standing still, 300 s respawn. The designer's spot
-- (ruling 39), used as given; measured for the record (3D, SELECT 2026-12-11): 16.7 yd from the Finder arrival
-- (areatrigger 244: 1943, 1544.63, 82), no creature within 45 yd, the nearest patrol (path 873210, Blood of Agamaggan
-- 87321) at 148.2 yd. The end goblin (301876) has no spawn: the instance summons it at Charlga's death on normal
-- (kEndGoblinSpot).
DELETE FROM `creature` WHERE `id` = 301875 AND `guid` = 3018750;
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
    `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `MovementType`, `VerifiedBuild`,
    `CreateObject`, `Comment`) VALUES
(3018750, 301875, 47, 0, 0, 1, 1, 0, 1941.6351, 1561.2949, 82.0443, 4.8986, 300, 0, 12340, 0,
    'Kizzik Bramblegrind - Razorfen Kraul entrance quest giver');

-- Starters: the entrance goblin gives every dungeon quest but Willix's own (1142, 1109, 1221, 90121, 90122). The stock
-- givers keep theirs: Heralath (1142), Master Apothecary Faranell 2055 (1109), Mebok Mizzyrix 3446 (1221), Willix
-- (1144). The end goblin gives nothing (it stands past the last boss).
DELETE FROM `creature_queststarter` WHERE `id` IN (301875, 301876);
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES
(301875, 1142),
(301875, 1109),
(301875, 1221),
(301875, 90121),
(301875, 90122);

-- Enders: both goblins end 1142, 1109, 90121 and 90122 (faction 35 is friendly to both factions); the entrance goblin
-- ends 1221 too (its kit is the entrance's). Faranell and Mebok keep their ender rows; Treshala Fallowbrook (4521, the
-- Alliance's Darnassus) no longer ends 1142: it ends inside (the walkthrough).
DELETE FROM `creature_questender` WHERE `id` IN (301875, 301876);
INSERT INTO `creature_questender` (`id`, `quest`) VALUES
(301875, 1142),
(301875, 1109),
(301875, 1221),
(301875, 90121),
(301875, 90122),
(301876, 1142),
(301876, 1109),
(301876, 90121),
(301876, 90122);
DELETE FROM `creature_questender` WHERE `id` = 4521 AND `quest` = 1142;
