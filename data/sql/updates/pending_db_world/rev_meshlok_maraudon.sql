-- Maraudon build WP-D4, Meshlok the Harvester 12237, the 15% rare
-- (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D4, s7 #5 A, #13 A; build spec
-- docs/dungeons/maraudon-rework.md "Meshlok the Harvester (rare)"). His C++ is
-- modules/mod-dungeon-bosses src/Maraudon/boss_meshlok_rework.cpp; his binding (ScriptName, AIName '', health,
-- immunity 1979), his spells 222510-222520 and the Bog Pod 302054 are apps/dbc-tools source/npcs/maraudon/meshlok.py.
-- S0's rev (rev_skeleton_maraudon.sql) already moved his spawn to ruling 5's point, dropped his path and his stock
-- 85% despawn row 0. No spawn is inserted, moved or deleted here: his neighbors (Cavern Lurker guid 54641 at 16 yd,
-- Cavern Shambler guid 160507 patrolling 13-29 yd off) stay as trash the group and the bot clear take first.

-- His immunity set (s7 #5 A, the kick table): the stock -231 (-229 + Nature school) plus STUN (MECHANIC_STUN 12, bit
-- 0x1000), as 1972 is -229 + STUN. 1979 is free (live max 1978, SELECT 2026-12-17; no pending SQL names 1979).
-- MechanicsMask 1217817766 + 4096; 9 columns (live).
DELETE FROM `creature_immunities` WHERE `ID` = 1979;
INSERT INTO `creature_immunities` (`ID`, `SchoolMask`, `DispelTypeMask`, `MechanicsMask`, `Effects`, `Auras`,
    `ImmuneAoE`, `ImmuneChain`, `Comment`) VALUES
(1979, 8, 0, 1217821862, '', '', 0, 0, 'Maraudon Meshlok: -231 + STUN, school=0x8(NATURE), mech=0x244B3E53');

-- His other stock SmartAI rows (rule 135; SELECT 2026-12-17: rows 1 and 2 left after S0's row 0): Strike 13446 every
-- 5-7 s (the C++ keeps it) and War Stomp 15593 (the C++ replaces it with 222518, no stun). Inert under the C++ binding;
-- deleted so nothing reads them again. No action list, no condition names them.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 12237 AND `id` IN (1, 2);

-- His texts (rule 99: boss emotes, type 41; he had none). Rendered by source/npcs/maraudon/_common.py
-- creature_text_sql(12237, meshlok.TEXTS, meshlok.TEXT_COMMENT); lib/test_mara_meshlok.py checks they agree.
DELETE FROM `creature_text` WHERE `CreatureID` = 12237 AND `GroupID` IN (0, 1, 2);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12237, 0, 0, '%s scatters seed. Carry it away from him!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Meshlok the Harvester (Maraudon build D4)'),
(12237, 1, 0, '%s lumbers toward a ripe pod.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Meshlok the Harvester (Maraudon build D4)'),
(12237, 2, 0, '%s devours a pod sprouting at his feet.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Meshlok the Harvester (Maraudon build D4)');
