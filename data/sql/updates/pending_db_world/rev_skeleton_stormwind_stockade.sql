-- Stormwind Stockade build WP-S0, the skeleton (.agents/plans/stormwind-stockade-build/
-- stormwind-stockade-build.HANDOFF.md s3.1, s3.2, s7 #3 A, #7 A, #11 A, #13 A, #14 A, #17 A). The stock instance is
-- replaced at load by modules/mod-dungeon-bosses src/Stockade/instance_the_stockade_rework.cpp (same script name; the
-- stock one is empty). The six bosses' bindings (ScriptName, AIName '', the normal HealthModifier, the stun immunity
-- set 1972 in place of the stock -93, INSTANCE_BIND with both assist flags, detection 12) are apps/dbc-tools rows
-- (source/npcs/stormwind_stockade/<boss>.py, boss_columns: one owner per column), as are the instance's creatures
-- 301520, 301527, 301528 and 301536-301539 and the shared spells 216541-216543.

-- The stock SmartAI of the six bosses the rework scripts, so no boss WP deletes them again (s3.5 rule 9, RB-6):
-- Dextren Ward 1663 (rows 0-2: Battle Stance, Frightening Shout, Strike), Kam Deepfury 1666 (0-2: Defensive Stance,
-- Shield Slam, Improved Blocking), Targorr the Dread 1696 (0-2: Dual Wield, Enrage at 30%, line 0), Bazil Thredd
-- 1716 (0-3: Dual Wield, line 0, Smoke Bomb, Battle Shout), Hamhock 1717 (0-3: Chain Lightning, Bloodlust twice, line
-- 0) and Bruegal Ironknuckle 1720 (0: the 70% despawn at AI init; the instance's saved 30% roll replaces it, s7 #7 A).
-- None has an action list (source type 9), a guid-specific block or a SmartAI condition (SELECT 2026-12-06). Their
-- creature_text rows stay (Targorr 0, Hamhock 0, Bazil 0).
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN (1663, 1666, 1696, 1716, 1717, 1720);

-- Bazil Thredd and his two companions are summoned by the instance at Hamhock's DONE and again after a restart until
-- Bazil is DONE (ruling 46, s7 #11 A), at the stock spots: their spawn rows go (79124 Bazil, 79125 Defias Insurgent,
-- 79126 Defias Convict). Hamhock's two Insurgents go (s7 #14 A; quest 387 then needs 6 Insurgents, the quests WP's).
-- None has an addon row, a formation, a linked respawn, a pool or a game event (SELECT 2026-12-06); the addon DELETE
-- is a guard.
DELETE FROM `creature_addon` WHERE `guid` IN (79124, 79125, 79126, 79099, 79101);
DELETE FROM `creature` WHERE `id` = 1716 AND `guid` = 79124;
DELETE FROM `creature` WHERE `id` = 1715 AND `guid` IN (79125, 79099, 79101);
DELETE FROM `creature` WHERE `id` = 1711 AND `guid` = 79126;

-- The Defias Inmate 79054 at the Finder landing aggroes level 20-21 arrivals and anyone through 25 at the quest NPC's
-- spot (NAVMESH 9): moved 8 yd up the corridor beside Prisoner 79046 (s7 #17 A), 30.3 yd from the landing and 25.6 yd
-- from Guard Sergeant Marlowe's spot. z is the corridor's DB floor (its own and 79046's, rule 51); it stands still as
-- before (wander 0).
UPDATE `creature` SET `position_x` = 84.5, `position_y` = 0.3, `position_z` = -25.5229
    WHERE `id` = 1708 AND `guid` = 79054;

-- The hard mode's dialogue guard 301528 (s3.7, s7 #13 A; heroic only, summoned by the instance once Hamhock is DONE):
-- his gossip is built by npc_stockade_dialogue_guard (no gossip_menu rows); these are its three greetings and its
-- creature_text lines (group 1 on accepting, group 2 on standing down; group 0 his flavor line, unused by the script
-- for now; Language 0: Horde players reach him through the Finder). npc_text 900031-900033 checked free 2026-12-06
-- (the live custom rows 900012-900047 leave 900031-900039 free; no pending SQL names them).
DELETE FROM `npc_text` WHERE `ID` BETWEEN 900031 AND 900033;
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`,
    `Probability0`) VALUES
(900031, 'Enough of us are still breathing, $c. Say the word and we take that room with you.',
    'Enough of us are still breathing, $c. Say the word and we take that room with you.', 1),
(900032, 'Thredd is past that door with the worst of them. We hold the hall. Go and end this.',
    'Thredd is past that door with the worst of them. We hold the hall. Go and end this.', 1),
(900033, 'The men are ready. The moment you go at Thredd, we go with you.',
    'The men are ready. The moment you go at Thredd, we go with you.', 1);

DELETE FROM `creature_text` WHERE `CreatureID` = 301528;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(301528, 0, 0, 'Hold the hall, lads. Thredd is still in there.', 12, 0, 100, 0, 0, 0, 0, 0,
    'Watch Sergeant Hale - flavor (s3.7)'),
(301528, 1, 0, 'You heard them! Stockade, with me! We take the room!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Watch Sergeant Hale - the hard mode armed (s3.7, Storm the Room)'),
(301528, 2, 0, 'Fall back to the door. We''ll hold here.', 12, 0, 100, 0, 0, 0, 0, 0,
    'Watch Sergeant Hale - stand down (s7 #13 A)');
