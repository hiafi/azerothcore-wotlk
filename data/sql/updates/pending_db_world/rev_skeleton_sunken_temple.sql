-- Sunken Temple build WP-S0, the skeleton (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.2
-- "Spawns" and "The statue puzzle", s3.5 the kick table, s7 rulings, all A). The stock instance is replaced at load by
-- modules/mod-dungeon-bosses src/SunkenTemple/instance_sunken_temple_rework.cpp (same script name); the stock files in
-- src/server/scripts/EasternKingdoms/SunkenTemple/ stay as they are. The boss bindings (ScriptName, AIName '', health,
-- immunity, flags) are dbc-tools rows (source/npcs/sunken_temple/). No spawn is inserted or deleted here; no pool or
-- game event row names any guid below (SELECT 2026-12-19). The trash pass is rev_trash_sunken_temple.sql.

-- The immunity sets (s3.5 kick table; SunkenTempleRework.h kImmunity*; source/npcs/sunken_temple/_common.py IMMUNITY).
-- 1981: the stock -325 less INTERRUPT (26) and SILENCE (9), for the three kickable casters (Jammal'an, Ogom, the
-- Shade). 1982: the stock -93 plus STUN (12), for Atal'alarion and the six statue Defenders. Both ids are free (live
-- max 1980, SELECT 2026-12-19; no pending SQL names them). 9 columns (live).
DELETE FROM `creature_immunities` WHERE `ID` IN (1981, 1982);
INSERT INTO `creature_immunities` (`ID`, `SchoolMask`, `DispelTypeMask`, `MechanicsMask`, `Effects`, `Auras`,
    `ImmuneAoE`, `ImmuneChain`, `Comment`) VALUES
(1981, 0, 0, 1226210494, '', '', 0, 0, 'Sunken Temple kickable: -325 - INTERRUPT - SILENCE, mech=0x248B3E5F'),
(1982, 0, 0, 16781344, '', '', 0, 0, 'Sunken Temple Defenders: -93 + STUN, mech=0x800810(FEAR|STUN|HORROR)');

-- The six Atal'ai Statues 148830 .. 148835 (s3.2 "The statue puzzle", s7 #8 A): the instance's GameObjectAI
-- go_sunk_atalai_statue takes the use (its Defender's slot DONE, the order 2, 5, 3, 1, 4, 6, the light 148937, the
-- stock punishment on a wrong statue). Their stock SmartAI rows 0 to 3 (set instance data 0, summon 148937, set GO
-- flags, cast the punishment) and the rows' conditions (SourceGroup 1: instance data 10 equals the statue's step;
-- SourceGroup 4: the negated check) go (SELECT 2026-12-19: 24 rows, 12 conditions).
UPDATE `gameobject_template` SET `AIName` = '', `ScriptName` = 'go_sunk_atalai_statue'
    WHERE `entry` IN (148830, 148831, 148832, 148833, 148834, 148835);
DELETE FROM `smart_scripts` WHERE `source_type` = 1 AND `entryorguid` IN (148830, 148831, 148832, 148833, 148834,
    148835) AND `id` BETWEEN 0 AND 3;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` IN (1, 4) AND `SourceId` = 1
    AND `SourceEntry` IN (148830, 148831, 148832, 148833, 148834, 148835);

-- The Altar of Hakkar 148836 keeps its stock gossip action list 14883600: rows 1 to 6 flash a light (148883) over each
-- statue in turn. They now show the rework's order 2, 5, 3, 1, 4, 6 (SunkenTempleRework.h kStatueOrder; the statue
-- points are kStatues, z -148.74 unchanged).
UPDATE `smart_scripts` SET `target_x` = -419.849, `target_y` = 94.4837
    WHERE `source_type` = 9 AND `entryorguid` = 14883600 AND `id` = 1;
UPDATE `smart_scripts` SET `target_x` = -443.855, `target_y` = 136.101
    WHERE `source_type` = 9 AND `entryorguid` = 14883600 AND `id` = 2;
UPDATE `smart_scripts` SET `target_x` = -491.4, `target_y` = 135.97
    WHERE `source_type` = 9 AND `entryorguid` = 14883600 AND `id` = 3;
UPDATE `smart_scripts` SET `target_x` = -515.553, `target_y` = 95.2582
    WHERE `source_type` = 9 AND `entryorguid` = 14883600 AND `id` = 4;
UPDATE `smart_scripts` SET `target_x` = -491.491, `target_y` = 53.4818
    WHERE `source_type` = 9 AND `entryorguid` = 14883600 AND `id` = 5;
UPDATE `smart_scripts` SET `target_x` = -443.417, `target_y` = 53.8312
    WHERE `source_type` = 9 AND `entryorguid` = 14883600 AND `id` = 6;

-- The Essence Font 148512 (the Shade's chamber) gets the instance's GameObjectAI go_essence_font_wake (no AI before);
-- the Shade's fight package reads it.
UPDATE `gameobject_template` SET `ScriptName` = 'go_essence_font_wake' WHERE `entry` = 148512;

-- The Atal'ai Deathwalker 5271 row 3 and the Atal'ai High Priest 5273 row 5 (out of combat: remove unit flags, gated
-- on the stock instance data 11 = 6) go with their conditions: the instance clears their IMMUNE_TO_PC flag at creation
-- (FS flag 11). Jammal'an's and Ogom's matching rows are inert under the C++ binding (the instance clears theirs too).
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5271 AND `id` = 3;
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5273 AND `id` = 5;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 4 AND `SourceEntry` = 5271
    AND `SourceId` = 0;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 6 AND `SourceEntry` = 5273
    AND `SourceId` = 0;

-- The Atal'ai Priest spawn 39745 (5269, kept pack P030 in Jammal'an's lair) carries IMMUNE_TO_PC (256) on its spawn
-- row, released only by its guid SmartAI row 2 (out of combat: remove unit flags 256) gated on the stock instance data
-- 11 = 6 (all six Defenders dead): a main-level pack would stay unattackable until the optional wing is done (R-1 FW
-- Major 1, rule 143). The flag goes from the spawn row, the row and its condition go (SELECT 2026-12-19: the only
-- map-109 spawn with the bit; rows 0 and 1, the heal and the Shadow Bolt, stay); the instance clears the flag at create
-- too. The live row's unit_flags is 256 alone, so it is set to 0 (a literal the dbc-tools replay models).
UPDATE `creature` SET `unit_flags` = 0 WHERE `id` = 5269 AND `guid` = 39745;
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = -39745 AND `id` = 2;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 3 AND `SourceEntry` = -39745
    AND `SourceId` = 0;

-- R-1 ruling 3 C: the four kept lair spawns of the two entries map 0 shares (Mummified Atal'ai 5263: 39828, 39833,
-- 39840; Atal'ai Priest 5269: 39745) name the map-109 copies 302225 and 302226 (dbc-tools
-- source/npcs/sunken_temple/heroic_clones.py: the stock rows plus a heroic body; their side rows are
-- rev_heroic_clones_sunken_temple.sql), so heroic gets a level 60 body and normal the stock unit. The Priest's guid
-- SmartAI rows 0 and 1 follow the spawn. After the flag fix above (it names 5269). The heroic bit is set here: the
-- generated heroic rev sorts before this file and only sees the stock entries (CHECK R1, rule 3).
UPDATE `creature` SET `id` = 302225, `spawnMask` = `spawnMask` | 2 WHERE `id` = 5263
    AND `guid` IN (39828, 39833, 39840);
UPDATE `creature` SET `id` = 302226, `spawnMask` = `spawnMask` | 2 WHERE `id` = 5269 AND `guid` = 39745;

-- The forcefield 149431 (guid 268932) is hidden (spawnMask 0, never deleted; s3.2: the forcefield goes). No SmartAI
-- row or condition names it (SELECT 2026-12-19).
UPDATE `gameobject` SET `spawnMask` = 0 WHERE `id` = 149431 AND `guid` = 268932;

-- The ring's drakes leave their phase 2 patrol on the statue level (s3.2, rule 159): Dreamscythe 5721 stands at his
-- [GPS] spot (kDreamscytheSpot), Weaver 5720 at his (kWeaverSpot), both in phase 1 and still. Dreamscythe's 15-point
-- path 2390200 and their formation (leader 239020) go. Their stock phase-flip SmartAI rows are inert under the C++
-- binding and stay as the stock reference.
UPDATE `creature` SET `position_x` = -505.46, `position_y` = 5.99, `position_z` = -53.95, `orientation` = 6.076,
    `phaseMask` = 1, `MovementType` = 0 WHERE `id` = 5721 AND `guid` = 239020;
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 239020;
DELETE FROM `waypoint_data` WHERE `id` = 2390200;
UPDATE `creature` SET `position_x` = -464.85, `position_y` = 193.8, `position_z` = -53.95, `orientation` = 6.041,
    `phaseMask` = 1, `MovementType` = 0 WHERE `id` = 5720 AND `guid` = 239021;
DELETE FROM `creature_formations` WHERE `memberGUID` IN (239020, 239021);

-- Morphaz 5719 and Hazzas 5722 stand together at the [GPS] pair spot (kPairSpot), 3 yd either side of it across its
-- facing (kMorphazSpawn, kHazzasSpawn; on the mesh, probed). Hazzas's 15-point path 336580 and the pair's formation
-- (leader 33658) go.
UPDATE `creature` SET `position_x` = -560.05, `position_y` = 116.48, `position_z` = -53.95, `orientation` = 6.053,
    `MovementType` = 0 WHERE `id` = 5719 AND `guid` = 33657;
UPDATE `creature` SET `position_x` = -558.69, `position_y` = 122.32, `position_z` = -53.95, `orientation` = 6.053,
    `MovementType` = 0 WHERE `id` = 5722 AND `guid` = 33658;
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 33658;
DELETE FROM `waypoint_data` WHERE `id` = 336580;
DELETE FROM `creature_formations` WHERE `memberGUID` IN (33657, 33658);

-- Atal'alarion 8580 keeps his stock pit spawn (kAtalalarionSpawn), moves to phase 1 (rule 159, rule 161: no gate) and
-- stands still: his 14-point path 345210 goes. His stock phase-flip SmartAI rows are inert under the C++ binding.
UPDATE `creature` SET `phaseMask` = 1, `MovementType` = 0 WHERE `id` = 8580 AND `guid` = 34521;
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 34521;
DELETE FROM `waypoint_data` WHERE `id` = 345210;

-- The six statue Defenders come down from the balconies (z -66.7) to their statues' ledges (kDefenderSpots: 5 yd
-- outward of each statue, facing the pit; s7 #8 A: Defender n guards statue n). They already stand still in phase 1.
UPDATE `creature` SET `position_x` = -520.6, `position_y` = 95.3, `position_z` = -148.66, `orientation` = 0
    WHERE `id` = 5713 AND `guid` = 39844;
UPDATE `creature` SET `position_x` = -414.8, `position_y` = 94.4, `position_z` = -148.66, `orientation` = 3.14159
    WHERE `id` = 5716 AND `guid` = 34522;
UPDATE `creature` SET `position_x` = -493.9, `position_y` = 140.3, `position_z` = -148.66, `orientation` = 5.236
    WHERE `id` = 5712 AND `guid` = 39843;
UPDATE `creature` SET `position_x` = -494, `position_y` = 49.2, `position_z` = -148.66, `orientation` = 1.047
    WHERE `id` = 5714 AND `guid` = 39845;
UPDATE `creature` SET `position_x` = -441.4, `position_y` = 140.4, `position_z` = -148.66, `orientation` = 4.189
    WHERE `id` = 5715 AND `guid` = 39846;
UPDATE `creature` SET `position_x` = -440.9, `position_y` = 49.5, `position_z` = -148.66, `orientation` = 2.094
    WHERE `id` = 5717 AND `guid` = 39847;
