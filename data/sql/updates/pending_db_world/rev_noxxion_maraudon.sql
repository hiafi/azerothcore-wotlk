-- Maraudon build WP-D1, Noxxion 13282 (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D1; build spec
-- docs/dungeons/maraudon-rework.md "Noxxion"). His C++ is modules/mod-dungeon-bosses
-- src/Maraudon/boss_noxxion_rework.cpp (with npc_noxxion_spawn); his binding, the Spawn 13456's binding, his spells
-- 222300-222307 and the Slime Puddle 302030 are apps/dbc-tools source/npcs/maraudon/noxxion.py. S0's rev
-- (rev_skeleton_maraudon.sql) already dropped his stock rows 2 to 11 (the split, the Spewer, the instance write). No
-- spawn is inserted, moved or deleted here.

-- His last stock SmartAI rows (S0 Q4 left them to D1; SELECT 2026-12-17): Toxic Volley 21687 and Uppercut 10966 on
-- their in-combat timers. Inert under the C++ binding (the C++ keeps both timers); deleted so nothing reads them again.
-- No action list, no condition names them.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 13282 AND `id` IN (0, 1);

-- The Spawn's one stock row (its death bumping the counter of the stock split, gone with S0's rev). Inert under
-- npc_noxxion_spawn (AIName ''); deleted.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 13456 AND `id` = 0;

-- His texts (rule 99: boss emotes, type 41; he had none). Rendered by source/npcs/maraudon/_common.py
-- creature_text_sql(13282, noxxion.TEXTS, noxxion.TEXT_COMMENT); lib/test_mara_noxxion.py checks they agree.
DELETE FROM `creature_text` WHERE `CreatureID` = 13282 AND `GroupID` IN (0, 1, 2);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(13282, 0, 0, '%s swells and begins to come apart!', 41, 0, 100, 0, 0, 0, 0, 0, 'Noxxion (Maraudon build D1)'),
(13282, 1, 0, '%s draws a piece of himself back in.', 41, 0, 100, 0, 0, 0, 0, 0, 'Noxxion (Maraudon build D1)'),
(13282, 2, 0, '%s''s spilled slime begins to stir.', 41, 0, 100, 0, 0, 0, 0, 0, 'Noxxion (Maraudon build D1)');
