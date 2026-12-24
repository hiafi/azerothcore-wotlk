-- Molten Core build D7: Sulfuron Harbinger's texts and his standards' spell clicks
-- (docs/dungeons/molten-core-sulfuron-harbinger-rework.md; .agents/plans/molten-core-build/
-- molten-core-build.HANDOFF.md s3.5, s3.7). The bindings, the creatures 302320-302323 and the spells 225400-225424 are
-- apps/dbc-tools rows (source/npcs/molten_core/sulfuron.py). Live rows read with SELECT on 2026-12-23: 12098 and 11662
-- have no creature_text and no smart_scripts, npc_spellclick_spells has four columns.

-- The five raid emotes (type 41, TextRange 3). He says nothing at the pull or at his death, as stock.
DELETE FROM `creature_text` WHERE `CreatureID` = 12098 AND `GroupID` IN (0, 1, 2, 3, 4);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12098, 0, 0, '%s begins to hurl a flaming spear!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D7 Sulfuron Harbinger'),
(12098, 1, 0, '%s begins to raise his spear!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D7 Sulfuron Harbinger'),
(12098, 2, 0, '%s begins to rally the flamewakers!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D7 Sulfuron Harbinger'),
(12098, 3, 0, '%s begins to turn on his own guard!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D7 Sulfuron Harbinger'),
(12098, 4, 0, '%s begins to shake the spears loose!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D7 Sulfuron Harbinger');

-- The clicker casts Pull the Spear (225403) at the standard (cast_flags 1: the clicker casts, at the clicked unit;
-- user_type 0: any player). The kit sets the spellclick flag only while the standard can be pulled.
DELETE FROM `npc_spellclick_spells` WHERE `npc_entry` IN (302320, 302321, 302322);
INSERT INTO `npc_spellclick_spells` (`npc_entry`, `spell_id`, `cast_flags`, `user_type`) VALUES
(302320, 225403, 1, 0),
(302321, 225403, 1, 0),
(302322, 225403, 1, 0);
