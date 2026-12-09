-- Wailing Caverns build WP-D9: Mutanus the Devourer (3654) with the reworked Naralex awakening
-- (.agents/plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md s3.5 D9 digest, s3.3; build spec
-- docs/dungeons/wailing-caverns-rework.md "Mutanus the Devourer", "Lines (proposal)"). His binding, spells and units
-- are apps/dbc-tools rows (source/npcs/wailing_caverns/mutanus_the_devourer.py); the fight is
-- modules/mod-dungeon-bosses src/WailingCaverns/boss_mutanus_the_devourer_rework.cpp and the scene
-- npc_naralex_awakening_rework.cpp. The stock SmartAI of 3654, 3678, 3679 and 5763 and the action lists 367800 /
-- 367900 are dropped by the skeleton's rev (rev_skeleton_wailing_caverns.sql). Live rows read with SELECT on
-- 2026-12-08: creature_text 3654 has none; 3678 has groups 0-11 (kept; 0 is the instance's four-lords yell, 10 the
-- scene's "Naralex awakes" line); 3679 groups 0-5 (kept, the scene says them); GO 301554-301556 are free.

-- Mutanus is wordless (S:1709): his one emote is Devour's warning (MutanusLogic.h EMOTE_DEVOUR), a raid boss emote.
DELETE FROM `creature_text` WHERE `CreatureID` = 3654 AND `GroupID` = 0;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(3654, 0, 0, '%s opens his jaws wide.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Mutanus the Devourer - MU4 heroic Devour (emote)');

-- The Disciple's new lines (S:1713-1719; MutanusLogic.h MutanusTexts): 12 and 13 are D9's, 14 and 15 D9H's
-- (Swallowed Whole). His stock groups 0-11 stay.
DELETE FROM `creature_text` WHERE `CreatureID` = 3678 AND `GroupID` BETWEEN 12 AND 15;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(3678, 12, 0, 'Stand close. When he wakes, the nightmare will not go quietly.', 12, 0, 100, 0, 0, 0, 0, 0,
    'Disciple of Naralex - the ritual starts (say)'),
(3678, 13, 0, 'The way is open! Pull the thorns from him!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Disciple of Naralex - MU1 the Nightmare Portal opens (yell)'),
(3678, 14, 0, 'He has taken Naralex! I will hold the way. Finish it!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Disciple of Naralex - hard mode Swallowed Whole (yell, D9H)'),
(3678, 15, 0, 'I cannot hold it! Out, all of you!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Disciple of Naralex - hard mode out of time (yell, D9H)');

-- The Nightmare Thorn on dream Naralex (VR, s3.10: GODI 6946 Nightmare Vine at GO size 2.0, V's THORN_BODY_SIZE;
-- alternate GODI 3255). 301554 lies round the bed in the dream (phase 2, summoned by the script): a GOOBER whose
-- ScriptName is the dungeon's DungeonKit::JobObjectAI (go_wc_dwell_object), not selectable (flags 0x10) until the
-- fight's ObjectJobs opens it; a dreaming human's 1 s Pull the Thorn (219832) uses it. Upsert: gameobject_template
-- rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301554, 10, 6946, 'Nightmare Thorn', '', '', '', 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, '', 'go_wc_dwell_object', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` = 301554;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301554, 0, 16, 0, 0, 0, 0, 0, 0);
