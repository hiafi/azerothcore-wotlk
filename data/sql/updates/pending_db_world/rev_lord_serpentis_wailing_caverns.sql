-- Wailing Caverns build WP-D7: Lord Serpentis (3673) and the Stable, the south section (.agents/plans/
-- wailing-caverns-build/wailing-caverns-build.HANDOFF.md s3.5 D7 digest, s3.3, s7 #8 A; build spec
-- docs/dungeons/wailing-caverns-rework.md "Lord Serpentis", Lines). His binding, spells, pets and twins are
-- apps/dbc-tools rows (source/npcs/wailing_caverns/lord_serpentis.py); the fight is modules/mod-dungeon-bosses
-- src/WailingCaverns/boss_lord_serpentis_rework.cpp. His stock SmartAI (rows 0-4) is dropped by the skeleton's rev
-- (rev_skeleton_wailing_caverns.sql). Live rows read with SELECT on 2026-12-08: creature_text 3673 has groups 0 and 1
-- (the same stock yell; 0 is the instance's at Cobrahn's death, 1 his aggro, both kept); creature_template
-- 301790-301804 and npc_spellclick_spells for them are free.

-- His new lines (SerpentisLogic.h SerpentisTexts; groups 0 and 1 stay the stock yell).
DELETE FROM `creature_text` WHERE `CreatureID` = 3673 AND `GroupID` BETWEEN 2 AND 7;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(3673, 2, 0, '%s points at $n. Kill!', 41, 0, 100, 0, 0, 0, 0, 0, 'Lord Serpentis - LS2 Kill Command (emote)'),
(3673, 3, 0, 'Ripclaw! To your king!', 14, 0, 100, 0, 0, 0, 0, 0, 'Lord Serpentis - LS1 calling Ripclaw (70%)'),
(3673, 4, 0, 'Old Coil! To your king!', 14, 0, 100, 0, 0, 0, 0, 0, 'Lord Serpentis - LS1 calling Old Coil (40%)'),
(3673, 5, 0, '%s opens a door into the dream. His beasts prowl there.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Lord Serpentis - LS3 Druid''s Slumber (emote)'),
(3673, 6, 0, 'Nobody calms the beasts. They go feral!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Lord Serpentis - LS3 the pets go feral (emote)'),
(3673, 7, 0, 'A king... does not...', 14, 0, 100, 0, 0, 0, 0, 0, 'Lord Serpentis - death');

-- The pets' soothe emote (SerpentisLogic.h EMOTE_PET_SOOTHED, group 0 of each pet).
DELETE FROM `creature_text` WHERE `CreatureID` BETWEEN 301790 AND 301792 AND `GroupID` = 0;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(301790, 0, 0, '%s curls up and sleeps.', 41, 0, 100, 0, 0, 0, 0, 0, 'Zephyra - LS3 soothed (emote)'),
(301791, 0, 0, '%s curls up and sleeps.', 41, 0, 100, 0, 0, 0, 0, 0, 'Ripclaw - LS3 soothed (emote)'),
(301792, 0, 0, '%s curls up and sleeps.', 41, 0, 100, 0, 0, 0, 0, 0, 'Old Coil - LS3 soothed (emote)');

-- Soothe the Beast (s10 #8 A, KT-WC's click job): a click on a pet's dream twin makes the clicker cast KT-WC's 219446
-- at it (cast_flags 1: the clicker casts, at the twin; user_type 0: any player). The kit sets the twin's spellclick
-- flag only while its job is open.
DELETE FROM `npc_spellclick_spells` WHERE `npc_entry` BETWEEN 301793 AND 301795;
INSERT INTO `npc_spellclick_spells` (`npc_entry`, `spell_id`, `cast_flags`, `user_type`) VALUES
(301793, 219446, 1, 0),
(301794, 219446, 1, 0),
(301795, 219446, 1, 0);
