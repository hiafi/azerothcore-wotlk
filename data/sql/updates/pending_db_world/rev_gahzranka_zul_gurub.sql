-- Zul'Gurub build WP-D7: Gahz'ranka (15114), the rows dbc-tools cannot declare
-- (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.7, s7 #15 A, s3.5 rules 2 and 35; build spec
-- docs/dungeons/zul-gurub-rework.md "## Gahz'ranka (optional)", Lines). His binding (boss_gahzranka_rework, wave 2),
-- the lure's script, the ice block and look stalker templates 301467-301468 and the spells 215970-215987 are
-- apps/dbc-tools source/npcs/zul_gurub/gahzranka.py.

-- s7 #15 A: his arena is the north bank of the Hakkar bowl, x -11788 to -11706, y -1734 to -1645. The stock spawns
-- standing in it go (SELECT 2026-12-03): the twelve on the bowl floor (z 19.6 to 21.2), the three on the ring ledge
-- above it (z 40.9) and the two crocolisks on the bank. Hakkar's deck pack (z 53) and the bowl's other spawns stay.
-- Three of them lead formations (49663, 51421, 51427: their members are in this list) and walk paths 496630, 514210,
-- 514270 (no other creature uses them); none has a pool, link, game event or guid SmartAI row.
DELETE FROM `creature_formations` WHERE `leaderGUID` IN (49663, 51421, 51427);
DELETE FROM `waypoint_data` WHERE `id` IN (496630, 514210, 514270);
DELETE FROM `creature_addon` WHERE `guid` IN (49656, 49658, 49659, 49662, 49663, 49664, 49665, 49669, 49676, 49706,
    49709, 51421, 51422, 51423, 51427, 51428, 51429);
DELETE FROM `creature` WHERE `id` IN (11340, 11352, 11357, 11359, 11389, 11830, 15043) AND `guid` IN (49656, 49658,
    49659, 49662, 49663, 49664, 49665, 49669, 49676, 49706, 49709, 51421, 51422, 51423, 51427, 51428, 51429);

-- Review fix (R-W2-A m4, s7 #15 A): the elites at the arena's edge go too (SELECT 2026-12-04, all spawnMask 1, standing
-- still, no formation, path, pool, link, game event or guid SmartAI row): the Gurubashi Berserker 49677 8.5 yd west of
-- the west edge, and the crocolisk pack 91513-91517 just off the north-east corner, in the dry strip where the heroic
-- Undertow lands band 1. The pack south of the back edge (49657, 49660, 49661) and the crocolisks 49707 / 49708 east
-- of it stay as pre-clear trash (STAGE-D7 Q10).
DELETE FROM `creature_addon` WHERE `guid` IN (49677, 91513, 91514, 91515, 91516, 91517);
DELETE FROM `creature` WHERE `id` IN (11352, 15043) AND `guid` IN (49677, 91513, 91514, 91515, 91516, 91517);

-- His lines (SPEC "Lines"): he has no stock lines, so these are new groups from 0; raid boss emotes (type 41) reaching
-- the whole instance (TextRange 3, Df-27).
DELETE FROM `creature_text` WHERE `CreatureID` = 15114 AND `GroupID` BETWEEN 0 AND 6;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(15114, 0, 0, 'The water breaks. %s has taken the lure.', 41, 0, 100, 0, 0, 0, 0, 3, 'Gahz''ranka - Pull'),
(15114, 1, 0, 'The tide is coming in!', 41, 0, 100, 0, 0, 0, 0, 3, 'Gahz''ranka - The tide rises (GZ1)'),
(15114, 2, 0, '%s draws in the cold. Get dry!', 41, 0, 100, 0, 0, 0, 0, 3, 'Gahz''ranka - Cold Snap (GZ6)'),
(15114, 3, 0, 'The water falls away.', 41, 0, 100, 0, 0, 0, 0, 3, 'Gahz''ranka - The ebb (GZ1)'),
(15114, 4, 0, 'The river takes the whole shore!', 41, 0, 100, 0, 0, 0, 0, 3,
    'Gahz''ranka - Whole shore, heroic (GZ1)'),
(15114, 5, 0, 'The water does not fall as far as it rose.', 41, 0, 100, 0, 0, 0, 0, 3,
    'Gahz''ranka - The tide keeps ground, heroic (GZ11)'),
(15114, 6, 0, '%s thrashes in a frenzy!', 41, 0, 100, 0, 0, 0, 0, 3, 'Gahz''ranka - Hard enrage (GZ13)');
