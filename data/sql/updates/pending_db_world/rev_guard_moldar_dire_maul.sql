-- Dire Maul build WP-D10: Guard Mol'dar (14326), North (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md
-- s3.5 D10 digest, s3.8, s7 #20 and #21; build spec docs/dungeons/dire-maul-3-north.md "Guard Mol'dar"). His template
-- binding, health and spells are apps/dbc-tools rows (source/npcs/dire_maul/guard_moldar.py); the fight is
-- modules/mod-dungeon-bosses src/DireMaul/boss_guard_moldar_rework.cpp. Live rows read with SELECT on 2026-12-07.

-- His stock SmartAI goes (the script replaces it, rule 9): row 0 Shield Charge 15749, row 1 Shield Bash 11972,
-- row 2 Strike 15580 (the script casts it), row 3 Frenzy 8269 at 50%, row 4 the frenzy emote (text 0, kept and said
-- by the script at the Door's break), row 5 the call for help, row 6 the death's instance data 4 = 1 (not carried:
-- the rework instance owns the North words), row 7 the gossip 5735 select casting Mol'dar's Moxie 22818 (the favor
-- buff 217161 replaces it, s7 #16 A).
DELETE FROM `smart_scripts` WHERE `entryorguid` = 14326 AND `source_type` = 0 AND `id` BETWEEN 0 AND 7;

-- R5 A (user 2026-12-07): his stock gossip option 5735/0 goes, now inert with row 7 gone (stock row: icon 0,
-- 'Call me "Boss".  What have you got for me!', type 1, npcflag 1, action menu 5735), with its two show conditions
-- (no aura 22818; level 63 or lower). The menu and its two texts (6907 / 6908 by aura 22818) stay.
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 15 AND `SourceGroup` = 5735 AND `SourceEntry` = 0;
DELETE FROM `gossip_menu_option` WHERE `MenuID` = 5735 AND `OptionID` = 0;

-- His lines (MoldarLogic.h MoldarTexts, 0-based): group 0 is his stock frenzy emote (BroadcastTextId 38630), kept.
DELETE FROM `creature_text` WHERE `CreatureID` = 14326 AND `GroupID` BETWEEN 1 AND 9;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14326, 1, 0, 'Nobody get past Mol''dar. Nobody get past da Door!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Guard Mol''dar - aggro'),
(14326, 2, 0, 'Mol''dar squish!', 14, 0, 100, 0, 0, 0, 0, 0, 'Guard Mol''dar - GM2 Shield Charge'),
(14326, 3, 0, 'Ow! Who put dat dere?', 14, 0, 100, 0, 0, 0, 0, 0, 'Guard Mol''dar - GM3 into a pillar'),
(14326, 4, 0, 'Mol''dar not done!', 14, 0, 100, 0, 0, 0, 0, 0, 'Guard Mol''dar - GM5 first rise'),
(14326, 5, 0, 'MOL''DAR NOT DONE!', 14, 0, 100, 0, 0, 0, 0, 0, 'Guard Mol''dar - GM5 later rises'),
(14326, 6, 0, '%s''s shield cracks.', 41, 0, 100, 0, 0, 0, 0, 0, 'Guard Mol''dar - GM1 the Door cracks'),
(14326, 7, 0, 'Da Door! You break da Door! MOL''DAR SMASH!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Guard Mol''dar - GM6 the Door breaks'),
(14326, 8, 0, 'Okay, okay! You strong. Nobody ever break da Door. Mol''dar give up.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Guard Mol''dar - GM7 yield'),
(14326, 9, 0, 'Mol''dar... done.', 14, 0, 100, 0, 0, 0, 0, 0, 'Guard Mol''dar - death');

-- GM3 the pillars (s7 #20 A, #21 A): generic objects the script places on the ring at his pull and after a reset
-- (six), and the rubble of a crumbled one. GODI 90035 (the ogre post, no collision: the bait is geometric, nobody's
-- sight is blocked) at size 0.5, GODI 90036 the ground rubble. Upsert: gameobject_template rows are never deleted
-- (codestyle-sql not_delete). Not selectable (flags 0x10).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301510, 5, 90035, 'Stone Pillar', '', '', '', 0.5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, '', '', 0),
(301511, 5, 90036, 'Pillar Rubble', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` IN (301510, 301511);
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301510, 0, 16, 0, 0, 0, 0, 0, 0),
(301511, 0, 16, 0, 0, 0, 0, 0, 0);
