-- Wailing Caverns build WP-S0, the skeleton (.agents/plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md
-- s3.1, s3.2 item 11, s7 #13 A, #24 A, s10 #14 B, #27 A). The stock instance is replaced at load by
-- modules/mod-dungeon-bosses src/WailingCaverns/instance_wailing_caverns_rework.cpp (same script name). The nine
-- bosses' bindings (ScriptName, AIName '', the normal HealthModifier, the immunity set 1977 below in place of the stock
-- -93, INSTANCE_BIND with both assist flags, detection 12), the Disciple's and Naralex's scripts and the Disciple's
-- template menu are apps/dbc-tools rows (source/npcs/wailing_caverns/<boss>.py, boss_columns: one owner per column),
-- as are the instance's creatures 301750-301754 and the shared spells 219401-219404. Kresh keeps faction 7 (s10 #14 B:
-- no faction change here).

-- The bosses' immunity set (HANDOFF s10 U7 B: fear, horror and stun; the user kept the stock -93's horror immunity):
-- the kit's 1972 (-229 + STUN) plus HORROR. A new row, since 1972 has 353 other users (SELECT 2026-12-09); 1977 is the
-- next free id (live max 1976, Dire Maul's Guard Fengus; no pending SQL names 1977). No stock row matches: 679, 1557
-- and 1733 carry the same mask but add Effects or Auras. Every reworked Wailing Caverns boss uses it (normal and,
-- through the heroic copy, heroic: source/npcs/wailing_caverns/_common.py IMMUNITY_WC_BOSS).
DELETE FROM `creature_immunities` WHERE `ID` = 1977;
INSERT INTO `creature_immunities` (`ID`, `SchoolMask`, `DispelTypeMask`, `MechanicsMask`, `Effects`, `Auras`,
    `ImmuneAoE`, `ImmuneChain`, `Comment`) VALUES
(1977, 0, 0, 1234599078, '', '', 0, 0, 'Wailing Caverns bosses: 1972 (-229 + STUN) + HORROR, mech=0x24CB3E53');

-- The stock SmartAI the rework scripts in C++, so no boss WP deletes it again (rule 9, RB-6; SELECT 2026-12-08, FS
-- 2.4 and 2.8): Mutanus 3654 (rows 0-6: the walk to the bed, Naralex's Nightmare, Terrify, Thundercrack, the two death
-- writes), Lord Cobrahn 3669 (0-7: aggro line, phase, Lightning Bolt, Druid's Slumber, Healing Touch, Serpent Form,
-- Poison Proc, the data 0 write), Lord Pythas 3670 (0-5, Thunder Clap and the data 1 write), Lady Anacondra 3671
-- (0-5, Thorns Aura and the data 2 write), Lord Serpentis 3673 (0-4, Healing Touch 6778 and the data 3 write), Skum
-- 3674 (0: Chained Bolt), the Disciple of Naralex 3678 (0-36: the stock escort, the ritual, the counters and the
-- summons), Naralex 3679 (0-1: passive, the awakening's list), Nightmare Ectoplasm 5763 (0-1: the counter feed to the
-- Disciple), Verdan 5775 (0: Grasping Vines) and the Deviate Faerie Dragon 5912 (0: the 85% despawn at AI init; the
-- instance's saved 15% roll replaces it, s7 #15 A). Their action lists 367800 (9 rows: the ritual and the Moccasins)
-- and 367900 (14 rows: Naralex wakes, Owl Form, the despawns). No guid-specific block exists. The creature_text rows
-- stay (the four lords' aggro lines, the Disciple's 12 groups, Naralex's 6): the instance says the Disciple's group 0
-- and Serpentis's group 0.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN (3654, 3669, 3670, 3671, 3673, 3674, 3678,
    3679, 5763, 5775, 5912);
DELETE FROM `smart_scripts` WHERE `source_type` = 9 AND `entryorguid` IN (367800, 367900);

-- The conditions that read the stock instance words (FS 1.3): the four on gossip menu 201 option 0 ("Let the event
-- begin!", the four lords DONE) and the never-passing GetData(4) guard on SmartAI 3678 row 25. Menu 201 and its option
-- stay as stock rows nothing shows (the Disciple's template menu moves to 5300061).
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 15 AND `SourceGroup` = 201 AND `SourceEntry` = 0;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 26 AND `SourceEntry` = 3678;

-- The Disciple's two summon groups (9 rows: group 1 the Viper and two Adders by Anacondra's room, group 2 six Nightmare
-- Ectoplasms by the bed): the reworked ritual has no waves (ruling 54). The waypoints 3678 and 3679 stay, unused.
DELETE FROM `creature_summon_groups` WHERE `summonerId` = 3678 AND `summonerType` = 0;

-- s7 #24 A: Deviate Shambler guid 45724 wanders 28 yd from the section 2 start and 20.6 yd from Disciple Halwen's spot
-- and aggroes level 15-22 players at both: hidden on both difficulties (23 Shamblers remain for The Chasm's Brood).
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 5761 AND `guid` = 45724;

-- The Disciple's gossip (s3.2 item 11, s7 #13 A; WailingCavernsRework.h kGossipMenu*, kNpcText*): his template menu is
-- the Waiting menu 5300061 (DT), and D9's AI shows the menu of the awakening's state. Menu 5300061 holds "Wake him."
-- (option 0, DC-WC's Gossip step) and "Wake him all at once." (option 1, heroic with four Fragments, the confirm box;
-- D9's AI adds it only when the instance offers it, never to a bot). 5300062 is his menu before the four lords,
-- 5300063 after Mutanus. Ids checked free 2026-12-08 (gossip menus end at 5300033, npc_text 900110-900111 are the
-- nearest live rows; no pending SQL names them). Language 0: Horde players reach him through the Finder.
DELETE FROM `npc_text` WHERE `ID` BETWEEN 900120 AND 900122;
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`,
    `Probability0`) VALUES
(900120,
    'The fang lords have fallen, and their hold on his dream is broken. Naralex can be woken now. Stand with me.',
    'The fang lords have fallen, and their hold on his dream is broken. Naralex can be woken now. Stand with me.', 1),
(900121,
    'Naralex sleeps, lost in the Nightmare. The four fang lords feed it, and while they live I cannot reach him.',
    'Naralex sleeps, lost in the Nightmare. The four fang lords feed it, and while they live I cannot reach him.', 1),
(900122,
    'Naralex is awake. The caverns will heal, in time. Thank you, $c.',
    'Naralex is awake. The caverns will heal, in time. Thank you, $c.', 1);

DELETE FROM `gossip_menu` WHERE `MenuID` BETWEEN 5300061 AND 5300063;
INSERT INTO `gossip_menu` (`MenuID`, `TextID`) VALUES
(5300061, 900120),
(5300062, 900121),
(5300063, 900122);

DELETE FROM `gossip_menu_option` WHERE `MenuID` = 5300061;
INSERT INTO `gossip_menu_option` (`MenuID`, `OptionID`, `OptionIcon`, `OptionText`, `OptionBroadcastTextID`,
    `OptionType`, `OptionNpcFlag`, `ActionMenuID`, `ActionPoiID`, `BoxCoded`, `BoxMoney`, `BoxText`,
    `BoxBroadcastTextID`, `VerifiedBuild`) VALUES
(5300061, 0, 0, 'Wake him.', 0, 1, 1, 0, 0, 0, 0, '', 0, 0),
(5300061, 1, 0, 'Wake him all at once.', 0, 1, 1, 0, 0, 0, 0,
    'Wake him all at once (heroic hard mode)? After a wipe the Disciple can stand it down; the Fragments stay spent.',
    0, 0);

-- The shared GO templates (section 3.3, s7 #27 A): the lords' Dream Portal 301540 (V's GODI 90071, the green
-- Creature_SpellPortal_Green as a GO, patch-M; fallback the stock mage portal 5231) and Mutanus's Nightmare Portal
-- 301541 (the stock red instance portal GODI 4711, the Scarlet Monastery GO 301324's look). Both are GOOBERs run by the
-- kit's job object (go_wc_dwell_object: KT-WC's portal job casts its use spell on a human who clicks), not selectable
-- (flags 0x10) until a job opens them. Upsert: gameobject_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301540, 10, 90071, 'Dream Portal', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, '', 'go_wc_dwell_object', 0),
(301541, 10, 4711, 'Nightmare Portal', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, '', 'go_wc_dwell_object', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` BETWEEN 301540 AND 301541;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301540, 0, 16, 0, 0, 0, 0, 0, 0),
(301541, 0, 16, 0, 0, 0, 0, 0, 0);
