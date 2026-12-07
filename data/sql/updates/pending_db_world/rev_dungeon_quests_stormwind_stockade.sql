-- Stormwind Stockade build, the quests WP (Q; .agents/plans/stormwind-stockade-build/stormwind-stockade-build.HANDOFF.md
-- 4.Q and section 7 #32 A; spec: the Dungeon quests section of docs/dungeons/stormwind-stockade-rework.md, rewards
-- approved by ruling 44 and the cloaks by ruling 47, and docs/dungeons/boss-rework-systems.md section 14). The creature
-- (301535 Guard Sergeant Marlowe) and its display are apps/dbc-tools source/npcs/stormwind_stockade/dungeon_quests.py;
-- the eleven new reward items are source/items/stormwind_stockade_dungeon_quests.py; the six stock greens' new stats
-- (3400, 1317, 2033, 2906, 3562, 1264) and the Seal of Wrynn's epic (2933) are lines of source/items/quest_rewards.lock
-- (the item_template, item_dbc and Item.dbc rows, the creature_template row and the item ids are the deploy's write run;
-- this file is named so it sorts after every `rev_<digits>.sql`). Everything below is hand-written: the quests'
-- changes, the neutral text, the entrance spawn, the starter and ender rows. No new quest id (nothing in 90100-90199),
-- no new quest item (the heads, the hand and the Red Wool Bandana exist), no new item_template row of its own. The
-- reward items are set by id, never looked up by name (Ragefire Chasm R-Q-m1): the ids are the ones the write run mints
-- for the `stkq_*` keys of apps/dbc-tools/source/items/item_ids.lock (75581-75591 at the time of writing: the lock's next
-- ids after the Stockade gear), and apps/dbc-tools/lib/test_stormwind_stockade_dungeon_quests.py pins them against the
-- lock once the write run has minted them (the deploy gate: run it between the write run and db-import, with
-- STKQ_REQUIRE_MINTED=1). Each reward UPDATE also carries a fail-closed name guard: it applies only when
-- item_template.entry N already has the expected name, so a shifted id leaves the quest unchanged instead of paying
-- another item. The guard is a check, not a lookup: the id is still a literal.
--
-- There is no end NPC: the dungeon is short enough to walk back from Bazil (the doc), so Marlowe is one static spawn
-- and every quest turns in at him or at its stock ender.

-- XP difficulty (RewardXPDifficulty N reads questxp_dbc Difficulty_(N+1)): the two open-world quests, 391 The Stockade
-- Riots (the dungeon step of the Defias chain) and 396 An Audience with the King (its last quest), 7 -> 9: 300% of a
-- normal quest. Both stay Alliance with their stock chain, giver, ender and reputation.
UPDATE `quest_template` SET `RewardXPDifficulty` = 9 WHERE `ID` IN (391, 396) AND `RewardXPDifficulty` = 7;

-- The five dungeon quests that were Alliance quests become neutral (AllowableRaces 1101, the five Alliance races, ->
-- 0): 386 What Comes Around..., 377 Crime and Punishment, 378 The Fury Runs Deep, 387 Quell The Uprising and 388 The
-- Color of Blood. Their stock givers and enders stay (a player of the stock faction can still pick each up in town);
-- Marlowe gives and ends them for everyone, so a Horde player of the Finder hands in at the entrance.
UPDATE `quest_template` SET `AllowableRaces` = 0
    WHERE `ID` IN (386, 377, 378, 387, 388) AND `AllowableRaces` = 1101;

-- A quest made neutral loses its reputation rewards (designer 2026-11-24): 386, 377, 387 and 388 gave Stormwind (72) 7,
-- 378 Ironforge (47) 7. All five faction slots, values and overrides are cleared, guarded on the stock values (slots
-- 2-5 and every override are 0 live, SELECT 2026-12-06). 391 and 396 keep their Stormwind 7.
UPDATE `quest_template` SET `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `RewardFactionID2` = 0, `RewardFactionValue2` = 0, `RewardFactionOverride2` = 0,
    `RewardFactionID3` = 0, `RewardFactionValue3` = 0, `RewardFactionOverride3` = 0,
    `RewardFactionID4` = 0, `RewardFactionValue4` = 0, `RewardFactionOverride4` = 0,
    `RewardFactionID5` = 0, `RewardFactionValue5` = 0, `RewardFactionOverride5` = 0
    WHERE `ID` IN (386, 377, 387, 388) AND `RewardFactionID1` = 72 AND `RewardFactionValue1` = 7;
UPDATE `quest_template` SET `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `RewardFactionID2` = 0, `RewardFactionValue2` = 0, `RewardFactionOverride2` = 0,
    `RewardFactionID3` = 0, `RewardFactionValue3` = 0, `RewardFactionOverride3` = 0,
    `RewardFactionID4` = 0, `RewardFactionValue4` = 0, `RewardFactionOverride4` = 0,
    `RewardFactionID5` = 0, `RewardFactionValue5` = 0, `RewardFactionOverride5` = 0
    WHERE `ID` = 378 AND `RewardFactionID1` = 47 AND `RewardFactionValue1` = 7;

-- Minimum level inside the Finder band (walkthrough check 5): the Finder opens the Stockade at 20 and the five asked for
-- 22. The quest levels stay (25, 26, 27, 26 and 26).
UPDATE `quest_template` SET `MinLevel` = 20
    WHERE `ID` IN (386, 377, 378, 387, 388) AND `MinLevel` = 22;

-- 378 The Fury Runs Deep: The Dark Iron War (303, Wetlands) was zone context only and is no longer its prerequisite, so
-- the entrance guard can offer it. 303 stays as it is (it points at nothing: NextQuestID 0, RewardNextQuest 0), and
-- none of the five is another quest's RewardNextQuest or breadcrumb, so no stock chain is locked by taking one inside.
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 378 AND `PrevQuestID` = 303;

-- 387 Quell The Uprising: the Insurgents 8 -> 6 (10 Prisoners and 8 Convicts stay). The S0 rev removes the three
-- Insurgents that stood with Hamhock (2) and Bazil (1), so 7 of the 10 spawns remain (Bazil's summoned companion adds
-- one on a run that reaches him). The objectives name the stock entries 1706, 1711 and 1715, which do not change:
-- heroic bodies are difficulty_entry_1 copies and credit through the normal entry (Creature::InitEntry keeps it).
UPDATE `quest_template` SET `RequiredNpcOrGoCount3` = 6
    WHERE `ID` = 387 AND `RequiredNpcOrGo1` = 1706 AND `RequiredNpcOrGoCount1` = 10 AND `RequiredNpcOrGo2` = 1711
    AND `RequiredNpcOrGoCount2` = 8 AND `RequiredNpcOrGo3` = 1715 AND `RequiredNpcOrGoCount3` = 8;

-- Reward choices (HANDOFF 4.Q, the dungeon doc). The stock money stays (387 and 388 60 silver, 391 25 silver). 391 The
-- Stockade Riots, quest level 29: the choice of four blue cloaks, item level 34 (one per role). 387 Quell The Uprising:
-- the dungeon's blue choice, item level 31, a tank cloak, a healer's gloves, a caster's cuffs and the ring. 388 The
-- Color of Blood: a green choice of three, item level 31. 386, 377 and 378 keep their stock choices (3400 / 1317, 2033
-- / 2906, 3562 / 1264), whose new stats are quest_rewards.lock's; 396 keeps its fixed reward 2933 Seal of Wrynn (an
-- epic by the lock). Each UPDATE is guarded on the stock values (the free slots) and on the expected names of the new
-- items (EXISTS: a shifted id changes nothing).
UPDATE `quest_template` SET
    `RewardChoiceItemID1` = 75581,
    `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 75582,
    `RewardChoiceItemQuantity2` = 1,
    `RewardChoiceItemID3` = 75583,
    `RewardChoiceItemQuantity3` = 1,
    `RewardChoiceItemID4` = 75584,
    `RewardChoiceItemQuantity4` = 1
    WHERE `ID` = 391 AND `RewardChoiceItemID1` = 0 AND `RewardChoiceItemID2` = 0 AND `RewardChoiceItemID3` = 0 AND `RewardChoiceItemID4` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75581 AND `name` = 'Warden''s Warcloak')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75582 AND `name` = 'Warden''s Nightcloak')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75583 AND `name` = 'Warden''s Spellcloak')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75584 AND `name` = 'Warden''s Mercy');
UPDATE `quest_template` SET
    `RewardChoiceItemID1` = 75585,
    `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 75586,
    `RewardChoiceItemQuantity2` = 1,
    `RewardChoiceItemID3` = 75587,
    `RewardChoiceItemQuantity3` = 1,
    `RewardChoiceItemID4` = 75588,
    `RewardChoiceItemQuantity4` = 1
    WHERE `ID` = 387 AND `RewardChoiceItemID1` = 0 AND `RewardChoiceItemID2` = 0 AND `RewardChoiceItemID3` = 0 AND `RewardChoiceItemID4` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75585 AND `name` = 'Riot Warden''s Cloak')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75586 AND `name` = 'Thelwater''s Mending Gloves')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75587 AND `name` = 'Turnkey''s Cuffs')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75588 AND `name` = 'Quelled Rioter''s Band');
UPDATE `quest_template` SET
    `RewardChoiceItemID1` = 75589,
    `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 75590,
    `RewardChoiceItemQuantity2` = 1,
    `RewardChoiceItemID3` = 75591,
    `RewardChoiceItemQuantity3` = 1
    WHERE `ID` = 388 AND `RewardChoiceItemID1` = 0 AND `RewardChoiceItemID2` = 0 AND `RewardChoiceItemID3` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75589 AND `name` = 'Red Wool Sash')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75590 AND `name` = 'Bandana-wrapped Grips')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 75591 AND `name` = 'Raskol''s Wristguards');

-- Text (HANDOFF 4.Q: light neutral rewrites; the user approves the text before the import). The faction-voiced and
-- city-directing lines are rewritten neutral: the log and completion lines name Guard Sergeant Marlowe at the
-- Stockade entrance beside the stock giver, the Dwarf, Duskwood and Redridge voices of Garmason, Millstipe and Berton
-- lose their kingdom, and the quest 388 text loses the grandmother's first person (Marlowe says it). 391 and 396 stay
-- stock. Everything else stays stock (the stock givers still hand the quests out and in). Each UPDATE is guarded on the
-- stock text. Locale rows (the `_locale` tables) are not touched.

UPDATE `quest_template` SET `LogDescription` = 'Bring the head of Targorr the Dread to Guard Sergeant Marlowe at the Stormwind Stockade, or to Guard Berton in Lakeshire.',
    `QuestDescription` = 'Targorr the Dread served under Gath''Ilzogg as supreme Executioner.  His methods were ruthless, even in a war that knew little mercy.  Men and women who fought bravely to defend their homes were tortured on his whim.  Now he is being held in the Stormwind Stockade, sentenced to die.  Yet something is amiss.  One of the bureaucratic nobles put a hold on his execution.  I am sure foul play is in the works.$b$bPut an end to Targorr the Dread, $N.  Travel to The Stockade and behead him before trickery is upon us.',
    `QuestCompletionLog` = 'Return to Guard Sergeant Marlowe at the entrance of the Stormwind Stockade, or to Guard Berton at Lakeshire in Redridge Mountains.'
    WHERE `ID` = 386 AND `LogDescription` = 'Bring the head of Targorr the Dread to Guard Berton in Lakeshire.' AND `QuestDescription` = 'Targorr the Dread served under Gath''Ilzogg as supreme Executioner.  His methods were ruthless, even by filthy orc standards.  Men who fought bravely to defend the Kingdom were tortured on his whim.  Now he is being held in the Stormwind Stockade, sentenced to die.  Yet something is amiss.  One of the bureaucratic nobles put a hold on his execution.  I am sure foul play is in the works.$b$bPut an end to Targorr the Dread, $N.  Travel to The Stockade and behead him before trickery is upon us.' AND `QuestCompletionLog` = 'Return to Guard Berton at Lakeshire in Redridge Mountains.';
UPDATE `quest_request_items` SET `CompletionText` = 'Have you been to The Stockade yet? I fear whatever trickery that has kept Targorr the Dread alive for this long will eventually bring about his freedom. He was sentenced to die, $N, not act as some political pawn on a noble''s whim.'
    WHERE `ID` = 386 AND `CompletionText` = 'Have you been to Stormwind yet, to The Stockade? I fear whatever trickery that has kept Targorr the Dread alive for this long will eventually bring about his freedom. He was sentenced to die, $N, not act as some political pawn on a noble''s whim.';
UPDATE `quest_template` SET `LogDescription` = 'Bring the hand of Dextren Ward to Guard Sergeant Marlowe at the Stormwind Stockade, or to Councilman Millstipe in Darkshire.',
    `QuestDescription` = 'Dextren Ward was caught selling bodies from the Duskwood cemetery to Morbent Fel, a crime punishable by death.  Lord Ebonlocke''s sentence was to behead the villain, yet the House of Nobles chose to hold Ward in the Stormwind Stockade instead.  As if the neglect for the residents of Duskwood was not bad enough, now the villain goes unpunished.$b$bAssassinate Ward in The Stormwind Stockade - bring me his hand - and I shall reward you.',
    `QuestCompletionLog` = 'Return to Guard Sergeant Marlowe at the entrance of the Stormwind Stockade, or to Councilman Millstipe at Darkshire in Duskwood.'
    WHERE `ID` = 377 AND `LogDescription` = 'Councilman Millstipe of Darkshire wants you to bring him the hand of Dextren Ward.' AND `QuestDescription` = 'As if the neglect for the residents of Duskwood was not bad enough, now the House of Nobles spits in the eye of the Darkshire Council with their decision to imprison Dextren Ward in Stormwind rather than behead the villain as per Lord Ebonlocke''s sentence.$b$bWard was caught selling bodies from the cemetery to Morbent Fel, a crime punishable by death.  Yet Stormwind claims Ward as their prisoner.$b$bAssassinate Ward in The Stormwind Stockade - bring me his hand - and I shall reward you.' AND `QuestCompletionLog` = 'Return to Councilman Millstipe at Darkshire in Duskwood.';
UPDATE `quest_request_items` SET `CompletionText` = 'So long as a molester of the dead like Dextren Ward is permitted to live, justice stands betrayed. Return to me once Lord Ebonlocke''s sentence of death is carried out on that defiler, Ward. We shall give the families of the dead the closure they deserve and better yet, we will send a clear message to the House of Nobles.'
    WHERE `ID` = 377 AND `CompletionText` = 'So long as a molester of the dead like Dextren Ward is permitted to live, justice stands betrayed. Return to me once Lord Ebonlocke''s sentence of death is carried out on that defiler, Ward. We shall give the families of the dead the closure they deserve and better yet, we will send a clear message to the House of Nobles in Stormwind.';
UPDATE `quest_offer_reward` SET `RewardText` = 'So Dextren Ward finally paid for his crimes against humanity? Good riddance to the scum I say. And cheers to you, my friend! Not only have you given the families of the dead the peace of mind they deserve, you sent a poignant message to those corrupt bureaucrats in the House of Nobles. The people of Duskwood will not forget it.'
    WHERE `ID` = 377 AND `RewardText` = 'So Dextren Ward finally paid for his crimes against humanity? Good riddance to the scum I say. And cheers to you, my friend! Not only have you given the families of the dead the peace of mind they deserve, you sent a poignant message to those corrupt bureaucrats in the House of Nobles. Stormwind must rise to the needs of the people of Duskwood or we will break free from their tyranny.';
UPDATE `quest_template` SET `LogDescription` = 'Bring the head of Kam Deepfury to Guard Sergeant Marlowe at the Stormwind Stockade, or to Motley Garmason at Dun Modr.',
    `QuestDescription` = 'Kam Deepfury is a Dark Iron conspirator, $c.  Roggo has gathered intelligence that proves he planned the attack on the Thandol Span.  It was by Deepfury''s planning that Longbraid lost his kin.$b$bDeepfury is being held for political reasons in the Stormwind Stockade.  I want him dead, $N.  For Longbraid!  Bring me his head!',
    `QuestCompletionLog` = 'Return to Guard Sergeant Marlowe at the entrance of the Stormwind Stockade, or to Motley Garmason at Dun Modr in the Wetlands.'
    WHERE `ID` = 378 AND `LogDescription` = 'Motley Garmason wants Kam Deepfury''s head brought to him at Dun Modr.' AND `QuestDescription` = 'You have proven your loyalty to King Magni, $c.  And your hatred for the Dark Iron scum is as great as my own.$b$bThere is a task I wish to complete myself but I am bound by honor to stay with Longbraid.  But Roggo has gathered intelligence that proves Kam Deepfury was a conspirator in the attack on the Thandol Span.  It was by Deepfury''s planning that Longbraid lost his kin.$b$bDeepfury is being held for political reasons in the Stormwind Stockade.  I want him dead, $N.  For Longbraid!  Bring me his head!' AND `QuestCompletionLog` = 'Return to Motley Garmason at Dun Modir in Wetlands.';
UPDATE `quest_request_items` SET `CompletionText` = 'I won''t let bureaucracy interfere with justice, $N. Kam Deepfury is a proven conspirator in the Thandol Span attack. Good people lost their lives because of Deepfury''s deceit. The nobles might be content to let Deepfury rot in The Stockade but I will not sleep soundly at night until Deepfury is slain.'
    WHERE `ID` = 378 AND `CompletionText` = 'I won''t let foolish Human bureaucracy interfere with Dwarven matters, $N. Kam Deepfury is a proven conspirator in the Thandol Span attack. King Magni''s good people lost their lives because of Deepfury''s deceit. The Humans might be content to let Deepfury rot in The Stockade but I will not sleep soundly at night until Deepfury is slain.';
UPDATE `quest_offer_reward` SET `RewardText` = 'So Kam Deepfury finally got to feel what it is like to be on the receiving end of Death? Good. It serves him right. You have done well, $c. The victims of the Thandol Span attack were but mere victims in a world torn with war and unrest. Their families will have the peace of knowing Deepfury got the punishment he deserved. Longbraid''s brother''s death has been avenged.'
    WHERE `ID` = 378 AND `RewardText` = 'So Kam Deepfury finally got to feel what it is like to be on the receiving end of Death? Good. Serves the cowardly Dark Iron scum right. You have done well, $c. The victims of the Thandol Span attack were but mere victims in a world torn with war and unrest. Their families will have the peace of knowing Deepfury got the punishment he deserved. Longbraid''s brother''s death has been avenged.';
UPDATE `quest_template` SET `LogDescription` = 'Kill 10 Defias Prisoners, 8 Defias Convicts and 6 Defias Insurgents in The Stockade, then report to Guard Sergeant Marlowe at the entrance, or to Warden Thelwater in Stormwind City.',
    `QuestCompletionLog` = 'Return to Guard Sergeant Marlowe at the entrance of the Stormwind Stockade, or to Warden Thelwater in Stormwind City.'
    WHERE `ID` = 387 AND `LogDescription` = 'Warden Thelwater of Stormwind wants you to kill 10 Defias Prisoners, 8 Defias Convicts, and 8 Defias Insurgents in The Stockade.' AND `QuestCompletionLog` = 'Return to Warden Thelwater in Stormwind City.';
UPDATE `quest_template` SET `LogDescription` = 'Collect 10 Red Wool Bandanas from the Defias in The Stockade and bring them to Guard Sergeant Marlowe at the entrance, or to Nikova Raskol in Stormwind City.',
    `QuestDescription` = 'Bitterness runs through this city like a cold river, $N.  Young Mac was such a good boy.  A mere 14 years old.  When the army was sent off to the front, Mac took up arms to defend the city.  He was a guard in The Stockade, where the Defias gang is locked up.  Mac reprimanded some of the prisoners for tearing their wool blankets to make scarves, a symbol of their gang.  For that Mac was stabbed in the back.$b$bMac will have his revenge.  Bring me 10 of their precious Wool Bandanas.  They are the color of blood.',
    `QuestCompletionLog` = 'Return to Guard Sergeant Marlowe at the entrance of the Stormwind Stockade, or to Nikova Raskol at Old Town in Stormwind City.'
    WHERE `ID` = 388 AND `LogDescription` = 'Nikova Raskol of Stormwind wants you to collect 10 Red Wool Bandanas.' AND `QuestDescription` = 'Bitterness flows through my veins like a cold river.  My grandson, Mac, was such a good boy.  A mere 14 years old.  When the army was sent off to the front, Mac took up arms to defend the city.  He was a guard in The Stockade, where the Defias gang is locked up.  Mac reprimanded some of the prisoners for tearing their wool blankets to make scarves, a symbol of their gang.  For that Mac was stabbed in the back.$b$bI want revenge.  Bring me 10 of their precious Wool Bandanas.  They are the color of blood.' AND `QuestCompletionLog` = 'Return to Nikova Raskol at Old Town in Stormwind City.';
UPDATE `quest_offer_reward` SET `RewardText` = 'So these bandanas, filthy tokens of corruption, are what young Mac had to die for?  Such a waste.  Such a tragic sacrifice. $b$bBut alas, we cannot return to the past.  Just know, $N, that you have brought his family justice through your deeds.'
    WHERE `ID` = 388 AND `RewardText` = 'So these bandanas -- filthy tokens of corruption -- are what my Mac had to die for?  Such a waste.  Such a tragic sacrifice. $b$bBut alas, I cannot return to the past.  Just know, $N, that you have brought my family justice through your deeds.';

-- ---------------------------------------------------------------------------------------------------------------------
-- Guard Sergeant Marlowe: the spawn, the starters and the enders.
-- ---------------------------------------------------------------------------------------------------------------------

-- Spawn, normal difficulty only (spawnMask 1: heroic is level 60 and has no dungeon quests; the heroic call lists him
-- in `normal_only_creatures`), guid = 10 x entry like the other dungeon builds' hand spawns. Map 34, phase 1, standing
-- still, 300 s respawn. The position is the designer's in-game spot (2026-11-30; z is the floor, the vmap floor -20.240
-- with the navmesh 1.14 above it), used as given and not moved by the measurements below, which are for the record
-- only (hostile = the stock Defias and prisoner spawns, SELECT 2026-12-06 with the S0 rev's moves and deletions
-- applied):
--   301535 Guard Sergeant Marlowe: 59.207, 4.457, -20.240, o 3.563. 6.5 yd (2D; 6.8 yd 3D) from the Dungeon Finder
--     arrival point (areatrigger 101: 54.23, 0.28, -18.34). Nearest spawns: Defias Prisoner 79046 at 23.8 yd, Defias
--     Captive 79059 at 25.5 yd, Defias Inmate 79054 at 26.2 yd (the S0 rev moves it 8 yd up the corridor to 84.5, 0.3,
--     -25.52: it stood 18.3 yd away and aggroed level 20-25 players at this spot), then 28.3 yd and more. No creature
--     on map 34 has a waypoint path (creature_addon path_id and waypoint_data x 10: none), and no hostility event
--     stands near the spot.
DELETE FROM `creature` WHERE `id` = 301535 AND `guid` = 3015350;
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
    `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `MovementType`, `VerifiedBuild`,
    `CreateObject`, `Comment`) VALUES
(3015350, 301535, 34, 0, 0, 1, 1, 1, 59.207, 4.457, -20.240, 3.5630, 300, 0, 12340, 0,
    'Guard Sergeant Marlowe - Stormwind Stockade quest giver');

-- His equipment is the Stockade Guard's (4995 ID 1, SELECT 2026-12-06): the Broadsword Silver Hilt 5305 and the Kite
-- Metal shield 1984, the look he copies. The row is his own (creature_equip_template is keyed by creature and ID), set
-- fresh on every run; the spawn above points at ID 1.
DELETE FROM `creature_equip_template` WHERE `CreatureID` = 301535 AND `ID` = 1;
INSERT INTO `creature_equip_template` (`CreatureID`, `ID`, `ItemID1`, `ItemID2`, `ItemID3`, `VerifiedBuild`) VALUES
(301535, 1, 5305, 1984, 0, 0);

-- Starters and enders: Marlowe gives and ends the five dungeon quests. The stock givers and enders (Guard Berton 859,
-- Councilman Millstipe 270, Motley Garmason 1074, Warden Thelwater 1719, Nikova Raskol 1721) keep theirs: Marlowe is
-- friendly to both factions (35), so a quest taken at either end can be handed in at the entrance, whichever faction
-- the stock ender is. The open-world 391 and 396 stay their stock givers' and enders' (Thelwater, Baros Alexston,
-- King Varian Wrynn).
DELETE FROM `creature_queststarter` WHERE `id` = 301535;
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES
(301535, 386),
(301535, 377),
(301535, 378),
(301535, 387),
(301535, 388);

DELETE FROM `creature_questender` WHERE `id` = 301535;
INSERT INTO `creature_questender` (`id`, `quest`) VALUES
(301535, 386),
(301535, 377),
(301535, 378),
(301535, 387),
(301535, 388);
