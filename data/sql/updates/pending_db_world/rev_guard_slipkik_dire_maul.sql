-- Dire Maul build WP-D13: Guard Slip'kik (14323), North (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md
-- s3.5 D13 digest, s3.8; build spec docs/dungeons/dire-maul-3-north.md "Guard Slip'kik"). His template binding,
-- health and spells are apps/dbc-tools rows (source/npcs/dire_maul/guard_slipkik.py); the fight is
-- modules/mod-dungeon-bosses src/DireMaul/boss_guard_slipkik_rework.cpp. Live rows read with SELECT on 2026-12-07.

-- His stock SmartAI goes (the script replaces it, rule 9): rows 0-6 the combat set (Shield Charge, Shield Bash,
-- Strike, the 50% Frenzy and its Call For Help), row 7 the Broken Trap's data 1 1 (event phase 1), rows 8-12 the trap
-- sequence (flags 768, passive, the Fixed Trap removed, Ice Lock 22856 on himself), row 13 the death data 4 and row 14
-- the gossip 5733 select casting Slip'kik's Savvy 22820 (the script's sGossipSelect keeps it, once he has yielded).
-- No conditions referenced them; the gossip menu and its option are not touched.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 14323 AND `source_type` = 0 AND `id` BETWEEN 0 AND 14;

-- The Broken Trap 179485 (quest 1193 "A Broken Trap"): on turn-in it no longer despawns or summons the Fixed Trap
-- (the walkthrough, hub ruling 119: it counts as one Trap Part, and Knot's repair at three makes the Fixed Trap).
-- Rows 0-2 (despawn 7200 s, summon 179512 for 300 s, set data 1 1 on 14323) become one row: the set data alone.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 179485 AND `source_type` = 1 AND `id` BETWEEN 0 AND 2;
INSERT INTO `smart_scripts` (`entryorguid`, `source_type`, `id`, `link`, `event_type`, `event_phase_mask`,
    `event_chance`, `event_flags`, `event_param1`, `event_param2`, `event_param3`, `event_param4`, `event_param5`,
    `event_param6`, `action_type`, `action_param1`, `action_param2`, `action_param3`, `action_param4`,
    `action_param5`, `action_param6`, `target_type`, `target_param1`, `target_param2`, `target_param3`,
    `target_param4`, `target_x`, `target_y`, `target_z`, `target_o`, `comment`) VALUES
(179485, 1, 0, 0, 20, 0, 100, 0, 1193, 0, 0, 0, 0, 0, 45, 1, 1, 0, 0, 0, 0, 19, 14323, 200, 0, 0, 0, 0, 0, 0,
    'Broken Trap - On Quest Reward (A Broken Trap) - Set Data 1 1 on Guard Slip''kik (one Trap Part)');

-- His lines (SlipkikLogic.h SlipkikTexts, 0-based): groups 0 ("%s goes into a frenzy!") and 1 ("Doh!") are stock and
-- stay. Yells type 14, the fallback line a say (12).
DELETE FROM `creature_text` WHERE `CreatureID` = 14323 AND `GroupID` BETWEEN 2 AND 9;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14323, 2, 0, 'Slip''kik see you coming. Slip''kik see EVERYTHING coming.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Guard Slip''kik - aggro'),
(14323, 3, 0, 'Watch your feet. Heh.', 14, 0, 100, 0, 0, 0, 0, 0, 'Guard Slip''kik - GS1 a trap thrown'),
(14323, 4, 0, 'Come here, little one.', 14, 0, 100, 0, 0, 0, 0, 0, 'Guard Slip''kik - GS5 Yank'),
(14323, 5, 0, 'Gotcha! Slip''kik so smart.', 14, 0, 100, 0, 0, 0, 0, 0, 'Guard Slip''kik - GS6 Gotcha'),
(14323, 6, 0, 'No more clever! SLIP''KIK SMASH!', 14, 0, 100, 0, 0, 0, 0, 0, 'Guard Slip''kik - GS10 Frenzy'),
(14323, 7, 0, 'Okay. You more savvy dan Slip''kik. Don''t tell da king about da trap.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Guard Slip''kik - GS11 yield'),
(14323, 8, 0, 'Slip''kik... not see dat coming.', 14, 0, 100, 0, 0, 0, 0, 0, 'Guard Slip''kik - death'),
(14323, 9, 0, 'Slip''kik know where he step.', 12, 0, 100, 0, 0, 0, 0, 0,
    'Guard Slip''kik - GS13 the Fixed Trap fallback');

-- Knot Thimblejack (14338): group 0 is his stock thanks line and stays. The fight sends these (KnotTexts).
DELETE FROM `creature_text` WHERE `CreatureID` = 14338 AND `GroupID` BETWEEN 1 AND 3;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14338, 1, 0, 'Psst! His traps come apart!', 14, 0, 100, 0, 0, 0, 0, 0, 'Knot Thimblejack - Slip''kik pull'),
(14338, 2, 0, 'Hey $n, over here, I can help you reuse that!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Knot Thimblejack - GS7 a player gains Trap Parts'),
(14338, 3, 0, 'Done! He only stops looking down when he gloats. Make him gloat!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Knot Thimblejack - GS8 the repair');

-- GS1 / GS2 the three traps (SlipkikLogic.h TrapObjectOf: 301517 + kind): GOOBER objects the script places, the stock
-- hunter trap models (Ice GODI 3073 G_FrostTrap, Fire 3074 G_ImmolationTrap, Spring 7121 G_SpikeTrap). Their use is
-- the kit's job object (go_dm_dwell_object): not selectable (flags 0x10) until the trap arms and the job opens it.
-- Upsert: gameobject_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301517, 10, 3073, 'Ice Trap', '', '', '', 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, '', 'go_dm_dwell_object', 0),
(301518, 10, 3074, 'Fire Trap', '', '', '', 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, '', 'go_dm_dwell_object', 0),
(301519, 10, 7121, 'Spring Trap', '', '', '', 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, '', 'go_dm_dwell_object', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` BETWEEN 301517 AND 301519;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301517, 0, 16, 0, 0, 0, 0, 0, 0),
(301518, 0, 16, 0, 0, 0, 0, 0, 0),
(301519, 0, 16, 0, 0, 0, 0, 0, 0);
