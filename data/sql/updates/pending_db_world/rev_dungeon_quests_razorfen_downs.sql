-- Razorfen Downs build, the dungeon quests WP (Q;
-- .agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md 4.Q and section 7 #39 to #42 A; spec: the Dungeon
-- quests walkthrough of docs/dungeons/razorfen-downs-rework.md, rulings 5, 17 and 31 to 35, and
-- docs/dungeons/boss-rework-systems.md section 14). The entrance NPC (301996 Rhenstrasz), the end NPC (301997
-- Selastrasz) and Ambassador Malcin's template (level 37 elite) are apps/dbc-tools
-- source/npcs/razorfen_downs/dungeon_quests.py; the seven new reward items are
-- source/items/razorfen_downs_x_quest_rewards.py; the new shapes of the stock rewards (10823, 17039, 17042, 17043) are
-- lines of source/items/quest_rewards.lock (the item_template, item_dbc and Item.dbc rows, the creature_template rows
-- and the item ids are the deploy's write run; this file is named so it sorts after every `rev_<digits>.sql`).
-- Everything below is hand-written: the quests' changes, the new quest 90124, the text, the gossip of Belnistrasz and
-- of the entrance NPC, the entrance NPC's spawn and the starter and ender rows.
-- The reward items are set by id, never looked up by name (Ragefire Chasm R-Q-m1): the ids are the ones the write run
-- mints for the `rfdq_*` keys of apps/dbc-tools/source/items/item_ids.lock (76994-77000 at the time of writing: the
-- next seven after the Razorfen Downs gear's last, 76993), and
-- apps/dbc-tools/lib/test_razorfen_downs_dungeon_quests.py pins them against the lock once the write run has minted
-- them (the deploy gate: run it between the write run and db-import, with RFDQ_REQUIRE_MINTED=1). Each reward UPDATE
-- also carries a fail-closed name guard: it applies only when item_template.entry N already has the expected name, so
-- a shifted id leaves the quest unchanged instead of paying another item. The guard is a check, not a lookup. The stock
-- half of a change (races, levels, reputation, the stock item's slot) is its own UPDATE, guarded on the stock values
-- only, so a shifted id never holds it back.
--
-- Ordering: the deploy's write run must mint items 76994-77000 before db-import applies this file (the name guards fail
-- closed, and AC's updater records the file once it is applied, so a pass before the mint leaves 90124's choice
-- cleared and slots 2-5 of 3341 empty, and rerunning db-import does not reapply it). Recovery if that ever happens: a
-- new follow-up file that reruns the name-guarded UPDATEs.
--
-- Every UPDATE is guarded on the stock values it replaces, so it changes nothing once applied: a text or value change
-- after the first import goes in a new file, not here.
--
-- Not in this file, on purpose: 3636 Bring the Light keeps its giver, ender, races, reputation, text and reward (it
-- only joins 3341's exclusive group); 6522 (the Small Scroll step) and its Horde-only scroll stay stock, and 6522 keeps
-- its RewardNextQuest 6521 (a Horde player who takes 6521 inside can no longer take the scroll step: the walkthrough's
-- accepted chain note); 6626 A Host of Evil stays open world; the dead 14352 and 14353 are left out; the quest drops
-- (the Skull of the Coldbringer 10420 and Malcin's Head 17009, 100%, quest required, multi-drop) stay on their normal
-- loot ids (L's file; mod-quest-loot-party gives every holder a copy). Quest 3525's credit at Plaguemaw's death is the
-- Idol's C++ (boss_the_idol_rework.cpp CreditQuest: every map player holding it, both difficulties); the brazier
-- 152097 (its stock ender, faction 0) is the instance's summon at the Idol's DONE; the end NPC is the instance's summon
-- at Amnennar's DONE (both difficulties). Belnistrasz's npcflag (1: gossip only) is his dbc-tools binding
-- (_common.belnistrasz_binding).

-- ---------------------------------------------------------------------------------------------------------------------
-- 3341 Bring the End: the merged neutral Amnennar quest (ruling 5; HANDOFF 4.Q)
-- ---------------------------------------------------------------------------------------------------------------------

-- Neutral (AllowableRaces 690, the Horde races, -> 0), its Undercity reputation (68, 7) goes (shared doc section 14
-- rule 4), minimum level 33 -> 32 (the Finder minimum, section 7 #41 A). The stock reward (RewardItem1 10823, the
-- Vanquisher's Sword, always given) becomes choice slot 1 of the dungeon's blue choice (restatted Strength, Crit / Haste
-- by quest_rewards.lock); slots 2-5 are the new blues (below). Andrew Brownell 2308 stays its Undercity giver and ender.
UPDATE `quest_template` SET `AllowableRaces` = 0, `MinLevel` = 32,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `RewardItem1` = 0, `RewardAmount1` = 0,
    `RewardChoiceItemID1` = 10823, `RewardChoiceItemQuantity1` = 1
    WHERE `ID` = 3341 AND `AllowableRaces` = 690 AND `MinLevel` = 33 AND `RequiredItemId1` = 10420
    AND `RewardFactionID1` = 68 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0
    AND `RewardItem1` = 10823 AND `RewardAmount1` = 1 AND `RewardChoiceItemID1` = 0;

-- 3341's slots 2-5: Bulwark of the Vanquisher (tank), Thawed Chain Leggings (Agility), Mantle of the Broken Link
-- (caster), Wraps of the Quiet Downs (healer).
UPDATE `quest_template` SET
    `RewardChoiceItemID2` = 76994, `RewardChoiceItemQuantity2` = 1,
    `RewardChoiceItemID3` = 76995, `RewardChoiceItemQuantity3` = 1,
    `RewardChoiceItemID4` = 76996, `RewardChoiceItemQuantity4` = 1,
    `RewardChoiceItemID5` = 76997, `RewardChoiceItemQuantity5` = 1
    WHERE `ID` = 3341 AND `RewardChoiceItemID1` = 10823 AND `RewardChoiceItemID2` = 0 AND `RewardChoiceItemID3` = 0
    AND `RewardChoiceItemID4` = 0 AND `RewardChoiceItemID5` = 0 AND `RewardChoiceItemID6` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76994 AND `name` = 'Bulwark of the Vanquisher')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76995 AND `name` = 'Thawed Chain Leggings')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76996 AND `name` = 'Mantle of the Broken Link')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76997 AND `name` = 'Wraps of the Quiet Downs');

-- The mirrored pair (walkthrough check 6): 3341 and the Alliance's 3636 Bring the Light (stock, Archbishop Benedictus)
-- share a positive ExclusiveGroup, so a player takes one of the two: Player::SatisfyQuestExclusiveGroup refuses a
-- quest of the group while another of it is in the log or rewarded. A player mid-chain keeps the one held.
UPDATE `quest_template_addon` SET `ExclusiveGroup` = 3341 WHERE `ID` IN (3341, 3636) AND `ExclusiveGroup` = 0;

-- ---------------------------------------------------------------------------------------------------------------------
-- 3525 Extinguishing the Idol: "defeat Plaguemaw the Rotting" (ruling 35, section 7 #39 A)
-- ---------------------------------------------------------------------------------------------------------------------

-- Taken at the entrance NPC now: its prerequisite 3523 (Scourge of the Downs) goes. Neutral, minimum 32 and no
-- reputation already (stock). It stays an event quest (SpecialFlags 2, QUEST_SPECIAL_FLAGS_EXPLORATION_OR_EVENT): the
-- Idol's controller completes it with AreaExploredOrEventHappens for every player in the map holding it when Plaguemaw
-- dies, both difficulties. Accepting it starts nothing (the stock npc_belnistrasz escort is unbound; the ritual starts
-- from Belnistrasz's gossip, quest or no quest). Its reward, the Dragonclaw Ring 10710, stays (its lock line is already
-- Crit / Haste, ruling 34).
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 3525 AND `PrevQuestID` = 3523;

-- ---------------------------------------------------------------------------------------------------------------------
-- 3523 Scourge of the Downs: left out (ruling 35; HANDOFF 4.Q)
-- ---------------------------------------------------------------------------------------------------------------------

-- Belnistrasz gives and ends nothing now (below: his starter and ender rows go), and the Oathstone (10682) the quest
-- handed out goes with it (StartItem and ProvidedItemCount; no live character holds 3523, SELECT 2026-12-13).
UPDATE `quest_template` SET `StartItem` = 0 WHERE `ID` = 3523 AND `StartItem` = 10682;
UPDATE `quest_template_addon` SET `ProvidedItemCount` = 0 WHERE `ID` = 3523 AND `ProvidedItemCount` = 1;

-- ---------------------------------------------------------------------------------------------------------------------
-- 6521 An Unholy Alliance: neutral, Malcin inside (rulings 5 and 17)
-- ---------------------------------------------------------------------------------------------------------------------

-- Neutral (690 -> 0; it has no reputation reward), minimum level 28 -> 32 (section 7 #41 A: every dungeon quest at the
-- Finder minimum; Malcin is a level 37 elite inside now). Its prerequisite 6522 (the Small Scroll from Charlga in
-- Razorfen Kraul, Horde only) goes: zone context only (shared doc section 14 rule 5). Varimathras 2425 stays its
-- Undercity giver and ender. Its stock choice of three greens stays (restatted by quest_rewards.lock).
UPDATE `quest_template` SET `AllowableRaces` = 0, `MinLevel` = 32
    WHERE `ID` = 6521 AND `AllowableRaces` = 690 AND `MinLevel` = 28 AND `RequiredItemId1` = 17009
    AND `RewardFactionID1` = 0;
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 6521 AND `PrevQuestID` = 6522;

-- ---------------------------------------------------------------------------------------------------------------------
-- 90124 Den of Evil (new; ruling 31; the dungeon_quest block's Razorfen Downs id, ids.yaml `razorfen_downs`)
-- ---------------------------------------------------------------------------------------------------------------------

-- Kill 10 Splinterbone Centurions (7346), 10 Splinterbone Skeletons (7343), 6 Withered Quilguards (7329) and 6
-- Boneflayer Ghouls (7347). The objectives name the normal entries: the heroic bodies are difficulty_entry_1 copies and
-- Creature::InitEntry keeps the normal entry on the object, so heroic kills credit too. The build hid 26 of the 28
-- stock Skeletons (Mordresh's 22 and four patrols, the S0 rev), so Mordresh's flock counts: the Faithful and Flaming
-- Skeletons (301979, 301980; D3) carry KillCredit1 7343 (section 7 #40 A), and their heroic copies keep it. Counts
-- after the build's hidden spawns (SELECT 2026-12-13 with rev_skeleton_razorfen_downs.sql): 30 Centurions, 2 Skeletons
-- plus the flock (12 a fight, more each Rise), 14 Quilguards (4 hidden), 17 Ghouls. Kills are shared by the group.
-- Quest level 37, minimum 32, XP difficulty 6, no money, neutral, sharable (Flags 8), QuestSortID 722 (Razorfen Downs),
-- QuestInfoID 81 (Dungeon). A green choice of three at item level 42: Gravewarden's Legguards (tank), Barrowbreaker
-- Gauntlets (Strength), Band of the Quiet Dead (anyone). Upsert: quest_template rows are never deleted (codestyle-sql
-- not_delete).
INSERT INTO `quest_template` (`ID`, `QuestType`, `QuestLevel`, `MinLevel`, `QuestSortID`, `QuestInfoID`,
    `RewardXPDifficulty`, `RewardMoney`, `Flags`, `RewardChoiceItemID1`, `RewardChoiceItemQuantity1`,
    `RewardChoiceItemID2`, `RewardChoiceItemQuantity2`, `RewardChoiceItemID3`, `RewardChoiceItemQuantity3`,
    `AllowableRaces`, `LogTitle`, `LogDescription`, `QuestDescription`, `AreaDescription`, `QuestCompletionLog`,
    `RequiredNpcOrGo1`, `RequiredNpcOrGo2`, `RequiredNpcOrGo3`, `RequiredNpcOrGo4`, `RequiredNpcOrGoCount1`,
    `RequiredNpcOrGoCount2`, `RequiredNpcOrGoCount3`, `RequiredNpcOrGoCount4`, `ObjectiveText1`, `ObjectiveText2`,
    `ObjectiveText3`, `ObjectiveText4`, `VerifiedBuild`) VALUES
(90124, 2, 37, 32, 722, 81, 6, 0, 8, 76998, 1, 76999, 1, 77000, 1, 0,
    'Den of Evil',
    'Kill 10 Splinterbone Centurions, 10 Splinterbone Skeletons, 6 Withered Quilguards and 6 Boneflayer Ghouls in Razorfen Downs, then return to Rhenstrasz at the entrance or to Selastrasz at the summit.',
    'The quilboar''s pact with the Scourge has filled these Downs with the dead and the dying: skeletons raised from old bones, ghouls gorged on the fallen, and quilboar withered by the plague who fight on for their new masters. Mordresh Fire Eye keeps a whole flock of the skeletons on his mound.$B$BEvery one you put down is one fewer between you and Amnennar. Thin their ranks as you go, $N, and come back to me.',
    '',
    'Return to Rhenstrasz at the entrance of Razorfen Downs, or to Selastrasz at the summit once Amnennar the Coldbringer has fallen.',
    7346, 7343, 7329, 7347, 10, 10, 6, 6, '', '', '', '', 0)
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

-- The reward items of 90124 exist (the fail-closed name guard): without them the new quest's choice is cleared, never
-- left pointing at another item.
UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0, `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0
    WHERE `ID` = 90124 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76998 AND `name` = 'Gravewarden''s Legguards')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76999 AND `name` = 'Barrowbreaker Gauntlets')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77000 AND `name` = 'Band of the Quiet Dead'));

DELETE FROM `quest_template_addon` WHERE `ID` = 90124;
INSERT INTO `quest_template_addon` (`ID`, `SpecialFlags`) VALUES
(90124, 0);

DELETE FROM `quest_request_items` WHERE `ID` = 90124;
INSERT INTO `quest_request_items`
    (`ID`, `EmoteOnComplete`, `EmoteOnIncomplete`, `CompletionText`, `VerifiedBuild`) VALUES
(90124, 6, 6, 'The dead do not stay quiet here, $N. Have you thinned their ranks?', 0);

DELETE FROM `quest_offer_reward` WHERE `ID` = 90124;
INSERT INTO `quest_offer_reward` (`ID`, `Emote1`, `RewardText`, `VerifiedBuild`) VALUES
(90124, 2, 'Well fought. The Downs are a little quieter for it.$B$BTake one of these, $N. You will need it before the end.', 0);

-- ---------------------------------------------------------------------------------------------------------------------
-- Text (HANDOFF 4.Q and section 7 #42 A: light neutral rewrites; the user approves the text before the import). The log
-- and completion lines name the inside enders only (no directions to one faction's city: shared doc section 14,
-- Neutral text); the stock enders keep their rows. Every UPDATE is guarded on the stock text. Stock text that is
-- neutral already stays (3341's description, progress and turn-in text, in Andrew Brownell's voice). Locale rows (the
-- `_locale` tables) are not touched.
-- ---------------------------------------------------------------------------------------------------------------------

UPDATE `quest_template` SET `LogDescription` = 'Kill Amnennar the Coldbringer and bring his skull to Rhenstrasz at the entrance of Razorfen Downs or to Selastrasz at the summit.',
    `QuestCompletionLog` = 'Return to Rhenstrasz at the entrance of Razorfen Downs, or to Selastrasz at the summit once Amnennar the Coldbringer has fallen.'
    WHERE `ID` = 3341 AND `LogDescription` = 'Andrew Brownell wants you to kill Amnennar the Coldbringer and return his skull.' AND `QuestCompletionLog` = 'Return to Andrew Brownell at the Magic Quarter in the Undercity.';

UPDATE `quest_template` SET `LogDescription` = 'Defeat Plaguemaw the Rotting at the quilboar''s idol in Razorfen Downs.',
    `QuestDescription` = 'Near the entrance of the Downs stands an idol that serves the quilboar as a macabre oven; the beasts literally consume their captives from the Barrens. Belnistrasz waits beside it. He can put out its fire and bind it for good, but the ritual takes all of his strength.$B$BSpeak with him in the idol room and keep the quilboar off him while he works. When the oven burns hottest, Plaguemaw the Rotting comes to feed. Kill Plaguemaw, and the idol falls silent.',
    `AreaDescription` = 'Defeat Plaguemaw the Rotting',
    `QuestCompletionLog` = 'Return to Belnistrasz''s Brazier in the idol room, to Rhenstrasz at the entrance of Razorfen Downs, or to Selastrasz at the summit once Amnennar the Coldbringer has fallen.'
    WHERE `ID` = 3525 AND `LogDescription` LIKE 'Escort Belnistrasz to the Quilboar''s idol in Razorfen Downs.%' AND `QuestDescription` LIKE 'Near the entrance is an idol that functions as a macabre oven%' AND `AreaDescription` = 'Protect Belnistrasz while he performs the ritual to shut down the idol' AND `QuestCompletionLog` = 'Return to Belnistrasz''s Brazier in Razorfen Downs.';
UPDATE `quest_offer_reward` SET `RewardText` = 'The idol is cold, and the butchery these beasts worked in it is a thing of the past.$B$BBelnistrasz chose well when he put his faith in you, $N. The red dragonflight does not forget its friends. Take this as a reward befitting a hero.'
    WHERE `ID` = 3525 AND `RewardText` LIKE 'Belnistrasz''s sudden departure has left behind a burning brazier.%';

UPDATE `quest_template` SET `LogDescription` = 'Bring Ambassador Malcin''s Head to Rhenstrasz at the entrance of Razorfen Downs or to Selastrasz at the summit.',
    `QuestDescription` = 'Malcin has gone into Razorfen Downs, on the open floor below Mordresh Fire Eye''s mound. This ambassador must be slain, his mission a failure in the eyes of the Lich King.$B$BHis presence explains much of what we have learned about this place. Some of the quilboar have grown frightfully powerful while showing signs of the plague in their own way. Truly that must be a sign of some sort of deal they have struck.$B$BFind Malcin and slay him, $N. Return after the deed is done.',
    `QuestCompletionLog` = 'Return to Rhenstrasz at the entrance of Razorfen Downs, or to Selastrasz at the summit once Amnennar the Coldbringer has fallen.'
    WHERE `ID` = 6521 AND `LogDescription` = 'Bring Ambassador Malcin''s Head to Bragor Bloodfist in the Undercity.' AND `QuestDescription` LIKE 'Malcin claims he is outside Razorfen Downs.%' AND `QuestCompletionLog` = 'Return to Bragor Bloodfist at the Royal Quarter in the Undercity.';
UPDATE `quest_request_items` SET `CompletionText` = 'Have you found the Ambassador, $N? Is he dead?$B$BWe cannot allow the Scourge to take a foothold on Kalimdor.'
    WHERE `ID` = 6521 AND `CompletionText` LIKE 'Have you found the Ambassador, $N? Is he dead?%the crone seemed uncorrupted.%';
UPDATE `quest_offer_reward` SET `RewardText` = 'Good. Well done, $c.$B$BNow that Malcin is dead, the Scourge''s advance here is halted. Take this for your efforts.$B$BAlthough we do not know the extent of the Scourge''s influence within the Downs, I am sure we will discover their plots soon enough.'
    WHERE `ID` = 6521 AND `RewardText` LIKE 'Good. Well done, $c.%The Dark Lady thanks you%';

-- ---------------------------------------------------------------------------------------------------------------------
-- Gossip: Belnistrasz's menu 5300066 (his dbc-tools binding; D1's npc_belnistrasz_rework adds "Begin the ritual." while
-- the ritual is offered) and the entrance NPC's greeting, menu 5300067. npc_text 900127-900129 and gossip_menu 5300066
-- and 5300067 were free (live npc_text ends 900126 below the build's 900190, gossip_menu ends 5300065; no worktree or
-- pending file names them, SELECT and grep 2026-12-13).
-- ---------------------------------------------------------------------------------------------------------------------

DELETE FROM `npc_text` WHERE `ID` IN (900127, 900128, 900129);
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`, `BroadcastTextID0`, `lang0`, `Probability0`) VALUES
(900127, 'You found me. Good.$B$BThis idol is an oven, $N. The quilboar burn their captives in it and feast on what is left. I can put out its fire and bind it for good, but the ritual takes all of my strength, and the quilboar will come from every tunnel to stop it.$B$BClear this room first. When you are ready, tell me and I will begin.', 'You found me. Good.$B$BThis idol is an oven, $N. The quilboar burn their captives in it and feast on what is left. I can put out its fire and bind it for good, but the ritual takes all of my strength, and the quilboar will come from every tunnel to stop it.$B$BClear this room first. When you are ready, tell me and I will begin.', 0, 0, 1),
(900128, 'The idol is cold, and it will stay cold. You have my thanks, $N.$B$BIf the Coldbringer still stands, finish what we started here.', 'The idol is cold, and it will stay cold. You have my thanks, $N.$B$BIf the Coldbringer still stands, finish what we started here.', 0, 0, 1),
(900129, 'Keep your voice down, $c. I am not what I seem, and neither is the one I came for.$B$BOne of my kin, Belnistrasz, went into these Downs to silence the quilboar''s idol. The quilboar have bargained with the Scourge, and a lich named Amnennar the Coldbringer rules them now. If you mean to go in, there is work for you.', 'Keep your voice down, $c. I am not what I seem, and neither is the one I came for.$B$BOne of my kin, Belnistrasz, went into these Downs to silence the quilboar''s idol. The quilboar have bargained with the Scourge, and a lich named Amnennar the Coldbringer rules them now. If you mean to go in, there is work for you.', 0, 0, 1);

-- Player::GetGossipTextId shows the last menu row whose conditions hold: 900127 always, 900128 once the Idol's slot 4
-- is DONE (CONDITION_INSTANCE_INFO 13, value1 the boss slot 4, value2 DONE 3, value3 INSTANCE_INFO_BOSS_STATE 2).
DELETE FROM `gossip_menu` WHERE `MenuID` IN (5300066, 5300067);
INSERT INTO `gossip_menu` (`MenuID`, `TextID`) VALUES
(5300066, 900127),
(5300066, 900128),
(5300067, 900129);

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 14 AND `SourceGroup` = 5300066 AND `SourceEntry` = 900128;
INSERT INTO `conditions` (`SourceTypeOrReferenceId`, `SourceGroup`, `SourceEntry`, `SourceId`, `ElseGroup`,
    `ConditionTypeOrReference`, `ConditionTarget`, `ConditionValue1`, `ConditionValue2`, `ConditionValue3`,
    `NegativeCondition`, `ErrorType`, `ErrorTextId`, `ScriptName`, `Comment`) VALUES
(14, 5300066, 900128, 0, 0, 13, 0, 4, 3, 2, 0, 0, 0, '', 'Belnistrasz - Show the after-ritual text once The Idol (slot 4) is DONE');

-- ---------------------------------------------------------------------------------------------------------------------
-- The entrance NPC's spawn; the starters and enders
-- ---------------------------------------------------------------------------------------------------------------------

-- Normal difficulty only (spawnMask 1: heroic is level 60 and its entrance NPC is absent, section 7 #41 A; the heroic
-- call lists 301996 in `normal_only_creatures`, so the generated spawnMask UPDATE leaves it), guid = 10 x entry like
-- the other dungeon builds' hand spawns. Map 129, phase 1, standing still, 300 s respawn. The designer's spot (ruling
-- 32), used as given; measured for the record (3D, SELECT 2026-12-13): 16.4 yd from the Finder arrival (areatrigger
-- 442: 2592.55, 1107.5, 51.29), the nearest hostile a Withered Spearhide (guid 28780, wander 2) at 20.3 yd, a
-- Boneflayer Ghoul (13359) at 36.7 yd; the nearest patrol path (287770, the Spearhide 28777) at 18.8 yd. The end NPC
-- has no spawn: the instance summons it at the designer's spot when Amnennar dies.
DELETE FROM `creature` WHERE `guid` = 3019960 AND `id` = 301996;
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
    `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `currentwaypoint`,
    `curhealth`, `curmana`, `MovementType`, `npcflag`, `unit_flags`, `dynamicflags`, `ScriptName`, `VerifiedBuild`,
    `CreateObject`, `Comment`) VALUES
(3019960, 301996, 129, 0, 0, 1, 1, 0, 2589.4736, 1091.4774, 52.699, 1.2568, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
    'Razorfen Downs Q: Rhenstrasz, the entrance quest giver (ruling 32)');

-- Starters: the entrance NPC gives all four dungeon quests. The stock givers keep theirs: Andrew Brownell 2308 (3341)
-- and Varimathras 2425 (6521). Belnistrasz gives nothing now (ruling 35): his 3523 and 3525 rows go. The end NPC
-- gives nothing (it stands past the last boss).
DELETE FROM `creature_queststarter` WHERE `id` IN (301996, 301997);
DELETE FROM `creature_queststarter` WHERE `id` = 8516 AND `quest` IN (3523, 3525);
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES
(301996, 3341),
(301996, 3525),
(301996, 6521),
(301996, 90124);

-- Enders: the entrance and end NPCs (both faction 35, friendly to both factions) end all four; the stock enders keep
-- their rows (Andrew Brownell 3341, Varimathras 6521, both faction 68 and so hostile to the Alliance, and the brazier
-- 152097 for 3525, faction 0). Belnistrasz's 3523 row goes.
DELETE FROM `creature_questender` WHERE `id` IN (301996, 301997);
DELETE FROM `creature_questender` WHERE `id` = 8516 AND `quest` = 3523;
INSERT INTO `creature_questender` (`id`, `quest`) VALUES
(301996, 3341),
(301996, 3525),
(301996, 6521),
(301996, 90124),
(301997, 3341),
(301997, 3525),
(301997, 6521),
(301997, 90124);
