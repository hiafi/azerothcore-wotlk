-- Maraudon build WP-D8, Tinkerer Gizlock 13601 (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D8; build
-- spec docs/dungeons/maraudon-rework.md "Tinkerer Gizlock"). His C++ is modules/mod-dungeon-bosses
-- src/Maraudon/boss_tinkerer_gizlock_rework.cpp; his binding, his spells 222760-222775 and the helpers 302084 (the
-- Hypertech Mine's look) and 302085 (the Bomb's blast stalker) are apps/dbc-tools
-- source/npcs/maraudon/tinkerer_gizlock.py. S0's rev (rev_skeleton_maraudon.sql) already moved his spawn 56538 and hid
-- the four Diemetradons. No spawn is inserted, moved or deleted here.

-- His stock SmartAI rows (rule 135; SELECT 2026-12-17: 0 the aggro yell, 1 Shoot 16100, 2 Bomb 9143, 3 Flash Bomb
-- 29419, 4 Goblin Dragon Gun 21833). Inert under the C++ binding (AIName ''); the C++ keeps the yell and Shoot and
-- replaces the rest. Deleted so nothing reads them again. No action list, no condition names them.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 13601 AND `id` IN (0, 1, 2, 3, 4);

-- His texts (rule 99: a yell type 14 and boss emotes type 41). Group 0 is his stock aggro yell (BroadcastTextId 8852),
-- kept as it is. Rendered by source/npcs/maraudon/_common.py creature_text_sql(13601, tinkerer_gizlock.TEXTS,
-- tinkerer_gizlock.TEXT_COMMENT); lib/test_mara_gizlock.py checks they agree.
DELETE FROM `creature_text` WHERE `CreatureID` = 13601 AND `GroupID` IN (1, 2, 3);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(13601, 1, 0, 'Hey! That one was MINE!', 14, 0, 100, 0, 0, 0, 0, 0, 'Tinkerer Gizlock (Maraudon build D8)'),
(13601, 2, 0, '%s fires up the Goblin Dragon Gun!', 41, 0, 100, 0, 0, 0, 0, 0, 'Tinkerer Gizlock (Maraudon build D8)'),
(13601, 3, 0, '%s points at $n. "Mine!"', 41, 0, 100, 0, 0, 0, 0, 0, 'Tinkerer Gizlock (Maraudon build D8)');
