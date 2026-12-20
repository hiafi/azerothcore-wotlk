-- Sunken Temple build, the dungeon quests WP (Q; .agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md 4.Q
-- and section 10; spec: the Dungeon quests walkthrough of docs/dungeons/sunken-temple-rework.md, decisions 66 A, 67,
-- 68, 69 A, 70 and 71, Build spec gaps 16 and 17, checks 1 to 10, and docs/dungeons/boss-rework-systems.md section 14).
-- The entrance NPC (302220 Jin'zakk) is apps/dbc-tools source/npcs/sunken_temple/dungeon_quests.py; the seven new
-- reward items are source/items/sunken_temple_x_quest_rewards.py (stock shapes only); the three capstone rewards turn
-- epic in source/items/quest_rewards.lock (10749, 10750, 10751); the Avatar's death fills the Egg of Hakkar in
-- modules/mod-dungeon-bosses src/SunkenTemple/boss_avatar_of_hakkar_rework.cpp (FillEggs). The item_template,
-- item_dbc and Item.dbc rows, the creature_template row and the item ids are the deploy's write run; this file is
-- named so it sorts after every `rev_<digits>.sql`. Everything below is hand-written: the quests' changes, the new
-- quest 90126, the text, the entrance NPC's spawn and quest rows, the map-109 tablet chest 301630 (group loot) and its
-- 27 Atal'ai Tablets on the ring, and the Essence of Hakkar's loot row.
-- The reward items are set by id, never looked up by name (Ragefire Chasm R-Q-m1): the ids are the ones the write run
-- mints for the `sunkq_*` keys of apps/dbc-tools/source/items/item_ids.lock (77468-77474 at the time of writing: the
-- next seven after the Sunken Temple gear's last, 77467), and apps/dbc-tools/lib/test_sunk_dungeon_quests.py pins them
-- against the lock once the write run has minted them (the deploy gate: run it between the write run and db-import,
-- with SUNKQ_REQUIRE_MINTED=1). Each reward UPDATE also carries a fail-closed name guard: it applies only when
-- item_template.entry N already has the expected name, so a shifted id leaves the slots as they were (1475 keeps its
-- stock Guardian Talisman, 1446 its two stock blues) and 90126 offers no choice, never another item. The stock half of
-- a change (races, counts, reputation, chains) is its own UPDATE, guarded on the stock values only.
--
-- Ordering: the deploy's write run must mint items 77468-77474 before db-import applies this file (AC's updater records
-- the file once it is applied, so a pass before the mint leaves the new slots empty and rerunning db-import does not
-- reapply it). Recovery if that ever happens: a new follow-up file that reruns the name-guarded UPDATEs.
--
-- Every UPDATE is guarded on the stock values it replaces, so it changes nothing once applied: a text or value change
-- after the first import goes in a new file, not here.
--
-- Not in this file, on purpose: the stock givers and enders keep their rows (Fel'zerul 1443, Brohann Caskbelly 5384,
-- the Atal'ai Exile 5598, Marvon Rivetseeker 7771, Gregan Brewspewer 7775, Muigin 9119, Yeh'kinya 8579), so each
-- quest can still be taken and ended in the world; 3373 The Essence of Eranikus is unchanged (the Shade's drop starts
-- it, the Essence Font 148512 ends it: stock on normal; on heroic the instance clears the font's GO_FLAG_INTERACT_COND
-- only while the Shade's hard mode can be armed, HANDOFF section 10 GM-1, and the font's script shows its quest list
-- beside the option); 3374 and 3512 stay open world; the class quests stay stock (their drops survive: Morphaz's four
-- items on 5719, which dies in phase 1 as himself, the Defenders' feathers 20606-20608 on 5712-5717, the Putrid Vine
-- on Atal'alarion 8580); 4146 Zapper Fuel keeps its Horde giver, ender, races, text and Unloaded Zapper (it joins
-- 4143's exclusive group); the quest drops of the trash and bosses (the Fetish of Hakkar at 80%, the Atal'ai Haze at
-- 100%, the Head of Jammal'an on both of Jammal'an and Ogom: L's rev) stay as they are, white and quest required, and
-- mod-quest-loot-party gives every holder a copy (FS 6.2).

-- ---------------------------------------------------------------------------------------------------------------------
-- 3528 The God Hakkar: the open-world capstone (decision 66 A; shared doc section 14 rule 1)
-- ---------------------------------------------------------------------------------------------------------------------

-- XP difficulty 7 -> 9 (questxp_dbc column 9: 300% of a normal quest). Its chain (after 4787), faction, giver and ender
-- (Yeh'kinya 8579 in Tanaris), money and the three stock choices stay; the choices turn epic by quest_rewards.lock
-- (Avenguard Helm, Lifeforce Dirk, Gemburst Circlet at item level 58). The event no longer starts from the egg (D5's
-- start object), so the Avatar's death fills it (boss_avatar_of_hakkar_rework.cpp FillEggs, normal and heroic); the
-- description stops sending the player to invoke the egg and douse the flames.
UPDATE `quest_template` SET `RewardXPDifficulty` = 9,
    `QuestDescription` = 'Now it is time to capture the essence of the avatar of Hakkar.$B$BTake the Egg of Hakkar to the Sanctum of the Fallen God in the Sunken Temple and stir the dead god there. When his avatar enters our world, defeat him with the egg in your pack, and it will drink in his essence as he falls.$B$BThen bring the filled egg back to me.'
    WHERE `ID` = 3528 AND `RewardXPDifficulty` = 7 AND `StartItem` = 10465 AND `RequiredItemId1` = 10662
    AND `RewardChoiceItemID1` = 10749 AND `RewardChoiceItemID2` = 10750 AND `RewardChoiceItemID3` = 10751
    AND `QuestDescription` LIKE 'Now it is time to capture the essence of the avatar of Hakkar.%';

-- The Essence of Hakkar (10663, the stock filler: used with the egg, Fill the Egg of Hakkar 12735) no longer drops:
-- the egg is filled at his death, so the essence would be a second, useless copy in the loot window. Its heroic body's
-- copy follows from the write run's replay of this file (lib/loot_tables.py derive_heroic_copies).
DELETE FROM `creature_loot_template` WHERE `Entry` = 8443 AND `Item` = 10663;

-- ---------------------------------------------------------------------------------------------------------------------
-- 1445 The Temple of Atal'Hakkar: a dungeon quest (main level)
-- ---------------------------------------------------------------------------------------------------------------------

-- Already any race; 20 Fetishes of Hakkar -> 10 (check 4: 21 kept troll trash plus the nine troll bosses at 80%, about
-- 18 a holder on the main level alone, 24 with the wing); its Orgrimmar reputation (76, 7) goes (rule 4); neutral text.
-- Fel'zerul 1443 stays its Stonard giver and ender; the Guardian Talisman (1490) stays its reward.
UPDATE `quest_template` SET `RequiredItemCount1` = 10,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `LogDescription` = 'Collect 10 Fetishes of Hakkar from the Atal''ai in the Sunken Temple.',
    `QuestDescription` = 'Jammal''an the Prophet tells his Atal''ai that Hakkar will return from the Nether and grant the tribe immortality. A lie, and a dangerous one.$b$bHis followers carry enchanted fetishes, the key to the ritual that sank this temple. Take them from the Atal''ai, $N. Every fetish you take is one the ritual no longer has.',
    `QuestCompletionLog` = 'Return to Jin''zakk at the entrance of the Sunken Temple.'
    WHERE `ID` = 1445 AND `RequiredItemId1` = 6181 AND `RequiredItemCount1` = 20 AND `AllowableRaces` = 0
    AND `RewardFactionID1` = 76 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0;

-- Its prerequisite Return to Fel'Zerul (1444, Horde) goes: zone context only (rule 5). 1444 no longer names 1445 as
-- its RewardNextQuest, or taking 1445 inside would lock a Horde player out of 1444 (Player::SatisfyQuestNextChain
-- refuses a quest whose next quest is started or done; the Uldaman Q precedent, 739 -> 704).
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 1445 AND `PrevQuestID` = 1444;
UPDATE `quest_template` SET `RewardNextQuest` = 0 WHERE `ID` = 1444 AND `RewardNextQuest` = 1445;

UPDATE `quest_request_items` SET `CompletionText` = 'Have you taken the fetishes from the Atal''ai, $N?'
    WHERE `ID` = 1445 AND `CompletionText` LIKE 'If the Atal''ai fetishes hold the power to summon Hakkar%';
UPDATE `quest_offer_reward` SET `RewardText` = 'These are the fetishes. Each one is a piece of Jammal''an''s ritual, and each one is a piece he no longer has.$b$bTake this, $N. It has kept me alive, and it will do the same for you.'
    WHERE `ID` = 1445 AND `RewardText` LIKE 'Brave $c, you have proven yourself to be a great champion of the Horde.%';

-- ---------------------------------------------------------------------------------------------------------------------
-- 1446 Jammal'an the Prophet: a dungeon quest (main level)
-- ---------------------------------------------------------------------------------------------------------------------

-- Already neutral, no prerequisite, no reputation. The Head (100%, quest required) drops from whichever of Jammal'an
-- and Ogom dies second (L's rev). The Atal'ai Exile 5598 in the Hinterlands stays its giver and ender, and his story
-- stays; the log names both enders.
UPDATE `quest_template` SET
    `LogDescription` = 'Bring the Head of Jammal''an to Jin''zakk at the entrance of the Sunken Temple, or to the Atal''ai Exile in the Hinterlands.',
    `QuestCompletionLog` = 'Return to Jin''zakk at the entrance of the Sunken Temple, or to the Atal''ai Exile at Shadra''Alor in the Hinterlands.'
    WHERE `ID` = 1446 AND `RequiredItemId1` = 6212 AND `AllowableRaces` = 0
    AND `LogDescription` = 'The Atal''ai Exile in The Hinterlands wants the Head of Jammal''an.';

-- Slot 3: Exile's Carved Charm (neck, Crit / Versatility; physical damage), beside the stock Rainstrider Leggings
-- (cloth) and Helm of Exile (mail).
UPDATE `quest_template` SET `RewardChoiceItemID3` = 77468, `RewardChoiceItemQuantity3` = 1
    WHERE `ID` = 1446 AND `RewardChoiceItemID1` = 11123 AND `RewardChoiceItemID2` = 11124
    AND `RewardChoiceItemID3` = 0 AND `RewardChoiceItemID4` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77468 AND `name` = 'Exile''s Carved Charm');

-- ---------------------------------------------------------------------------------------------------------------------
-- 1475 Into The Temple of Atal'Hakkar: moved in and made neutral (the ring; decision 70)
-- ---------------------------------------------------------------------------------------------------------------------

-- Neutral (AllowableRaces 1101, the Alliance races, -> 0), its Ironforge reputation (47, 7) goes, 10 tablets -> 5 (the
-- 27 new tablets on the ring, below; check 4; the user's count, Q-BATCH), neutral text. Brohann Caskbelly 5384 stays
-- its Stormwind giver and ender. The stock tablets outside the portal (map 0, 14 spawns of 37099) stay as they are
-- (opener only) and count too.
UPDATE `quest_template` SET `AllowableRaces` = 0, `RequiredItemCount1` = 5,
    `RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0,
    `LogDescription` = 'Gather 5 Atal''ai Tablets along the walls of the Sunken Temple''s upper ring.',
    `QuestDescription` = 'The Atal''ai carved their rites into stone tablets. The ones that survived the flood lie along the walls of the temple''s upper ring, where the green dragons keep their watch.$B$BThe tablets tell what the priests mean to do. Gather what you can, $N, and bring them out.',
    `QuestCompletionLog` = 'Return to Jin''zakk at the entrance of the Sunken Temple.'
    WHERE `ID` = 1475 AND `AllowableRaces` = 1101 AND `RequiredItemId1` = 6288 AND `RequiredItemCount1` = 10
    AND `RewardFactionID1` = 47 AND `RewardFactionValue1` = 7 AND `RewardFactionID2` = 0;

-- A green choice in place of a second Guardian Talisman: Tabletkeeper's Gloves (cloth, Intellect, Haste; caster) or
-- Stonecircle Loop (ring, Versatility). Without both items the stock talisman stays.
UPDATE `quest_template` SET `RewardItem1` = 0, `RewardAmount1` = 0,
    `RewardChoiceItemID1` = 77469, `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 77470, `RewardChoiceItemQuantity2` = 1
    WHERE `ID` = 1475 AND `RewardItem1` = 1490 AND `RewardChoiceItemID1` = 0 AND `RewardChoiceItemID2` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77469 AND `name` = 'Tabletkeeper''s Gloves')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77470 AND `name` = 'Stonecircle Loop');

-- Its prerequisite Rhapsody's Tale (1469, Alliance) goes, and 1469 no longer names 1475 as its RewardNextQuest (1444's
-- case above).
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 1475 AND `PrevQuestID` = 1469;
UPDATE `quest_template` SET `RewardNextQuest` = 0 WHERE `ID` = 1469 AND `RewardNextQuest` = 1475;

UPDATE `quest_request_items` SET `CompletionText` = 'Did you find the tablets on the upper ring, $N?'
    WHERE `ID` = 1475 AND `CompletionText` LIKE 'As dusk slowly descends upon my career%';
UPDATE `quest_offer_reward` SET `RewardText` = 'The Atal''ai Tablets! Whole, or near enough.$B$BThese will tell us what the priests are trying to do. Take one of these for your trouble, $N.'
    WHERE `ID` = 1475 AND `RewardText` LIKE 'The Atal''ai Tablets! Thank you, $N!%';

-- The dungeon's tablet chest: 301630 (Q's GameObject slice, ids.yaml `sunken_temple`; Q-BATCH #2 B), a map-109 copy
-- of the stock chest 37099 (type 3, display 403, lock 43, loot 3626: the Atal'ai Tablet 100%, quest required,
-- consumable) that loots by group rules (chest.groupLootRules, Data15 1): Player::SendLoot fills a chest's loot for
-- the whole group only then, so mod-quest-loot-party's free-for-all tablet reaches every holder in the group and the
-- chest stays until each has looted his (WorldSession::DoLootRelease: a consumable chest despawns only once fully
-- looted). With the flag off, the opener alone gets a tablet and the chest is gone. The stock 37099 and its 14 tablets
-- on map 0 stay as they are. The loot table 3626 is shared (no loot rows here). Its addon and quest item are 37099's
-- (live): faction 0 (neither side's object, check 1), flags 4 (GO_FLAG_INTERACT_COND: it lights up only for a holder
-- of 1475, GameObject::ActivateToQuest through the quest item 6288).
-- Upsert: gameobject_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301630, 3, 403, 'Atal''ai Tablet', '', '', '', 1, 43, 3626, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0,
    0, 0, 0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `Data0` = VALUES(`Data0`), `Data1` = VALUES(`Data1`), `Data2` = VALUES(`Data2`),
    `Data3` = VALUES(`Data3`), `Data15` = VALUES(`Data15`), `AIName` = VALUES(`AIName`),
    `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` = 301630;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301630, 0, 4, 0, 0, 0, 0, 0, 0);
DELETE FROM `gameobject_questitem` WHERE `GameObjectEntry` = 301630;
INSERT INTO `gameobject_questitem` (`GameObjectEntry`, `Idx`, `ItemId`, `VerifiedBuild`) VALUES
(301630, 0, 6288, 0);

-- The 27 tablets along the walls of the upper ring (decision 70, Build spec gap 17; the user's GM check, GM-CHECKS 6:
-- "anywhere along the walls"; Q-BATCH: 27, spread out). Spots (F-Q, the STAGE-F-Q report lists them for a GM check):
-- the collision model's floor (z -53.95, flat for 0.5 yd round) 0.4 to 0.8 yd off a solid wall (solid 2 yd either
-- side: no doorway, opening or stair mouth beside one), facing into the hall. At least 6.9 yd apart; outside the
-- three drake arenas (SunkenTempleRework.h: capped 60 yd round each drake) by 8.7 yd or more (68.5 yd or more from
-- each drake) and off the lair; 20.6 yd or more from every unit of the four ring pulls and the bosses, 20.6 yd or
-- more from every mechanic spot (the mist line, the south line, the bend, Weaver's exit, the re-homes), 15.5 yd or
-- more from the stair tops (the checkpoints); no patrol path on the ring (the skeleton rev deletes 2390200; the
-- nearest path is the Spawn of Hakkar's on the statue level, about 95 yd away). 5 between stair B and Dreamscythe, 7
-- between Weaver and stair A, 15 on the east hall between the stairs. spawnMask 3: a heroic run may do the quest too
-- (rule 9). Respawn 86400: once per lockout.
DELETE FROM `gameobject` WHERE `guid` BETWEEN 3016300 AND 3016326 AND `id` = 301630;
INSERT INTO `gameobject` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `position_x`,
    `position_y`, `position_z`, `orientation`, `rotation0`, `rotation1`, `rotation2`, `rotation3`, `spawntimesecs`,
    `animprogress`, `state`, `ScriptName`, `VerifiedBuild`, `Comment`) VALUES
(3016300, 301630, 109, 0, 0, 3, 1, -418.89, 1.11, -53.95, 1.833, 0, 0, 0.793476, 0.608601, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 1, stair B to Dreamscythe'),
(3016301, 301630, 109, 0, 0, 3, 1, -426.79, 14.67, -53.95, -1.309, 0, 0, -0.608763, 0.793352, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 2, stair B to Dreamscythe'),
(3016302, 301630, 109, 0, 0, 3, 1, -426.62, -1.05, -53.95, 1.833, 0, 0, 0.793476, 0.608601, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 3, stair B to Dreamscythe'),
(3016303, 301630, 109, 0, 0, 3, 1, -437.26, 12.00, -53.95, -1.309, 0, 0, -0.608763, 0.793352, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 4, stair B to Dreamscythe'),
(3016304, 301630, 109, 0, 0, 3, 1, -434.88, -2.96, -53.95, 1.833, 0, 0, 0.793476, 0.608601, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 5, stair B to Dreamscythe'),
(3016305, 301630, 109, 0, 0, 3, 1, -387.97, 162.00, -53.95, -2.356, 0, 0, -0.923842, 0.382773, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 6, Weaver to stair A'),
(3016306, 301630, 109, 0, 0, 3, 1, -378.83, 153.07, -53.95, -2.356, 0, 0, -0.923842, 0.382773, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 7, Weaver to stair A'),
(3016307, 301630, 109, 0, 0, 3, 1, -372.68, 142.62, -53.95, -2.880, 0, 0, -0.991458, 0.130424, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 8, Weaver to stair A'),
(3016308, 301630, 109, 0, 0, 3, 1, -386.46, 134.63, -53.95, 0.262, 0, 0, 0.130626, 0.991432, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 9, Weaver to stair A'),
(3016309, 301630, 109, 0, 0, 3, 1, -370.84, 134.62, -53.95, -2.880, 0, 0, -0.991458, 0.130424, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 10, Weaver to stair A'),
(3016310, 301630, 109, 0, 0, 3, 1, -383.17, 122.91, -53.95, 0.262, 0, 0, 0.130626, 0.991432, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 11, Weaver to stair A'),
(3016311, 301630, 109, 0, 0, 3, 1, -368.52, 126.90, -53.95, -2.880, 0, 0, -0.991458, 0.130424, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 12, Weaver to stair A'),
(3016312, 301630, 109, 0, 0, 3, 1, -361.54, 100.41, -53.95, -2.880, 0, 0, -0.991458, 0.130424, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 13, the east hall'),
(3016313, 301630, 109, 0, 0, 3, 1, -361.22, 89.90, -53.95, 2.880, 0, 0, 0.991458, 0.130424, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 14, the east hall'),
(3016314, 301630, 109, 0, 0, 3, 1, -377.01, 89.90, -53.95, -0.262, 0, 0, -0.130626, 0.991432, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 15, the east hall'),
(3016315, 301630, 109, 0, 0, 3, 1, -363.43, 81.68, -53.95, 2.880, 0, 0, 0.991458, 0.130424, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 16, the east hall'),
(3016316, 301630, 109, 0, 0, 3, 1, -380.49, 77.44, -53.95, -0.262, 0, 0, -0.130626, 0.991432, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 17, the east hall'),
(3016317, 301630, 109, 0, 0, 3, 1, -365.50, 74.36, -53.95, 2.880, 0, 0, 0.991458, 0.130424, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 18, the east hall'),
(3016318, 301630, 109, 0, 0, 3, 1, -383.44, 66.50, -53.95, -0.262, 0, 0, -0.130626, 0.991432, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 19, the east hall'),
(3016319, 301630, 109, 0, 0, 3, 1, -369.03, 61.79, -53.95, 2.880, 0, 0, 0.991458, 0.130424, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 20, the east hall'),
(3016320, 301630, 109, 0, 0, 3, 1, -386.43, 54.98, -53.95, -0.262, 0, 0, -0.130626, 0.991432, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 21, the east hall'),
(3016321, 301630, 109, 0, 0, 3, 1, -372.47, 48.73, -53.95, 2.880, 0, 0, 0.991458, 0.130424, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 22, the east hall'),
(3016322, 301630, 109, 0, 0, 3, 1, -392.17, 45.61, -53.95, -0.785, 0, 0, -0.382499, 0.923956, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 23, the east hall'),
(3016323, 301630, 109, 0, 0, 3, 1, -378.26, 37.54, -53.95, 2.356, 0, 0, 0.923842, 0.382773, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 24, the east hall'),
(3016324, 301630, 109, 0, 0, 3, 1, -383.19, 32.68, -53.95, 2.356, 0, 0, 0.923842, 0.382773, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 25, the east hall'),
(3016325, 301630, 109, 0, 0, 3, 1, -400.15, 37.63, -53.95, -0.785, 0, 0, -0.382499, 0.923956, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 26, the east hall'),
(3016326, 301630, 109, 0, 0, 3, 1, -388.61, 27.39, -53.95, 2.356, 0, 0, 0.923842, 0.382773, 86400, 100, 1, '', 0,
    'Sunken Temple Q: Atal''ai Tablet 27, the east hall');

-- ---------------------------------------------------------------------------------------------------------------------
-- 3446 Into the Depths and 3447 Secret of the Circle: moved in (the main level, the pit; decision 70)
-- ---------------------------------------------------------------------------------------------------------------------

-- 3446: its prerequisite The Stone Circle (3444, Tanaris) goes; the entrance NPC gives it, and taking it hands over the
-- Atal'ai Stone Circle (StartItem 10466, ProvidedItemCount 1: stock). It still ends at the Altar of Hakkar 148836 on
-- the pit's rim (faction 35), and now names 3447 as its next quest, so the Altar offers it on turn-in. Marvon
-- Rivetseeker 7771 stays a giver. The text loses Marvon's statue trap.
UPDATE `quest_template` SET `RewardNextQuest` = 3447,
    `LogDescription` = 'Bring the Atal''ai Stone Circle to the Altar of Hakkar on the rim of the pit in the Sunken Temple.',
    `QuestDescription` = 'Below the temple''s main hall lies a deep pit, ringed by six statues. On its rim stands an altar to Hakkar, and the altar has a hollow in its side, just the size of this stone circle.$B$BTake the stone to the altar, $N, and set it in place. The altar keeps a secret, and the stone may open it.'
    WHERE `ID` = 3446 AND `StartItem` = 10466 AND `RequiredItemId1` = 10466 AND `RewardNextQuest` = 0
    AND `QuestDescription` LIKE 'Inside the temple, I found a circular room with six balconies%';
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 3446 AND `PrevQuestID` = 3444;
UPDATE `quest_request_items` SET `CompletionText` = 'Upon examining the altar, you notice a depression in its side, just the size of the stone circle you carry...'
    WHERE `ID` = 3446 AND `CompletionText` LIKE 'Upon examining the statue, you notice a depression in its side%';

-- 3447: follows 3446 (both inside: its prerequisite 3444 -> 3446, rule 5); the Altar of Hakkar gives it (Marvon still
-- does, after 3446); it ends at the Idol of Hakkar 148838 (faction 35), which the instance raises where Atal'alarion
-- falls (instance_sunken_temple_rework.cpp RefreshIdol, every difficulty). No objective, as stock: the Idol appears
-- only once he is dead. The text loses the statue steps: kill Atal'alarion. The Hakkari Urn stays its reward.
UPDATE `quest_template` SET
    `LogDescription` = 'Slay Atal''alarion in the pit of the Sunken Temple, then search the Idol of Hakkar that rises where he falls.',
    `QuestDescription` = 'The stone is in place, and the pit below stirs. Atal''alarion, the guardian the Atal''ai bound to this place, walks its floor and keeps whatever treasure the circle hides.$B$BDefeat him, $N. Where he falls, the Idol of Hakkar will rise, and what it holds is yours to take.'
    WHERE `ID` = 3447 AND `RewardItem1` = 10773 AND `RequiredNpcOrGo1` = 0
    AND `QuestDescription` LIKE 'My memories are cloudy, but I will tell you what I can.%';
UPDATE `quest_template_addon` SET `PrevQuestID` = 3446 WHERE `ID` = 3447 AND `PrevQuestID` = 3444;
DELETE FROM `gameobject_queststarter` WHERE `id` = 148836 AND `quest` = 3447;
INSERT INTO `gameobject_queststarter` (`id`, `quest`) VALUES
(148836, 3447);

-- ---------------------------------------------------------------------------------------------------------------------
-- 4143 Haze of Evil: the merged neutral quest of the Zapper Fuel pair (main level, the statue wing)
-- ---------------------------------------------------------------------------------------------------------------------

-- Neutral (1101 -> 0; no reputation reward), its prerequisite A Visit to Gregan (4142) goes and 4142 no longer names it
-- as its RewardNextQuest; neutral text without the Un'Goro directions; the quest log files it under Sunken Temple
-- (QuestSortID 490 Un'Goro Crater -> 1417, the zone sort of the dungeon's other quests and of 4146). Gregan
-- Brewspewer 7775 and Muigin 9119 stay its giver and ender; its money stays. The haze: 100% (quest required,
-- free-for-all) from the 11 kept Murk Worms, Saturated Oozes and Deep Lurkers (5 needed).
UPDATE `quest_template` SET `AllowableRaces` = 0, `QuestSortID` = 1417,
    `LogDescription` = 'Collect 5 samples of Atal''ai Haze from the deep lurkers, murk worms and oozes of the Sunken Temple.',
    `QuestDescription` = 'The deep lurkers, murk worms and oozes of this temple carry a foul haze, left behind by the Atal''ai rites. It is horrid stuff and hard to collect, but the gardeners of Un''Goro Crater pay well for it: a little of it keeps their wild plants in check.$B$BBring me five samples, $N.',
    `QuestCompletionLog` = 'Return to Jin''zakk at the entrance of the Sunken Temple.'
    WHERE `ID` = 4143 AND `AllowableRaces` = 1101 AND `QuestSortID` = 490 AND `RequiredItemId1` = 11318
    AND `RequiredItemCount1` = 5 AND `RewardFactionID1` = 0;
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 4143 AND `PrevQuestID` = 4142;
UPDATE `quest_template` SET `RewardNextQuest` = 0 WHERE `ID` = 4142 AND `RewardNextQuest` = 4143;

-- The mirrored pair (check 6): 4143 and the Horde's 4146 Zapper Fuel (stock, Liv Rizzlefix and Larion) share a
-- positive ExclusiveGroup, so a player takes one of the two: Player::SatisfyQuestExclusiveGroup refuses a quest of the
-- group while another of it is in the log or rewarded. A player mid-quest keeps the one held. 4146 leads on to the
-- Horde's Bloodpetal Zapper (4148, PrevQuestID 4146): 4143 names 4148 as its NextQuestID, so 4148's previous quests
-- are 4146 OR 4143 (ObjectMgr adds a quest's NextQuestID target's prevQuests; Player::SatisfyQuestPreviousQuest takes
-- any one rewarded), and a Horde player who did the dungeon's 4143 is not locked out of 4148 (the Uldaman Q precedent,
-- NextQuestID 2203 on 17). 4144 Bloodpetal Sprouts (Alliance) keeps its PrevQuestID 4143.
UPDATE `quest_template_addon` SET `ExclusiveGroup` = 4143 WHERE `ID` IN (4143, 4146) AND `ExclusiveGroup` = 0;
UPDATE `quest_template_addon` SET `NextQuestID` = 4148 WHERE `ID` = 4143 AND `NextQuestID` = 0;

UPDATE `quest_request_items` SET `CompletionText` = 'Do you have the haze, $N? Mind how you carry it.'
    WHERE `ID` = 4143 AND `CompletionText` LIKE 'Larion''s still not speaking to me!%';
UPDATE `quest_offer_reward` SET `RewardText` = 'That is the haze, and plenty of it. Careful, $N: it clings to everything it touches.$B$BHere, for your trouble.'
    WHERE `ID` = 4143 AND `RewardText` LIKE 'I admit, I''m a bit hesitant to touch that stuff, $N!%';

-- ---------------------------------------------------------------------------------------------------------------------
-- 90126 The Dreamers' Watch (new; decision 69 A; the dungeon_quest block's next id, ids.yaml `sunken_temple`)
-- ---------------------------------------------------------------------------------------------------------------------

-- Kill Dreamscythe (5721), Weaver (5720), Morphaz (5719) and Hazzas (5722), the ring's three dragon fights. The
-- objectives name the normal entries: the heroic bodies are difficulty_entry_1 copies and Creature::InitEntry keeps the
-- normal entry on the object, so heroic kills credit too. Each dies through Unit::Kill with a player as the killer
-- (the pair's shared pool kills both bodies with the pool's killer, DungeonKitPool KillAll), and in a dungeon
-- Player::IsAtGroupRewardDistance is true for every member on the map whatever his phase, so a phase-2 Morphaz killed
-- by the dreamers credits the awake members too (KillRewarder::_RewardGroup; FF 14 checked). Quest level 50, minimum 45
-- (the ring's Finder floor, entry 341), XP difficulty 7 (the dungeon's stock quests), no money, neutral, sharable
-- (Flags 8), QuestSortID 1417 (Sunken Temple), QuestInfoID 81 (Dungeon). A blue choice of four at item level 55
-- (decision 71): Watcher's Scale Band (tank), Dreamwarden's Wraps (healer), Talon of the Green Flight (physical),
-- Drape of the Emerald Watch (caster). Upsert: quest_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `quest_template` (`ID`, `QuestType`, `QuestLevel`, `MinLevel`, `QuestSortID`, `QuestInfoID`,
    `RewardXPDifficulty`, `RewardMoney`, `Flags`, `RewardChoiceItemID1`, `RewardChoiceItemQuantity1`,
    `RewardChoiceItemID2`, `RewardChoiceItemQuantity2`, `RewardChoiceItemID3`, `RewardChoiceItemQuantity3`,
    `RewardChoiceItemID4`, `RewardChoiceItemQuantity4`, `AllowableRaces`, `LogTitle`, `LogDescription`,
    `QuestDescription`, `AreaDescription`, `QuestCompletionLog`, `RequiredNpcOrGo1`, `RequiredNpcOrGo2`,
    `RequiredNpcOrGo3`, `RequiredNpcOrGo4`, `RequiredNpcOrGoCount1`, `RequiredNpcOrGoCount2`, `RequiredNpcOrGoCount3`,
    `RequiredNpcOrGoCount4`, `ObjectiveText1`, `ObjectiveText2`, `ObjectiveText3`, `ObjectiveText4`,
    `VerifiedBuild`) VALUES
(90126, 2, 50, 45, 1417, 81, 7, 0, 8, 77471, 1, 77472, 1, 77473, 1, 77474, 1, 0,
    'The Dreamers'' Watch',
    'Slay Dreamscythe, Weaver, Morphaz and Hazzas on the upper ring of the Sunken Temple.',
    'Green dragons keep watch over the temple''s upper ring. They were sent to guard Hakkar''s prison, but the Nightmare found them in their long sleep, and now they guard it against anyone who comes near.$B$BThey will not wake from it. End their watch, $N: Dreamscythe, Weaver, Morphaz and Hazzas. Then come back to me.',
    '',
    'Return to Jin''zakk at the entrance of the Sunken Temple.',
    5721, 5720, 5719, 5722, 1, 1, 1, 1, '', '', '', '', 0)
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

-- The reward items of 90126 exist (the fail-closed name guard): without them the new quest's choice is cleared, never
-- left pointing at another item.
UPDATE `quest_template` SET `RewardChoiceItemID1` = 0, `RewardChoiceItemQuantity1` = 0, `RewardChoiceItemID2` = 0,
    `RewardChoiceItemQuantity2` = 0, `RewardChoiceItemID3` = 0, `RewardChoiceItemQuantity3` = 0,
    `RewardChoiceItemID4` = 0, `RewardChoiceItemQuantity4` = 0
    WHERE `ID` = 90126 AND NOT (
    EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77471 AND `name` = 'Watcher''s Scale Band')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77472 AND `name` = 'Dreamwarden''s Wraps')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77473 AND `name` = 'Talon of the Green Flight')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 77474 AND `name` = 'Drape of the Emerald Watch'));

DELETE FROM `quest_template_addon` WHERE `ID` = 90126;
INSERT INTO `quest_template_addon` (`ID`, `SpecialFlags`) VALUES
(90126, 0);

DELETE FROM `quest_request_items` WHERE `ID` = 90126;
INSERT INTO `quest_request_items` (`ID`, `EmoteOnComplete`, `EmoteOnIncomplete`, `CompletionText`, `VerifiedBuild`)
    VALUES
(90126, 1, 1, 'Do the dragons still keep their watch, $N?', 0);

DELETE FROM `quest_offer_reward` WHERE `ID` = 90126;
INSERT INTO `quest_offer_reward` (`ID`, `Emote1`, `RewardText`, `VerifiedBuild`) VALUES
(90126, 2, 'Then the ring is quiet at last. I take no joy in it; they were guardians once.$B$BChoose one of these, $N. You have earned it.', 0);

-- ---------------------------------------------------------------------------------------------------------------------
-- The entrance NPC: 302220 Jin'zakk, Atal'ai Exile (decision 68, Build spec gap 16)
-- ---------------------------------------------------------------------------------------------------------------------

-- At the designer's point (map 109, in game 2026-12-15; z is the floor), normal only (spawnMask 1, rule 159; the world
-- file's `normal_only_creatures`), respawn 300. Measured for the record (the STAGE-Q report): 9.4 yd from the Finder
-- arrival and the zone-in (-319.24, 99.9, -131.85); the nearest kept hostile spawn the Unliving Atal'ai 33645 at
-- 44.3 yd on the same floor; the nearest patrol segment the Spawn of Hakkar's path 336210 at 48.9 yd (the statue
-- level, 17 yd below). The 25 values match the live `creature` columns.
DELETE FROM `creature` WHERE `guid` = 3022200 AND `id` = 302220;
INSERT INTO `creature` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `equipment_id`,
    `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `wander_distance`, `currentwaypoint`,
    `curhealth`, `curmana`, `MovementType`, `npcflag`, `unit_flags`, `dynamicflags`, `ScriptName`, `VerifiedBuild`,
    `CreateObject`, `Comment`) VALUES
(3022200, 302220, 109, 0, 0, 1, 1, 0, -323.8841, 91.74792, -131.85, 1.37057, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,
    'Sunken Temple Q: Jin''zakk, the entrance quest giver');

-- Starters (the walkthrough's Dungeon quests table): every dungeon quest but 3447 (the Altar's, above) and 3373 (the
-- Shade's drop). The stock givers keep their rows.
DELETE FROM `creature_queststarter` WHERE `id` = 302220;
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES
(302220, 1445),
(302220, 1446),
(302220, 1475),
(302220, 3446),
(302220, 4143),
(302220, 90126);

-- Enders: every quest he gives but 3446 (the Altar ends it). Jin'zakk is faction 35, friendly to both factions (check
-- 1); the stock enders keep their rows (Fel'zerul in Stonard and Brohann in Stormwind are each hostile to one side, so
-- he doubles them). The Altar and the Idol are faction 35, the font and the tablets faction 0 (live).
DELETE FROM `creature_questender` WHERE `id` = 302220;
INSERT INTO `creature_questender` (`id`, `quest`) VALUES
(302220, 1445),
(302220, 1446),
(302220, 1475),
(302220, 4143),
(302220, 90126);
