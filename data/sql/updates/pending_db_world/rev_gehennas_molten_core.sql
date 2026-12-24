-- Molten Core build D3: Gehennas (12259) and his two Flamewakers (11661)
-- (docs/dungeons/molten-core-gehennas-rework.md). Spells 225080-225093 and the script bindings are apps/dbc-tools rows
-- (source/npcs/molten_core/gehennas.py). Live rows read with SELECT on 2026-12-23: no creature_text for either entry,
-- three smart_scripts rows for 11661, no conditions on them.

-- His lines (heroic). lib/test_mcore_gehennas.py renders the same text.
DELETE FROM `creature_text` WHERE `CreatureID` = 12259 AND `GroupID` IN (0, 1, 2);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12259, 0, 0, '%s begins to wither the raid''s life!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D3: Gehennas'),
(12259, 1, 0, '%s releases his curse!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D3: Gehennas'),
(12259, 2, 0, '%s begins to gather the dark!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D3: Gehennas');

-- The Flamewakers' SmartAI (Strike, Fist of Ragnaros, Sunder Armor) gives way to npc_mcore_flamewaker. Both spawns of
-- the entry (56738, 56739) are his.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 11661 AND `source_type` = 0;
