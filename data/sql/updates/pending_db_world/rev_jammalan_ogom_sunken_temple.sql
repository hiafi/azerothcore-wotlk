-- Sunken Temple build WP-D4, Jammal'an the Prophet 5710 and Ogom the Wretched 5711
-- (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D4; build spec
-- docs/dungeons/sunken-temple-rework.md S:926-1117). Their bindings (ScriptNames boss_jammalan_rework and
-- boss_ogom_rework, AIName '', health, immunity 1981) and their new spells (223860-223887) are dbc-tools rows
-- (source/npcs/sunken_temple/jammalan_ogom.py); this rev carries what dbc-tools does not write. Both stay at their
-- stock spawns (39737, 39827): no spawn moves, no hides.

-- Their stock SmartAI rows go (rule 151): the rework script carries the fight. Jammal'an 0 to 14 (Earthgrab 8376,
-- Flamestrike 12468, Healing Wave 12492, Hex 12479 and its link, the says, the call for help, the death's aura
-- removal and instance data 11, the Green Channeling 13540 on respawn and home, the out-of-combat unit flag clear);
-- Ogom 0 to 3 (Shadow Bolt 12471, Shadow Word: Pain 11639, Curse of Weakness 12493, the unit flag clear). Their two
-- conditions (type 22: Jammal'an row 15 and Ogom row 4, GetData(11) == 6) go with them. No guid row, no action list
-- (SELECT 2026-12-19).
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5710 AND `id` BETWEEN 0 AND 14;
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5711 AND `id` BETWEEN 0 AND 3;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 15 AND `SourceEntry` = 5710 AND
    `SourceId` = 0;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 4 AND `SourceEntry` = 5711 AND
    `SourceId` = 0;

-- Their texts (rendered by _common.creature_text_sql from jammalan_ogom.py JAMMALAN_TEXTS / OGOM_TEXTS;
-- boss_jammalan_ogom_rework.cpp JammalanTexts / OgomTexts). Jammal'an's stock groups 0 to 4 are replaced: 0 the aggro
-- and a player's death, 1 "Join us!" (moved from the Hex to Draining...), 2 the Draining emote, 3 the Mass Penance
-- emote, 4 the 10% yell; the forcefield's "The shield be down!" goes with the forcefield. Ogom had none: 0 the Eating
-- emote, 1 its yell, 2 the Divine Storm emote, 3 his death as the survivor.
DELETE FROM `creature_text` WHERE `CreatureID` = 5710 AND `GroupID` IN (0, 1, 2, 3, 4);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(5710, 0, 0, 'The Soulflayer comes!', 14, 0, 100, 0, 0, 0, 0, 0, 'Jammal''an the Prophet (Sunken Temple build D4)'),
(5710, 1, 0, 'Join us!', 14, 0, 100, 0, 0, 0, 0, 0, 'Jammal''an the Prophet (Sunken Temple build D4)'),
(5710, 2, 0, '%s tears the soul from Ogom''s body!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Jammal''an the Prophet (Sunken Temple build D4)'),
(5710, 3, 0, '%s begins a Mass Penance!', 41, 0, 100, 0, 0, 0, 0, 0, 'Jammal''an the Prophet (Sunken Temple build D4)'),
(5710, 4, 0, 'Hakkar shall live again!', 14, 0, 100, 0, 0, 0, 0, 0, 'Jammal''an the Prophet (Sunken Temple build D4)');

DELETE FROM `creature_text` WHERE `CreatureID` = 5711 AND `GroupID` IN (0, 1, 2, 3);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(5711, 0, 0, '%s falls upon the Prophet''s body and begins to eat!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ogom the Wretched (Sunken Temple build D4)'),
(5711, 1, 0, 'His light... mine now. Mine!', 14, 0, 100, 0, 0, 0, 0, 0, 'Ogom the Wretched (Sunken Temple build D4)'),
(5711, 2, 0, '%s raises a Divine Storm!', 41, 0, 100, 0, 0, 0, 0, 0, 'Ogom the Wretched (Sunken Temple build D4)'),
(5711, 3, 0, 'Still... hungry...', 14, 0, 100, 0, 0, 0, 0, 0, 'Ogom the Wretched (Sunken Temple build D4)');
