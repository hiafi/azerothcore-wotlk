-- Uldaman build, the quests WP (Q; .agents/plans/uldaman-build/uldaman-build.HANDOFF.md 4.Q and section 7 #12, #30-#34,
-- all ruled "as recommended" 2026-11-26; spec .agents/plans/dungeon-quests/dungeon-quests.PLAN.md section 6, ruled by
-- the designer 2026-11-23, and docs/dungeons/boss-rework-systems.md section 14). The creature (301290 Prospector Durga
-- Copperdig) and its two displays are apps/dbc-tools source/npcs/uldaman/dungeon_quests.py; the eight new reward items
-- are source/items/uldaman_dungeon_quests.py, and the three stock rewards raised in quality (9626 and 9627 green ->
-- blue, 6723 blue -> epic) are lines of source/items/quest_rewards.lock (the item_template, item_dbc and Item.dbc rows,
-- the creature_template row and the item ids are the deploy's write run; this file is named so it sorts after every
-- `rev_<digits>.sql`). Everything below is hand-written: the quests' changes, the neutral text, the entrance spawn, the
-- map 70 spawns of the moved quest objects, the starter / ender rows. No new quest id (nothing in 90100-90199), no new
-- item_template row of its own. The reward items are set by id, never looked up by name (Ragefire Chasm R-Q-m1): the
-- ids are the ones the write run mints for the `ulq_*` keys of apps/dbc-tools/source/items/item_ids.lock (75256-75263
-- at the time of writing: the lock's next ids after the Uldaman gear), and
-- apps/dbc-tools/lib/test_uldaman_dungeon_quests.py pins them against the lock once the write run has minted them (the
-- deploy gate: run it between the write run and db-import, with ULQ_REQUIRE_MINTED=1). Each reward UPDATE also carries
-- a fail-closed name guard: it applies only when item_template.entry N already has the expected name, so a shifted id
-- leaves the quest unchanged instead of paying another item. The guard is a check, not a lookup: the id is still a
-- literal.
--
-- The End spot (75.69, 252.78, -52.20, o 1.09) is not here: the instance summons the same entry 301290 when Archaedas
-- dies on normal and restores it after a restart (instance_uldaman_rework.cpp NPC_EXPLORER, RefreshEndNpc), never on
-- heroic. The entrance spot below is the designer's (2026-11-24), used as given; the section 2 start spot is a second
-- static spawn (F-Q, user ruling 2026-11-27).

-- XP difficulty (RewardXPDifficulty N reads questxp_dbc Difficulty_(N+1)): the open-world quests, 1139 The Lost Tablets
-- of Will 7 -> 9 and the two endings of The Platinum Discs, 2279 (Alliance) and 2280 (Horde) 6 -> 9: 300% of a normal
-- quest. 2278 (the Discs, both factions) stays 7.
UPDATE `quest_template` SET `RewardXPDifficulty` = 9 WHERE `ID` = 1139 AND `RewardXPDifficulty` = 7;
UPDATE `quest_template` SET `RewardXPDifficulty` = 9 WHERE `ID` IN (2279, 2280) AND `RewardXPDifficulty` = 6;

-- The five dungeon quests that were faction quests become neutral (AllowableRaces 1101, the five Alliance races, -> 0):
-- 2398, 2240, 704, 1360 and 17. 709 and 2418 were any race already. The Horde copies 2342 and 2202 stay as they are.
UPDATE `quest_template` SET `AllowableRaces` = 0
    WHERE `ID` IN (2398, 2240, 704, 1360, 17) AND `AllowableRaces` = 1101;

-- A quest made neutral loses its reputation rewards (designer 2026-11-24): 2240 gave Ironforge (47) 7; 704, 1360 and 17
-- gave Ironforge 5. All five faction slots, values and overrides are cleared, guarded on the stock values. 2398 gives
-- none; 709 gives none; 2418 keeps its stock Booty Bay (21) and Bloodsail (87) rows (it was neutral already and its
-- reputation is not Ironforge's); 2342, 2202 and the open-world quests keep theirs.
UPDATE `quest_template` SET `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `RewardFactionID2` = 0, `RewardFactionValue2` = 0, `RewardFactionOverride2` = 0,
    `RewardFactionID3` = 0, `RewardFactionValue3` = 0, `RewardFactionOverride3` = 0,
    `RewardFactionID4` = 0, `RewardFactionValue4` = 0, `RewardFactionOverride4` = 0,
    `RewardFactionID5` = 0, `RewardFactionValue5` = 0, `RewardFactionOverride5` = 0
    WHERE `ID` = 2240 AND `RewardFactionID1` = 47 AND `RewardFactionValue1` = 7;
UPDATE `quest_template` SET `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `RewardFactionID2` = 0, `RewardFactionValue2` = 0, `RewardFactionOverride2` = 0,
    `RewardFactionID3` = 0, `RewardFactionValue3` = 0, `RewardFactionOverride3` = 0,
    `RewardFactionID4` = 0, `RewardFactionValue4` = 0, `RewardFactionOverride4` = 0,
    `RewardFactionID5` = 0, `RewardFactionValue5` = 0, `RewardFactionOverride5` = 0
    WHERE `ID` IN (704, 1360, 17) AND `RewardFactionID1` = 47 AND `RewardFactionValue1` = 5;

-- Minimum level inside the Finder band (walkthrough check 5; the band is 35-45, lfgdungeons 22 / 323 / 324): 17 asks
-- for 38 and would shut out 35 to 37. The others are 30-35 already.
UPDATE `quest_template` SET `MinLevel` = 35 WHERE `ID` = 17 AND `MinLevel` = 38;

-- Chains (section 7 #32 A). 704 Agmond's Fate: Murdaloc (739) stops being its prerequisite (zone context only) and no
-- longer offers it by reward: RewardNextQuest 704 -> 0, or a player who took 704 inside could never take Murdaloc
-- (`Player::SatisfyQuestNextChain`: a quest whose RewardNextQuest has been started or finished is refused). 739 and 738
-- stay as they are. 17 Uldaman Reagent Run: Badlands Reagent Run (2500) stops being its prerequisite. 2258's automatic
-- offer of 2202 is unchanged.
UPDATE `quest_template` SET `RewardNextQuest` = 0 WHERE `ID` = 739 AND `RewardNextQuest` = 704;
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 704 AND `PrevQuestID` = 739;
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 17 AND `PrevQuestID` = 2500;

-- The merged pairs (rule 5: one neutral quest, the faction copy stays for its city giver): a shared positive
-- ExclusiveGroup (`Player::SatisfyQuestExclusiveGroup`: with any other quest of the group in the log or rewarded the
-- quest cannot be taken), so a player gets one of the two, not both. 1360 with Horde's 2342, 17 with Horde's 2202; the
-- group ids are the Alliance quest ids (no other quest uses them). A player who already holds or finished 2342 or 2202
-- keeps it, and only their own copy then remains; a player mid-chain on the faction copy is not broken, the group
-- refuses only a new take. The neutral 17 also opens the Horde follow-up Badlands Reagent Run II (2203, PrevQuestID
-- 2202): `NextQuestID` 2203 on 17 adds 17 to 2203's prerequisites (any one rewarded), so a Horde player who did the
-- neutral 17 can still take 2203.
UPDATE `quest_template_addon` SET `ExclusiveGroup` = 1360 WHERE `ID` IN (1360, 2342) AND `ExclusiveGroup` = 0;
UPDATE `quest_template_addon` SET `ExclusiveGroup` = 17 WHERE `ID` IN (17, 2202) AND `ExclusiveGroup` = 0;
UPDATE `quest_template_addon` SET `NextQuestID` = 2203 WHERE `ID` = 17 AND `NextQuestID` = 0;

-- An'Alleum Power Stone (8052) drop: 55% -> 80% on the six Shadowforge kinds that carry it and stand inside Uldaman
-- (Relic Hunter 4847, Darkcaster 4848, Archaeologist 4849, Geologist 7030, Sharpshooter 7290; the Ambusher 7091 has no
-- spawn at all), so the 14 inside droppers, all in section 2, give 11.2 stones a clear against 8 needed (7.7 before;
-- Dentrium 8009 is 80% already, 11.2). Loot rows are per creature entry, but the entries split cleanly by map: the
-- Surveyor 4844, Ruffian 4845 and Digger 4846, whose rows also carry 8052, stand only in the Badlands (77 spawns, none
-- on map 70) and are left out, so "outside stays stock" (section 7 #30 A) holds with no per-map condition. Heroic
-- bodies use the normal loot id.
UPDATE `creature_loot_template` SET `Chance` = 80
    WHERE `Item` = 8052 AND `Entry` IN (4847, 4848, 4849, 7030, 7091, 7290) AND `Chance` = 55
    AND `QuestRequired` = 1;

-- Reward choices (section 7 #31 A). 2240 The Hidden Chamber: the stock choices 9626 Dwarven Charge and 9627 Explorers'
-- League Lodestar stay in slots 1 and 2 (raised to blue by quest_rewards.lock, item level 45), three new blues join
-- them, plate Strength tank shoulders, Agility leather chest and (the fifth choice, user ruling 2026-11-27) an
-- Intellect cloth cloak, which the write run mints last of the eight, after the ring (75263). 1360 Reclaimed Treasures:
-- a green choice of a tank belt and an Intellect cloth pair of boots (the stock reward is 60 silver, which stays). 17
-- Uldaman Reagent Run: a green choice of Strength plate legs and an Agility leather helm (the stock reward is 55 silver
-- and five Restorative Potions, which stay). 2279 and 2280 The Platinum Discs: one epic ring, the same item for both
-- (the stock reward is nothing). 1139's Medal of Courage (6723) is a fixed reward and stays; only its quality and stats
-- move (quest_rewards.lock). 2418, 704 and 709 keep their stock greens. Each UPDATE is guarded on the stock values and
-- on the expected names of the new items (EXISTS: a shifted id changes nothing).
UPDATE `quest_template` SET
    `RewardChoiceItemID3` = 75256,
    `RewardChoiceItemQuantity3` = 1,
    `RewardChoiceItemID4` = 75257,
    `RewardChoiceItemQuantity4` = 1,
    `RewardChoiceItemID5` = 75263,
    `RewardChoiceItemQuantity5` = 1
    WHERE `ID` = 2240 AND `RewardChoiceItemID1` = 9626 AND `RewardChoiceItemID2` = 9627 AND `RewardChoiceItemID3` = 0
    AND `RewardChoiceItemID4` = 0 AND `RewardChoiceItemID5` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75256 AND `name` = 'Khaz''mul Warden''s Pauldrons')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75257 AND `name` = 'Chamberwalker''s Jerkin')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75263 AND `name` = 'Chamberscribe''s Drape');
UPDATE `quest_template` SET
    `RewardChoiceItemID1` = 75258,
    `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 75259,
    `RewardChoiceItemQuantity2` = 1
    WHERE `ID` = 1360 AND `RewardChoiceItemID1` = 0 AND `RewardChoiceItemID2` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75258 AND `name` = 'Treasure-guard''s Girdle')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75259 AND `name` = 'Tomb Cartographer''s Slippers');
UPDATE `quest_template` SET
    `RewardChoiceItemID1` = 75260,
    `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 75261,
    `RewardChoiceItemQuantity2` = 1
    WHERE `ID` = 17 AND `RewardChoiceItemID1` = 0 AND `RewardChoiceItemID2` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75260 AND `name` = 'Reagent Runner''s Legplates')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75261 AND `name` = 'Sporewalker''s Cap');
UPDATE `quest_template` SET
    `RewardChoiceItemID1` = 75262,
    `RewardChoiceItemQuantity1` = 1
    WHERE `ID` IN (2279, 2280) AND `RewardChoiceItemID1` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75262 AND `name` = 'Platinum Disc Signet');

-- Text (section 7 #34 A). The faction-voiced and city-directing lines are rewritten neutral and light: the log and
-- completion lines name Prospector Durga Copperdig in Uldaman (and, for the two quests whose stock giver is a neutral
-- Badlands NPC, that NPC too), and the Ironforge lines of Stormpike, Krom Stoutarm and Ironband lose their kingdom. The
-- descriptions of the urn and chest quests no longer send a player to the outer cave. Everything else stays stock (the
-- stock givers still hand the quests out and in). Each UPDATE is guarded on the stock text. Locale rows (the `_locale`
-- tables) are not touched.
UPDATE `quest_template` SET `QuestDescription` = 'The dig site at Uldaman wasn''t always overrun.  The Explorers'' League used to control the area, but... that was before the troggs came.  They came so fast and in such numbers that not even dwarven might could stop them!$B$BIn fact, their attack was so sudden that I fear some of our people may be trapped behind enemy lines.$B$BMy friend Baelog led a small band of dwarves deep within the site just before the troggs showed up.  If he and his company live, then I want you to find them.'
    WHERE `ID` = 2398 AND `QuestDescription` = 'The dig site at Uldaman wasn''t always overrun.  We Ironforge dwarves used to control the area, but... that was before the troggs came.  They came so fast and in such numbers that not even dwarven might could stop them!$B$BIn fact, their attack was so sudden that I fear some of our people may be trapped behind enemy lines.$B$BMy friend Baelog led a small band of dwarves deep within the site just before the troggs showed up.  If he and his company live, then I want you to find them.';
UPDATE `quest_template` SET `LogDescription` = 'Read Baelog''s Journal, explore the hidden chamber, then report to Prospector Durga Copperdig.',
    `QuestDescription` = 'Now for the task at hand.$B$BThere is a secret chamber, the Chamber of Khaz''mul, that must be explored.  The problem is that the chamber''s behind a huge, locked door!  It''s a lucky thing I know how to open it.$B$BI''ve described everything in my journal, here on the table.  My band and I are stuck here for now... so you, $N, must find the chamber of Khaz''mul for us!$B$BRead my journal, explore the chamber, then report to Prospector Durga Copperdig of the Explorers'' League.',
    `QuestCompletionLog` = 'Return to Prospector Durga Copperdig in Uldaman.'
    WHERE `ID` = 2240 AND `LogDescription` = 'Read Baelog''s Journal, explore the hidden chamber, then report to Prospector Stormpike.'
    AND `QuestDescription` = 'Now for the task at hand.$B$BThere is a secret chamber, the Chamber of Khaz''mul, that must be explored.  The problem is that the chamber''s behind a huge, locked door!  It''s a lucky thing I know how to open it.$B$BI''ve described everything in my journal, here on the table.  My band and I are stuck here for now... so you, $N, must find the chamber of Khaz''mul for us!$B$BRead my journal, explore the chamber, then report to Prospector Stormpike at the Explorers'' League in Ironforge.'
    AND `QuestCompletionLog` = 'Return to Prospector Stormpike in Dun Morogh.';
UPDATE `quest_offer_reward` SET `RewardText` = 'You have seen the Chamber of Khaz''mul?  Amazing!  Baelog was sure it existed, but I must admit that I had my doubts.$B$BThank you, $N.  With luck your finding will incite the League to renew its efforts to retake Uldaman.  And if it is ever again under our control, then the secrets of the Chamber of Khaz''mul will be ours!'
    WHERE `ID` = 2240 AND `RewardText` = 'You have seen the Chamber of Khaz''mul?  Amazing!  Baelog was sure it existed, but I must admit that I had my doubts.$B$BThank you, $N.  With luck your finding will incite our leaders to renew their efforts to retake Uldaman.  And if it is ever again under Ironforge control, then the secrets of the Chamber of Khaz''mul will be ours!';
UPDATE `quest_template` SET `LogDescription` = 'Bring 8 Dentrium Power Stones and 8 An''Alleum Power Stones to Prospector Durga Copperdig in Uldaman or to Rigglefuzz in the Badlands.',
    `QuestCompletionLog` = 'Return to Prospector Durga Copperdig in Uldaman or to Rigglefuzz at the Valley of Fangs in Badlands.'
    WHERE `ID` = 2418 AND `LogDescription` = 'Bring 8 Dentrium Power Stones and 8 An''Alleum Power Stones to Rigglefuzz in the Badlands.'
    AND `QuestCompletionLog` = 'Return to Rigglefuzz at the Valley of Fangs in Badlands.';
UPDATE `quest_template` SET `LogDescription` = 'Bring 4 Carved Stone Urns to Prospector Durga Copperdig in Uldaman.',
    `QuestCompletionLog` = 'Return to Prospector Durga Copperdig in Uldaman.',
    `QuestDescription` = 'The last report I received from Agmond is troubling, more so now that he''s dead!  He mentioned that his diggers uncovered "ancient urns" at the Uldaman dig site.  I fear that the urns he found at that site incited the troggs, just as did the idols I found here.$B$BI need you to get those urns for our studies.  Gather the urns inside Uldaman, then return to me.'
    WHERE `ID` = 704 AND `LogDescription` = 'Bring 4 Carved Stone Urns to Prospector Ironband in Loch Modan.'
    AND `QuestCompletionLog` = 'Return to Prospector Ironband at Ironband''s Excavation Site in Loch Modan.'
    AND `QuestDescription` = 'The last report I received from Agmond is troubling, more so now that he''s dead!  He mentioned that his diggers uncovered "ancient urns" at the dig site outside Uldaman.  I fear that the urns he found at that site incited the troggs, just as did the idols I found here.$B$BI need you to get those urns for our studies.  Go to the Uldaman site, gather the urns, then return to me.';
UPDATE `quest_offer_reward` SET `RewardText` = 'Well done! With luck and diligence, we will find whatever link exists between the troggs and these ancient artifacts.$B$BYou have done a great deed for the Explorers'' League, $N. Your efforts will not be forgotten. And neither will Agmond.'
    WHERE `ID` = 704 AND `RewardText` = 'Well done! With luck and diligence, we will find whatever link exists between the troggs and these ancient artifacts.$B$BYou have done a great deed for the Prospectors, $N. Your efforts will not be forgotten. And neither will Agmond.';
UPDATE `quest_template` SET `LogDescription` = 'Bring the Tablet of Ryun''eh to Prospector Durga Copperdig in Uldaman or to Theldurin the Lost.',
    `QuestCompletionLog` = 'Return to Prospector Durga Copperdig in Uldaman or to Theldurin the Lost at Agmond''s End in Badlands.'
    WHERE `ID` = 709 AND `LogDescription` = 'Bring the Tablet of Ryun''eh to Theldurin the Lost.'
    AND `QuestCompletionLog` = 'Return to Theldurin the Lost at Agmond''s End in Badlands.';
UPDATE `quest_template` SET `LogDescription` = 'Get Krom Stoutarm''s treasured possession from his chest in a side passage near Uldaman''s entrance, and bring it to Prospector Durga Copperdig.',
    `QuestCompletionLog` = 'Return to Prospector Durga Copperdig in Uldaman.',
    `QuestDescription` = 'I had myself a fine job as a digger at the Uldaman excavation site in the Badlands... that is until those blasted troggs showed up.  I escaped with my hide barely intact, and nothing else.  In the chaos, I left my most treasured possession.  It''s safe from the troggs in my chest, sure, but it''s right in the thick of ''em.$B$BI''d be in your debt, both in honor and coin, if you could fetch it for me!  A chest with my name on it is in a side passage near the entrance.  That''s the one you need to get in.'
    WHERE `ID` = 1360 AND `LogDescription` = 'Get Krom Stoutarm''s treasured possession from his chest in the North Common Hall of Uldaman, and bring it to him in Ironforge.'
    AND `QuestCompletionLog` = 'Return to Krom Stoutarm in Dun Morogh.'
    AND `QuestDescription` = 'I had myself a fine job as a digger at the Uldaman excavation site in the Badlands... that is until those blasted troggs showed up.  I escaped with my hide barely intact, and nothing else.  In the chaos, I left my most treasured possession.  It''s safe from the troggs in my chest, sure, but it''s right in the thick of ''em.$B$BI''d be in your debt, both in honor and coin, if you could fetch it for me!  A chest with my name on it is at the end of the North Common Hall.  That''s the one you need to get in.';
UPDATE `quest_offer_reward` SET `RewardText` = 'Ah, that''s the one - thank you kindly.$B$BSome dwarves may treasure the luster of metal, and some may treasure the glint of gems... but a Stoutarm without a treasured stein in hand is hardly a Stoutarm at all!'
    WHERE `ID` = 1360 AND `RewardText` = 'Ah, I feel complete again - thank you kindly.$B$BSome dwarves may treasure the luster of metal, and some may treasure the glint of gems... but a Stoutarm without a treasured stein in hand is hardly a Stoutarm at all!';
-- Uldaman Reagent Run (17) and its Horde copy (2202): the caps needed drop by 30 percent, 12 -> 8 (user ruling
-- 2026-11-27: the 12 section 1 clusters of the 18 inside then cover a Finder run that starts at the front door, and any
-- five-player party loots its own caps from the same clusters). The count is the RequiredItemCount1 of 8047 and every
-- text that states it: the log line and the description's "a dozen" (the request-items and reward texts name no
-- number). Locale rows are not touched. 2202 keeps its Kargath giver and its other lines.
UPDATE `quest_template` SET `LogDescription` = 'Bring 8 Magenta Fungus Caps to Prospector Durga Copperdig in Uldaman.',
    `QuestCompletionLog` = 'Return to Prospector Durga Copperdig in Uldaman.',
    `QuestDescription` = 'I''ve heard about a newly discovered plant called the magenta fungus caps.  They grow in clusters at the Uldaman dig site and can be found in the early tunnels and deep within the less-explored areas.  I want to study their potential use in alchemy, and that''s where you come in.$B$BFind the magenta cap clusters and bring me eight caps.  Be warned, the clusters may spew out poison spores if jostled.$B$BDo this for me, and I''ll whip up a batch of one of my famous restorative elixirs for you!',
    `RequiredItemCount1` = 8
    WHERE `ID` = 17 AND `LogDescription` = 'Bring 12 Magenta Fungus Caps to Ghak Healtouch in Thelsamar.'
    AND `QuestCompletionLog` = 'Return to Ghak Healtouch at Thelsamar in Loch Modan.'
    AND `QuestDescription` = 'I''ve heard about a newly discovered plant called the magenta fungus caps.  They grow in clusters at the Uldaman dig site and can be found in the early tunnels and deep within the less-explored areas.  I want to study their potential use in alchemy, and that''s where you come in.$B$BFind the magenta cap clusters and bring me a dozen caps.  Be warned, the clusters may spew out poison spores if jostled.$B$BDo this for me, and I''ll whip up a batch of one of my famous restorative elixirs for you!'
    AND `RequiredItemId1` = 8047 AND `RequiredItemCount1` = 12;
UPDATE `quest_template` SET `LogDescription` = 'Bring 8 Magenta Fungus Caps to Jarkal Mossmeld in Kargath.',
    `QuestDescription` = 'I''ve heard about a newly discovered plant called the magenta fungus caps.  They grow in clusters at the Uldaman dig site and can be found in the early tunnels and deep within the less-explored areas.  I want to study their potential use in alchemy, and that''s where you come in.$B$BFind the magenta cap clusters and bring me eight caps.  Be warned, the clusters may spew out poison spores if jostled.$B$BDo this for me, and I''ll whip up a batch of one of my famous restorative elixirs for you!',
    `RequiredItemCount1` = 8
    WHERE `ID` = 2202 AND `LogDescription` = 'Bring 12 Magenta Fungus Caps to Jarkal Mossmeld in Kargath.'
    AND `QuestDescription` = 'I''ve heard about a newly discovered plant called the magenta fungus caps.  They grow in clusters at the Uldaman dig site and can be found in the early tunnels and deep within the less-explored areas.  I want to study their potential use in alchemy, and that''s where you come in.$B$BFind the magenta cap clusters and bring me a dozen caps.  Be warned, the clusters may spew out poison spores if jostled.$B$BDo this for me, and I''ll whip up a batch of one of my famous restorative elixirs for you!'
    AND `RequiredItemId1` = 8047 AND `RequiredItemCount1` = 12;

-- Prospector Durga Copperdig, the Explorers' League quest giver (301290): the entrance spawn and the section 2 start
-- spawn (normal difficulty only, `spawnMask` 1: heroic is level 60 and has no dungeon quests; `normal_only_creatures`
-- of source/world/dungeons/uldaman.py keeps the heroic mask off him), guid = 10 x entry (+ 1 for the second). Map 70,
-- phase 1, standing still, 300 s respawn.
--   3012900 the entrance: -235.77, 52.09, -46.04, o 0.24. The designer's in-game spot (2026-11-24; z is the floor as
--     given), not moved by the measurements below, which are for the record only. Dungeon Finder arrival point
--     (section 1, areatrigger 286, lfg_dungeon_template 22): (-226.80, 49.09, -46.03, o 1.39), 9.5 yd from the spot
--     (3D).
--     Nearest hostile spawn: Stonevault Ambusher 27535 at 26.9 yd (detection range 18; a standing guard now: S0's rev
--     stops its patrol 275350, which passed 26.9 yd from the spot), then Rockchewer 33530 at 39.0 yd and Oracle 33526
--     at
--     39.5 yd; nearest remaining patrol path 301100 at 105.3 yd; no game object within 43 yd (Dwarven Campfire 33224).
--     NM: mesh z -45.93, clearance 1.0 yd, a wall 1.4 yd to the south-west (the model may clip it: nudge 1 to 2 yd
--     north-east after the playtest, not before).
--   3012901 the section 2 start (second static spawn, user ruling 2026-11-27, 8 B; the section 2 Finder start, lfg
--     dungeon 323, lands at areatrigger 902, (-214.02, 383.61, -38.77, o 0.5) behind the Echomok Door): -211.75,
--     386.75, -38.78, o 4.09 (facing the landing). 3.9 yd from the landing, vmap floor -38.78 (mesh -38.62), clearance
--     4.0 yd (walls 4.0 to 8.0 yd on 16 bearings), inside the 474 sq yd pocket (x -221 to -190, y 375 to 408). Nearest
--     hostile the Obsidian Sentinel at 48.1 yd, then a Relic Hunter 29591 at 56.0 yd, so no pack can aggro him; nearest
--     patrol path 300810 at 74.8 yd; nearest game object a Short Wooden Seat 33239 at 4.0 yd. THE SPOT IS A PROPOSAL
--     FROM THE NAVMESH REPORT'S POCKET DATA: confirm in game (`.go xyz -214.02 383.60 -38.77 70`, look north-east: he
--     should stand in view a few steps ahead, on the floor, not in a wall; move him with `.gps` and a one-line UPDATE).
--     spawnMask 1 like the entrance one (normal only; `normal_only_creatures` is by entry). This also gives a section 2
--     group a turn-in for 2418 and 17 before Archaedas dies, and a place to take 2418 (its stones drop in section 2
--     only, with the quest).
DELETE FROM `creature` WHERE `id` = 301290 AND `guid` IN (3012900, 3012901);
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
    `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `MovementType`, `VerifiedBuild`,
    `CreateObject`, `Comment`) VALUES
(3012900, 301290, 70, 0, 0, 1, 1, 0, -235.77, 52.09, -46.04, 0.24, 300, 0, 12340, 0,
    'Prospector Durga Copperdig - Uldaman entrance quest giver'),
(3012901, 301290, 70, 0, 0, 1, 1, 0, -211.75, 386.75, -38.78, 4.09, 300, 0, 12340, 0,
    'Prospector Durga Copperdig - Uldaman Stonevault section 2 start quest giver');

-- The moved quest objects (section 7 #30 A): 8 Carved Stone Urns (2743; Agmond's Fate needs 4), Krom Stoutarm's Chest
-- (124389; Reclaimed Treasures needs 1), the Ancient Chest (126260; Solution to Doom needs 1) and 10 more Magenta Cap
-- Clusters (126049; Uldaman Reagent Run needs 8 caps (it was 12; user ruling 2026-11-27) from 18 clusters, 8 stock and
-- these 10, 12 of them in section 1; mod-quest-loot-party lets every member with the quest loot each one). Every
-- template is the stock one (faction 0 verified: a quest object a faction is hostile to never lights up) and every
-- spawn is section 1 (the front door to Ironaya), where a level 35 to 40 Finder player starts, on the floor of its spot
-- (the vmap floor, `.gps`'s z), off the route a bot clear walks (nearest route point 8 to 35 yd), 12 yd or more from
-- any hostile spawn (center to spot, 12.1 yd the closest: the pack beside an object is fought first), 15 yd or more
-- from a patrol path (300810 and 301100 are the only paths left in section 1: the two Ambusher patrols and the Steward
-- ones are stopped by S0's rev), 4 yd or more outside the Revelosh, Lost Dwarves and Ironaya arenas, 3.5 yd or more
-- from any other game object. THE SPOTS ARE PROPOSALS FROM THE NAVMESH REPORT'S FLOOR AND PATROL DATA, NOT ONE WALKED
-- IN GAME: the playtest confirms each (reachable, visible, not in a wall, the pack beside it as expected); the designer
-- moves any of them (`.gps` on the right floor and a one-line UPDATE). spawnMask 3 (normal and heroic: a level 60
-- heroic run can finish the objectives and turn them in on a normal run, rule 9; user ruling 2026-11-27, 10 B). The
-- heroic write run (dungeon_heroic spawn_mask) puts every map 70 game object spawn without the heroic bit, the eight
-- stock caps included, at spawnMask 3 as well, so these match them, respawn 300 s (urns and chests, the stock outer-
-- cave value) and 86400 s (caps, the stock inside value). guid 3014100-3014119 (the build's GO block 3014000-3014999;
-- 3014116-3014119 are the four caps F-Q added, placed by the same method with the vmap floor within 0.6 yd of the
-- mesh). Measurements, (x, y, z) then the nearest route point, the nearest hostile spawn (3D) and the nearest patrol
-- path (3D):
--   3014100 urn    -212.25   59.25 -46.02  E-east    route 17.6  host 29.7 (Rockchewer 33532)  patrol  87.0 (path
--   301100)
--   3014101 urn    -229.25   66.75 -46.04  E-north   route 13.9  host 27.8 (Rockchewer 33532)  patrol  89.6 (path
--   301100)
--   3014102 urn    -243.75   68.75 -46.02  E-west    route 11.0  host 19.0 (Ambusher 27535)  patrol  97.8 (path 301100)
--   3014103 urn    -229.25  112.75 -48.46  C-alcove  route 20.5  host 16.8 (Oracle 30108)  patrol  60.4 (path 301100)
--   3014104 urn    -208.75  138.25 -46.71  D-east    route 28.6  host 15.8 (Oracle 33533)  patrol  34.1 (path 301100)
--   3014105 urn    -207.25  199.75 -45.32  Fe        route 19.8  host 16.5 (Cave Lurker 29659)  patrol  32.2 (path
--   301100)
--   3014106 urn    -224.75  229.75 -49.82  G-keyhall route  9.0  host 15.9 (Ambusher 30029)  patrol  64.4 (path 300810)
--   3014107 urn    -227.25  281.75 -48.52  J-seal    route  8.0  host 22.7 (Oracle 29658)  patrol  39.8 (path 300810)
--   3014108 Krom   -293.25   69.75 -48.81  B-west    route 17.5  host 14.7 (Rockchewer 30111)  patrol 137.0 (path
--   301100)
--   3014109 Ancient -249.25  199.25 -45.32  Fw        route 16.5  host 17.3 (Cave Lurker 30066)  patrol  61.2 (path
--   301100)
--   3014110 cap    -229.25   71.75 -46.03  E-north   route 18.3  host 23.8 (Rockchewer 33530)  patrol  85.7 (path
--   301100)
--   3014111 cap    -230.25   91.75 -49.35  N-mid     route 20.3  host 14.1 (Rockchewer 33530)  patrol  72.4 (path
--   301100)
--   3014112 cap    -221.25  104.25 -48.30  C-alcove  route 28.5  host 12.2 (Ambusher 27536)  patrol  57.6 (path 301100)
--   3014113 cap    -245.25  141.25 -46.71  M-west    route  8.2  host 14.3 (Rockchewer 30113)  patrol  57.2 (path
--   301100)
--   3014114 cap    -199.75  266.75 -48.98  H-east    route 35.0  host 22.5 (Cave Lurker 29773)  patrol  19.8 (path
--   300810)
--   3014115 cap    -243.75  282.25 -48.63  I-west    route  8.5  host 15.2 (Oracle 29655)  patrol  56.3 (path 300810)
--   3014116 cap    -196.75   60.25 -48.80  E-start   route 32.1  host 20.4 (Rockchewer 27544)  patrol 80.4
--   (path 301100)
--   3014117 cap    -252.25  229.25 -45.79  Mid-W     route 19.0  host 12.2 (Oracle 29652)  patrol 82.1
--   (path 301100)
--   3014118 cap    -325.75   90.75 -51.14  B-passage route 32.0  host 12.1 (Oracle 30075)  patrol 152.2
--   (path 301100)
--   3014119 cap    -210.75  133.25 -46.71  D-mid     route 31.9  host 12.3 (Rockchewer 33527)  patrol 36.9
--   (path 301100)
DELETE FROM `gameobject` WHERE `id` IN (2743, 124389, 126260, 126049) AND `guid` BETWEEN 3014100 AND 3014119;
INSERT INTO `gameobject` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `position_x`,
    `position_y`, `position_z`, `orientation`, `rotation0`, `rotation1`, `rotation2`, `rotation3`, `spawntimesecs`,
    `animprogress`, `state`, `ScriptName`, `VerifiedBuild`, `Comment`) VALUES
(3014100, 2743, 70, 0, 0, 3, 1, -212.25, 59.25, -46.02, 0.376145, 0, 0, 0.186966, 0.982366, 300, 100, 1, '', 0,
    'Uldaman build quests: Carved Stone Urn (Agmond''s Fate, 704), E-east'),
(3014101, 2743, 70, 0, 0, 3, 1, -229.25, 66.75, -46.04, 1.229035, 0, 0, 0.576564, 0.817052, 300, 100, 1, '', 0,
    'Uldaman build quests: Carved Stone Urn (Agmond''s Fate, 704), E-north'),
(3014102, 2743, 70, 0, 0, 3, 1, -243.75, 68.75, -46.02, 4.064171, 0, 0, 0.895479, -0.445103, 300, 100, 1, '', 0,
    'Uldaman build quests: Carved Stone Urn (Agmond''s Fate, 704), E-west'),
(3014103, 2743, 70, 0, 0, 3, 1, -229.25, 112.75, -48.46, 3.418781, 0, 0, 0.990411, -0.138151, 300, 100, 1, '', 0,
    'Uldaman build quests: Carved Stone Urn (Agmond''s Fate, 704), C-alcove'),
(3014104, 2743, 70, 0, 0, 3, 1, -208.75, 138.25, -46.71, 0.753596, 0, 0, 0.367945, 0.929848, 300, 100, 1, '', 0,
    'Uldaman build quests: Carved Stone Urn (Agmond''s Fate, 704), D-east'),
(3014105, 2743, 70, 0, 0, 3, 1, -207.25, 199.75, -45.32, 0.212873, 0, 0, 0.106236, 0.994341, 300, 100, 1, '', 0,
    'Uldaman build quests: Carved Stone Urn (Agmond''s Fate, 704), Fe'),
(3014106, 2743, 70, 0, 0, 3, 1, -224.75, 229.75, -49.82, 2.792441, 0, 0, 0.984800, 0.173690, 300, 100, 1, '', 0,
    'Uldaman build quests: Carved Stone Urn (Agmond''s Fate, 704), G-keyhall'),
(3014107, 2743, 70, 0, 0, 3, 1, -227.25, 281.75, -48.52, 0.985276, 0, 0, 0.472952, 0.881088, 300, 100, 1, '', 0,
    'Uldaman build quests: Carved Stone Urn (Agmond''s Fate, 704), J-seal'),
(3014108, 124389, 70, 0, 0, 3, 1, -293.25, 69.75, -48.81, 0.309993, 0, 0, 0.154377, 0.988012, 300, 100, 1, '', 0,
    'Uldaman build quests: Krom Stoutarm''s Chest (Reclaimed Treasures, 1360), B-west'),
(3014109, 126260, 70, 0, 0, 3, 1, -249.25, 199.25, -45.32, 0.140450, 0, 0, 0.070167, 0.997535, 300, 100, 1, '', 0,
    'Uldaman build quests: Ancient Chest (Solution to Doom, 709), Fw'),
(3014110, 126049, 70, 0, 0, 3, 1, -229.25, 71.75, -46.03, 0.237269, 0, 0, 0.118356, 0.992971, 86400, 100, 1, '', 0,
    'Uldaman build quests: Magenta Cap Clusters (Uldaman Reagent Run, 17), E-north'),
(3014111, 126049, 70, 0, 0, 3, 1, -230.25, 91.75, -49.35, 0.863328, 0, 0, 0.418383, 0.908271, 86400, 100, 1, '', 0,
    'Uldaman build quests: Magenta Cap Clusters (Uldaman Reagent Run, 17), N-mid'),
(3014112, 126049, 70, 0, 0, 3, 1, -221.25, 104.25, -48.30, 1.914800, 0, 0, 0.817698, 0.575648, 86400, 100, 1, '', 0,
    'Uldaman build quests: Magenta Cap Clusters (Uldaman Reagent Run, 17), C-alcove'),
(3014113, 126049, 70, 0, 0, 3, 1, -245.25, 141.25, -46.71, 6.257624, 0, 0, 0.012780, -0.999918, 86400, 100, 1, '', 0,
    'Uldaman build quests: Magenta Cap Clusters (Uldaman Reagent Run, 17), M-west'),
(3014114, 126049, 70, 0, 0, 3, 1, -199.75, 266.75, -48.98, 3.729019, 0, 0, 0.957175, -0.289508, 86400, 100, 1, '', 0,
    'Uldaman build quests: Magenta Cap Clusters (Uldaman Reagent Run, 17), H-east'),
(3014115, 126049, 70, 0, 0, 3, 1, -243.75, 282.25, -48.63, 1.191771, 0, 0, 0.561242, 0.827652, 86400, 100, 1, '', 0,
    'Uldaman build quests: Magenta Cap Clusters (Uldaman Reagent Run, 17), I-west'),
(3014116, 126049, 70, 0, 0, 3, 1, -196.75, 60.25, -48.80, 2.100000, 0, 0, 0.867423, 0.497571, 86400, 100, 1, '', 0,
    'Uldaman build quests: Magenta Cap Clusters (Uldaman Reagent Run, 17), E-start'),
(3014117, 126049, 70, 0, 0, 3, 1, -252.25, 229.25, -45.79, 5.200000, 0, 0, 0.515501, -0.856889, 86400, 100, 1, '', 0,
    'Uldaman build quests: Magenta Cap Clusters (Uldaman Reagent Run, 17), Mid-W'),
(3014118, 126049, 70, 0, 0, 3, 1, -325.75, 90.75, -51.14, 1.000000, 0, 0, 0.479426, 0.877583, 86400, 100, 1, '', 0,
    'Uldaman build quests: Magenta Cap Clusters (Uldaman Reagent Run, 17), B-passage'),
(3014119, 126049, 70, 0, 0, 3, 1, -210.75, 133.25, -46.71, 3.900000, 0, 0, 0.928960, -0.370181, 86400, 100, 1, '', 0,
    'Uldaman build quests: Magenta Cap Clusters (Uldaman Reagent Run, 17), D-mid');

-- Starters and enders. One entry for both spots, so the entrance and the End NPC give and end the same seven dungeon
-- quests. The stock givers and enders (Prospector Stormpike 1356, Rigglefuzz 2817, Prospector Ironband 1344, Theldurin
-- 2785, Krom Stoutarm 6294, Ghak Healtouch 1470, Baelog 6906) keep theirs: Baelog starts 2240 and ends 2398 for both
-- factions now (WP-D2 made him faction 35 with a quest giver flag; 2398 and 2240 were Alliance quests before this
-- file). 2342 and 2202 are not Durga's: they stay Horde's stock quests for their city givers. 2240 ends at Durga only
-- (Prospector Stormpike stays for Alliance in Ironforge).
DELETE FROM `creature_queststarter` WHERE `id` = 301290 AND `quest` IN (2398, 2240, 2418, 704, 709, 1360, 17);
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES
(301290, 2398),
(301290, 2240),
(301290, 2418),
(301290, 704),
(301290, 709),
(301290, 1360),
(301290, 17);

DELETE FROM `creature_questender` WHERE `id` = 301290 AND `quest` IN (2398, 2240, 2418, 704, 709, 1360, 17);
INSERT INTO `creature_questender` (`id`, `quest`) VALUES
(301290, 2398),
(301290, 2240),
(301290, 2418),
(301290, 704),
(301290, 709),
(301290, 1360),
(301290, 17);
