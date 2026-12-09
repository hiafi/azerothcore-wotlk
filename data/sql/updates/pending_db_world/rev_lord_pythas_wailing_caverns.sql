-- Wailing Caverns build WP-D4: Lord Pythas (3670), the south section's teacher (.agents/plans/wailing-caverns-build/
-- wailing-caverns-build.HANDOFF.md s3.5 D4 digest, s3.3; build spec docs/dungeons/wailing-caverns-rework.md "Lord
-- Pythas"). His binding, spells and helpers are apps/dbc-tools rows (source/npcs/wailing_caverns/lord_pythas.py); the
-- fight is modules/mod-dungeon-bosses src/WailingCaverns/boss_lord_pythas_rework.cpp. His stock SmartAI (rows 0-5) is
-- dropped by the skeleton's rev (rev_skeleton_wailing_caverns.sql). Live rows read with SELECT on 2026-12-08:
-- creature_text 3670 has group 0 only (the stock aggro yell, kept); GO 301549-301550 are free.

-- His six new lines (PythasLogic.h PythasTexts; group 0 stays the stock yell).
DELETE FROM `creature_text` WHERE `CreatureID` = 3670 AND `GroupID` BETWEEN 1 AND 6;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(3670, 1, 0, '%s tears open a door into the dream. The storm gathers there!', 16, 0, 100, 0, 0, 0, 0, 0,
    'Lord Pythas - PY3 Druid''s Slumber (emote)'),
(3670, 2, 0, 'Sleep, and see where the storm is born.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Lord Pythas - PY3 Druid''s Slumber (yell)'),
(3670, 3, 0, 'A Lightning Rod stands. The storm bends to it!', 16, 0, 100, 0, 0, 0, 0, 0,
    'Lord Pythas - PY3 the rod planted (emote)'),
(3670, 4, 0, '%s leaps at $n!', 16, 0, 100, 0, 0, 0, 0, 0, 'Lord Pythas - PY2 heroic Storm Leap (emote)'),
(3670, 5, 0, '%s spins his blade. Get to his feet!', 16, 0, 100, 0, 0, 0, 0, 0,
    'Lord Pythas - PY4 heroic Eye of the Storm (emote)'),
(3670, 6, 0, 'The storm... passes...', 14, 0, 100, 0, 0, 0, 0, 0, 'Lord Pythas - death');

-- The Lightning Rod (VR, s3.10: GODI 90070, the Thunderspine, V's patch-M row; fallbacks 3431 / 7266). 301549 lies
-- under the storm cloud in the dream (phase 2, summoned by the script): a GOOBER whose ScriptName is the dungeon's
-- DungeonKit::JobObjectAI (go_wc_dwell_object), not selectable (flags 0x10) until the fight's ObjectJobs opens it;
-- a dreaming human's 1 s Plant the Rod (219630) uses it. 301550 is the planted rod in the waking world (phase 1): a
-- GENERIC object, never usable. Upsert: gameobject_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301549, 10, 90070, 'Lightning Rod', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, '', 'go_wc_dwell_object', 0),
(301550, 5, 90070, 'Lightning Rod', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` BETWEEN 301549 AND 301550;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301549, 0, 16, 0, 0, 0, 0, 0, 0),
(301550, 0, 16, 0, 0, 0, 0, 0, 0);
