-- Dire Maul build, the stock quest changes WP (Q; .agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md 4.Q and
-- section 7 #35 A; spec: the Dungeon quests section of docs/dungeons/dire-maul-rework.md, hub ruling 119 and ruling
-- 130, and docs/dungeons/boss-rework-systems.md section 14). No new quest (nothing in 90100-90199), no entrance NPC and
-- no new creature: Dire Maul is a level 55 to 60 dungeon past the leveling path, so only stock quests change. The four
-- new reward items are apps/dbc-tools source/items/dire_maul_x_quest_rewards.py (the item_template, item_dbc and
-- Item.dbc rows are the deploy's write run; this file is named so it sorts after every `rev_<digits>.sql`). The reward
-- items are set by id, never looked up by name (Ragefire Chasm R-Q-m1): the ids are the ones the write run mints for
-- the `dmaulq_*` keys of apps/dbc-tools/source/items/item_ids.lock (76117-76120 at the time of writing: generate.py
-- --check says so), and apps/dbc-tools/lib/test_dire_maul_quest_rewards.py pins them against the lock once the write
-- run has minted them (the deploy gate: run it between the write run and db-import, with DMAULQ_REQUIRE_MINTED=1). The
-- reward UPDATE also carries a fail-closed name guard: it applies only when item_template.entry N already has the
-- expected name, so a shifted id leaves the quests unchanged instead of paying another item. The guard is a check, not
-- a lookup: the id is still a literal.
--
-- What is not in this file, on purpose:
--  * Free Knot! (5525, 7429) and the Ogre Suit quests (5518, 5519): Knot Thimblejack's quest giver flag is held off by
--    the instance until Guard Slip'kik's slot is DONE (a yield or a death), so neither can be taken or handed in
--    before. A `conditions` row cannot do this: 7429 is repeatable and a condition does not stop a turn-in.
--  * A Broken Trap (1193): the smart_scripts row that stopped freezing Slip'kik is rev_guard_slipkik_dire_maul.sql;
--    its text says nothing of a freeze, so it stays as it is.
--  * The Gordok Taste Test (5528): Stomper Kreeg still starts and ends it; a yield gives his template npcflags back
--    (quest giver included) where he stands before the throne.
--  * The Madness Within (7461), the Treasure of the Shen'dralar (7462, 7877), Pusillin (7441), the class quests: stock.

-- XP difficulty (RewardXPDifficulty N reads questxp_dbc Difficulty_(N+1)): Lethtendris's Web, the East capstone,
-- 7 -> 9: 300% of a normal quest. Both stay Alliance (7488) and Horde (7489), with their chain, giver, ender and
-- reputation.
UPDATE `quest_template` SET `RewardXPDifficulty` = 9 WHERE `ID` IN (7488, 7489) AND `RewardXPDifficulty` = 7;

-- The Web's epic choice (ruling 130, item level 60) in place of the single fixed Lorespinner: Lorespinner (18491,
-- stock, epic through apps/dbc-tools source/items/dire_maul_x_quest_rewards.py), Weaver's Slippers, Webbreaker
-- Bulwark, Webcutter and Strand of the Web. The fixed reward slot is cleared and the six choice slots are guarded
-- free; the money (17000) stays. Each new item is guarded on its expected name (EXISTS: a shifted id changes nothing).
UPDATE `quest_template` SET
    `RewardItem1` = 0,
    `RewardAmount1` = 0,
    `RewardChoiceItemID1` = 18491,
    `RewardChoiceItemQuantity1` = 1,
    `RewardChoiceItemID2` = 76117,
    `RewardChoiceItemQuantity2` = 1,
    `RewardChoiceItemID3` = 76118,
    `RewardChoiceItemQuantity3` = 1,
    `RewardChoiceItemID4` = 76119,
    `RewardChoiceItemQuantity4` = 1,
    `RewardChoiceItemID5` = 76120,
    `RewardChoiceItemQuantity5` = 1
    WHERE `ID` IN (7488, 7489) AND `RewardItem1` = 18491 AND `RewardAmount1` = 1
    AND `RewardChoiceItemID1` = 0 AND `RewardChoiceItemID2` = 0 AND `RewardChoiceItemID3` = 0
    AND `RewardChoiceItemID4` = 0 AND `RewardChoiceItemID5` = 0 AND `RewardChoiceItemID6` = 0
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 18491 AND `name` = 'Lorespinner')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76117 AND `name` = 'Weaver''s Slippers')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76118 AND `name` = 'Webbreaker Bulwark')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76119 AND `name` = 'Webcutter')
    AND EXISTS (SELECT 1 FROM `item_template` WHERE `entry` = 76120 AND `name` = 'Strand of the Web');

-- Unfinished Gordok Business (1318, 7703): Captain Kromcrush now lives only if he yielded (in stock he could be skipped
-- and so was always alive), so Cho'Rush the Observer, who always survives, becomes a second giver and ender. The
-- quest giver flag: Cho'Rush's template npcflag 1 (gossip) becomes 3 (gossip and quests). His template 45 is faction 38
-- (hostile to every player, and a hostile unit offers and takes no quest) until the King's death turns him friendly
-- (faction 35, the King's script), so the flag is live exactly once the King is dead; the Ogre Suit's Force Reaction is
-- for faction 829 (Kromcrush's template 1374), not 38 (Cho'Rush's template 45). The Gauntlet of Gordok Might stays in
-- the Prince's chest in West (a second wing run, as in stock), and Kromcrush keeps his own rows.
UPDATE `creature_template` SET `npcflag` = 3 WHERE `entry` = 14324 AND `npcflag` = 1;

DELETE FROM `creature_queststarter` WHERE `id` = 14324 AND `quest` IN (1318, 7703);
INSERT INTO `creature_queststarter` (`id`, `quest`) VALUES
(14324, 1318),
(14324, 7703);

DELETE FROM `creature_questender` WHERE `id` = 14324 AND `quest` IN (1318, 7703);
INSERT INTO `creature_questender` (`id`, `quest`) VALUES
(14324, 1318),
(14324, 7703);
