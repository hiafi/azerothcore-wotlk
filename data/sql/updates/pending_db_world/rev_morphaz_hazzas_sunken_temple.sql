-- Sunken Temple build WP-D3, Morphaz 5719 and Hazzas 5722
-- (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D3; build spec
-- docs/dungeons/sunken-temple-rework.md S:757-925). Their bindings (ScriptNames
-- boss_morphaz_rework and boss_hazzas_rework, AIName '', health, immunity -325) and their new spells and creature
-- (223760-223776, 302135) are dbc-tools rows (source/npcs/sunken_temple/morphaz_hazzas.py); this rev carries what
-- dbc-tools does not write. The S0 rev moves spawns 33657 and 33658 to the ring in phase 1 and drops their path and
-- formation; no spawn moves here. Morphaz's dream phase (2) and dream body are set by his script at every reset, not
-- here (rule 159: the spawn row stays phase 1, so his corpse returns to it, rule 150).

-- Their stock SmartAI rows 0 to 2 each (in combat Wing Flap 12882 and Acid Breath 12884; the call for help on aggro)
-- go (rule 151): the rework scripts carry the fight. No guid rows, no action lists, no conditions (SELECT 2026-12-19).
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5719 AND `id` BETWEEN 0 AND 2;
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5722 AND `id` BETWEEN 0 AND 2;

-- Hazzas's texts (no stock text; rendered by _common.creature_text_sql from morphaz_hazzas.py TEXTS_HAZZAS;
-- MorphazHazzasLogic.h MorphazHazzasTexts): 0 the aggro yell, 1 the Lucid Dreaming yell, 2 its emote, 3 the death
-- yell. The script sends every line map-wide (TEXT_RANGE_MAP): the pair talks across both worlds.
DELETE FROM `creature_text` WHERE `CreatureID` = 5722 AND `GroupID` IN (0, 1, 2, 3);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(5722, 0, 0, 'You should not be awake.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Morphaz and Hazzas (Sunken Temple build D3)'),
(5722, 1, 0, 'Sleep. The Dreamer wills it.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Morphaz and Hazzas (Sunken Temple build D3)'),
(5722, 2, 0, '%s sings you to sleep. Stand in fire to stay awake!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Morphaz and Hazzas (Sunken Temple build D3)'),
(5722, 3, 0, 'The Dreamer... will remember you...', 14, 0, 100, 0, 0, 0, 0, 0,
    'Morphaz and Hazzas (Sunken Temple build D3)');

-- Morphaz's texts (no stock text; TEXTS_MORPHAZ): 0 the Eternal Slumber emote, 1 the shell broken, 2 the Slumber
-- finished.
DELETE FROM `creature_text` WHERE `CreatureID` = 5719 AND `GroupID` IN (0, 1, 2);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(5719, 0, 0, '%s begins Eternal Slumber. Break his shell!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Morphaz and Hazzas (Sunken Temple build D3)'),
(5719, 1, 0, 'No! This dream is not yours!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Morphaz and Hazzas (Sunken Temple build D3)'),
(5719, 2, 0, 'Sleep, and do not wake.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Morphaz and Hazzas (Sunken Temple build D3)');
