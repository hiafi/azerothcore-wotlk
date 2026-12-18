-- Maraudon build WP-D6, Rotgrip 13596 (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D6; build spec
-- docs/dungeons/maraudon-rework.md "Rotgrip"). His C++ is modules/mod-dungeon-bosses
-- src/Maraudon/boss_rotgrip_rework.cpp (with npc_young_rotjaw); his binding, his spells 222620-222632, the slick's look
-- 302070 and the Young Rotjaw 302071 are apps/dbc-tools source/npcs/maraudon/rotgrip.py. S0's rev
-- (rev_skeleton_maraudon.sql) already moved his spawn 89002 to ruling 3's point and dropped his path. No spawn is
-- inserted, moved or deleted here.

-- His stock SmartAI rows (rule 135; SELECT 2026-12-17): Puncture 21911 on reset (the bleed proc aura) and Fatal Bite
-- 16495 on a target at 0-20% health. Inert under the C++ binding (AIName ''); the C++ replaces both. No action list,
-- no condition names them.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 13596 AND `id` IN (0, 1);

-- His texts (rule 99: boss emotes, type 41; he had none). Rendered by source/npcs/maraudon/_common.py
-- creature_text_sql(13596, rotgrip.TEXTS, rotgrip.TEXT_COMMENT); lib/test_mara_rotgrip.py checks they agree.
DELETE FROM `creature_text` WHERE `CreatureID` = 13596 AND `GroupID` IN (0, 1, 2, 3);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(13596, 0, 0, '%s tastes the water and turns toward you.', 41, 0, 100, 0, 0, 0, 0, 0, 'Rotgrip (Maraudon build D6)'),
(13596, 1, 0, '%s turns on the bloodiest.', 41, 0, 100, 0, 0, 0, 0, 0, 'Rotgrip (Maraudon build D6)'),
(13596, 2, 0, '%s smells the dying. Heal them!', 41, 0, 100, 0, 0, 0, 0, 0, 'Rotgrip (Maraudon build D6)'),
(13596, 3, 0, '%s''s blood is calling more of them.', 41, 0, 100, 0, 0, 0, 0, 0, 'Rotgrip (Maraudon build D6)');
