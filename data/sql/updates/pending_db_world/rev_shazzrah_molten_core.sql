-- Molten Core build D5: Shazzrah's texts and his portals' spell click
-- (docs/dungeons/molten-core-shazzrah-rework.md; .agents/plans/molten-core-build/molten-core-build.HANDOFF.md s3.5,
-- s3.7). The binding, the creatures 302295 and 302296 and the spells 225240-225258 are apps/dbc-tools rows
-- (source/npcs/molten_core/shazzrah.py). Live rows read with SELECT on 2026-12-23: 12264 has no creature_text and no
-- smart_scripts, 302295 no npc_spellclick_spells row, and that table has four columns.

-- The six raid emotes (type 41, TextRange 3). He says nothing at the pull or at his death, as stock.
DELETE FROM `creature_text` WHERE `CreatureID` = 12264 AND `GroupID` IN (0, 1, 2, 3, 4, 5);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12264, 0, 0, '%s begins to gather the room''s arcane power!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D5 Shazzrah'),
(12264, 1, 0, '%s begins to pour a stream of missiles into a gate!',
    41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D5 Shazzrah'),
(12264, 2, 0, '%s begins to hurl an orb into a gate!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D5 Shazzrah'),
(12264, 3, 0, '%s begins to step through a gate!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D5 Shazzrah'),
(12264, 4, 0, '%s begins to ward off every spell!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D5 Shazzrah'),
(12264, 5, 0, '%s begins to swing the stream to the other gate!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D5 Shazzrah');

-- A click on a portal: the clicker casts Enter the Portal (225256) at it (cast_flags 1; user_type 0: any player). The
-- script sets the spellclick flag only while the portal leads somewhere.
DELETE FROM `npc_spellclick_spells` WHERE `npc_entry` = 302295;
INSERT INTO `npc_spellclick_spells` (`npc_entry`, `spell_id`, `cast_flags`, `user_type`) VALUES
(302295, 225256, 1, 0);
