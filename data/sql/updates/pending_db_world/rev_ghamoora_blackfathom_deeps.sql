-- Blackfathom Deeps build D2: Ghamoo-ra (4887), the giant turtle on his island
-- (.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.5 D2 digest; build spec
-- docs/dungeons/blackfathom-deeps-rework.md "Ghamoo-ra"). His binding, BaseAttackTime, model scale, spells
-- 221060-221072 and the helpers 301926-301928 are apps/dbc-tools rows (source/npcs/blackfathom_deeps/ghamoora.py); the
-- S0 rev drops his stock SmartAI (Trample 5568); the fight is modules/mod-dungeon-bosses
-- src/BlackfathomDeeps/boss_ghamoora_rework.cpp. Live rows read with SELECT on 2026-12-11: no stock creature_text for
-- 4887 (13 columns). The texts are DT ghamoora.py TEXTS rendered by _common.creature_text_sql (whitespace aside).

-- The Spout and Water Orb emotes (GhamooraLogic.h TEXT_SPOUT, TEXT_ORB; S Build spec "Text").
DELETE FROM `creature_text` WHERE `CreatureID` = 4887 AND `GroupID` IN (0, 1);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(4887, 0, 0, '%s pulls into his shell and begins to turn!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ghamoo-ra (Blackfathom Deeps build D2)'),
(4887, 1, 0, '%s spits a water orb at $n!', 41, 0, 100, 0, 0, 0, 0, 0, 'Ghamoo-ra (Blackfathom Deeps build D2)');
