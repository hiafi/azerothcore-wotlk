-- Dire Maul build WP-D7: Magister Kalendris (11487), West (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md
-- s3.5 D7 digest; build spec docs/dungeons/dire-maul-2-west.md "Magister Kalendris"). His template binding, health
-- and spells, and the heroic Shade (301670, summoned by the script), are apps/dbc-tools rows (source/npcs/dire_maul/
-- magister_kalendris.py); the fight is modules/mod-dungeon-bosses src/DireMaul/boss_magister_kalendris_rework.cpp.
-- Live rows read with SELECT on 2026-12-07.

-- His stock SmartAI goes (the script replaces it): rows 0-6 (Shadowform, Mind Blast, Mind Flay, Shadow Word: Pain,
-- Dominate Mind (ruling 45: removed), the aura trap on death, Dark Channeling out of combat). The script keeps the
-- last two: his death deactivates GO 185579 under him, and he channels Dark Channeling 21157 10 s out of combat.
-- No conditions reference these rows.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 11487 AND `source_type` = 0 AND `id` BETWEEN 0 AND 6;

-- His lines (no stock rows; SP "Text", hub ruling 130).
DELETE FROM `creature_text` WHERE `CreatureID` = 11487;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(11487, 0, 0, 'You trespass on the Prince''s work. The shadow will have you.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Magister Kalendris - aggro'),
(11487, 1, 0, 'Darkness, take me.', 14, 0, 100, 0, 0, 0, 0, 0, 'Magister Kalendris - MK1 into Shadowform'),
(11487, 2, 0, 'Enough. Let me mend.', 14, 0, 100, 0, 0, 0, 0, 0, 'Magister Kalendris - MK1 into the Magister'),
(11487, 3, 0, 'So much pain among you. Let me add to it.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Magister Kalendris - MK5 Mind Blast at 3 Pains or more'),
(11487, 4, 0, 'Why choose? Shade, to my side!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Magister Kalendris - MK8 the split (heroic)'),
(11487, 5, 0, 'The channel... is broken...', 14, 0, 100, 0, 0, 0, 0, 0, 'Magister Kalendris - death');
