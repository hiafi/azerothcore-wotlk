-- Wailing Caverns build WP-D3: Lord Cobrahn (3669), the north section's end boss (.agents/plans/wailing-caverns-build/
-- wailing-caverns-build.HANDOFF.md s3.5 D3 digest, s3.3; build spec docs/dungeons/wailing-caverns-rework.md "Lord
-- Cobrahn", Lines). His binding, spells and the two helpers (the Dream Serpent 301770, the Waking Light 301771) are
-- apps/dbc-tools rows (source/npcs/wailing_caverns/lord_cobrahn.py); the fight is modules/mod-dungeon-bosses
-- src/WailingCaverns/boss_lord_cobrahn_rework.cpp. His stock SmartAI (rows 0-7) is dropped by the skeleton's rev
-- (rev_skeleton_wailing_caverns.sql). Live rows read with SELECT on 2026-12-08: creature_text 3669 has group 0 only
-- (the stock aggro yell, kept); GO 301547-301548 are free.

-- His six new lines (CobrahnLogic.h CobrahnTexts; group 0 stays the stock yell). Boss emotes are type 41 (rule 2).
DELETE FROM `creature_text` WHERE `CreatureID` = 3669 AND `GroupID` BETWEEN 1 AND 6;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(3669, 1, 0, '%s opens a door into the dream. Something vast is coiled inside!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Lord Cobrahn - CB4 Druid''s Slumber (emote)'),
(3669, 2, 0, 'The air shimmers as something strikes from the dream!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Lord Cobrahn - CB2 Serpent Strike, awake (emote)'),
(3669, 3, 0, 'The Dream Serpent reels, and %s recoils with it!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Lord Cobrahn - CB3 stagger (emote)'),
(3669, 4, 0, 'Enough! See what I truly am!', 14, 0, 100, 0, 0, 0, 0, 0, 'Lord Cobrahn - CB5 the merge (yell)'),
(3669, 5, 0, 'One half of %s still lives. The other stirs again!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Lord Cobrahn - CB8 Twin Death fails (emote)'),
(3669, 6, 0, 'The dreamer... sleeps on...', 14, 0, 100, 0, 0, 0, 0, 0, 'Lord Cobrahn - death');

-- The Waking Light 301547 (CB4 heroic, s7 #20 A): the dream's door back, a GOOBER summoned by the script in the dream
-- (phase 2) on the portal's spot (-136.1, 414.4, -71.9), the green portal display (V: GODI_DREAM_PORTAL 90071, as S0's
-- 301540; its silver pillar is the stalker 301771's SV 7402), not selectable (flags 0x10) until the kit's
-- DreamCrossing opens its job (go_wc_dwell_object). 301548 stays spare. Upsert: gameobject_template rows are never
-- deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301547, 10, 90071, 'Waking Light', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, '', 'go_wc_dwell_object', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` = 301547;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301547, 0, 16, 0, 0, 0, 0, 0, 0);
