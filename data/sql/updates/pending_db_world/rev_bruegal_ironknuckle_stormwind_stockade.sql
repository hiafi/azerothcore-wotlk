-- Stormwind Stockade build WP-D2: Bruegal Ironknuckle (1720), the 30% rare (.agents/plans/stormwind-stockade-build/
-- stormwind-stockade-build.HANDOFF.md s3.5 D2 digest, s7 #18 A; build spec docs/dungeons/stormwind-stockade-rework.md
-- "Bruegal Ironknuckle (rare)"). His template binding and spells are apps/dbc-tools rows
-- (source/npcs/stormwind_stockade/bruegal_ironknuckle.py); his only SmartAI row (the 70% despawn) is dropped by WP-S0's
-- rev (the instance's saved roll replaces it). His template addon has no aura (SELECT 2026-12-06).

-- His spawn moves out of the 90 sq yd pocket behind the partition (a 5 yd Haymaker fits nowhere in it; NAVMESH
-- section 2) to the cell's open floor (s7 #18 A), as deep as the floor allows: 17.1 yd from the cell door, so a player
-- of level 21 or more in the doorway does not pull him (aggro = his 12 yd + the level gap, Creature::GetAggroRange; a
-- level 20 player pulls him one step inside; R-1-A m2), about 2 yd off the partition (mesh clearance 1.25), facing the
-- door. z is the cell's DB floor (the Inmate 79082 and Prisoner 79083 rows, rule 51). He stands still as before (wander
-- 0, MovementType 0). No addon, formation, linked respawn, pool or game event names guid 79090 (SELECT 2026-12-06).
-- modules/mod-dungeon-bosses src/Stockade/BruegalLogic.h kSpawn holds the same numbers.
UPDATE `creature` SET `position_x` = 153.25, `position_y` = 47.25, `position_z` = -34.7729, `orientation` = 3.3091
    WHERE `id` = 1720 AND `guid` = 79090;

-- His lines (no stock rows; SP 696-704). Group 1's whisper of the partner's name is the script's (a per-player name).
DELETE FROM `creature_text` WHERE `CreatureID` = 1720;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(1720, 0, 0, 'Ye picked the wrong cell!', 14, 0, 100, 0, 0, 0, 0, 0, 'Bruegal Ironknuckle - aggro'),
(1720, 1, 0, '%s snaps his jimmied cuffs onto two of you!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Bruegal Ironknuckle - BR1 Slap on the Cuffs'),
(1720, 2, 0, '%s winds up a Haymaker at $n!', 41, 0, 100, 0, 0, 0, 0, 0, 'Bruegal Ironknuckle - BR2 Haymaker'),
(1720, 3, 0, '%s pulls a shank from his boot!', 41, 0, 100, 0, 0, 0, 0, 0, 'Bruegal Ironknuckle - BR4 Prison Shank'),
(1720, 4, 0, 'Fists are for sport. This is for killin''.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Bruegal Ironknuckle - BR4 Prison Shank (normal, at 50%)'),
(1720, 5, 0, 'All five on one chain. Now march!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Bruegal Ironknuckle - BR1 heroic, the fifth player chained'),
(1720, 6, 0, 'Stay down.', 14, 0, 100, 0, 0, 0, 0, 0, 'Bruegal Ironknuckle - a player dies');
