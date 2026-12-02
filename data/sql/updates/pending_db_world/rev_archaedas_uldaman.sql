-- Uldaman build WP-D9: Archaedas (2748) and his walkers, the rows dbc-tools cannot declare
-- (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.5 row D9, rules 9, 21, 33, 41, 42; s7 #18 A, #22 A; build
-- spec docs/dungeons/uldaman-rework.md "Archaedas", Text). His template (boss_archaedas_rework, AIName '', health,
-- immunity 1972, flags), the walkers' (npc_uldaman_earthen_walker, AIName '', not selectable, not attackable), the lane
-- stalker 301255 and the spells 215070-215083 are apps/dbc-tools source/npcs/uldaman/archaedas.py. His loot and
-- equipment are untouched. Ship it with that binding (the script replaces every row dropped here), never alone.

-- The stock SmartAI (RB-6, s7 #18 A; no action list, no SmartAI condition: SELECT 2026-11-27):
--   2748 Archaedas (29 rows): Stoned on reset, the altar's wake (SetData 1 1: the look 10347, 4 s, the attack), the
--     aggro and kill lines, 70% Awaken Earthen Guardians 10252, 40% Awaken Vault Warder 10258, Awaken Earthen Dwarf
--     10259 every 10 s, Ground Tremor 6524, the stored walker lists respawned on reset, instance data 2 = 0 at home and
--     3 at death, Destroy Earthen Guards 10604 and the despawn rows. All are boss_archaedas_rework's now (the altar's
--     stock spell script 10340 and its #8024 guard stay: rule 41).
--   7076 Earthen Guardian, 7077 Earthen Hallshaper, 7309 Earthen Custodian, 10120 Vault Warder (6, 6, 5, 6 rows):
--     Stoned on reset, woken by the awaken spells into a zone-wide fight, Whirlwind 17207, Reconstruct 10260 (it healed
--     him) and Trample 5568. They are npc_uldaman_earthen_walker's now: bodies he drives, never fighting.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN (2748, 7076, 7077, 7309, 10120);

-- The two Vault Warders standing in the west corridor beyond the lower door (59.7 yd out) get posts in the two door
-- gaps (s7 #22 A, UldamanRework.h kWarderPosts [2] and [3]), so all four come from the doors at 40%: 33504 to the lower
-- door's gap (74.3, 258.6), 33535 to the Vault's (134.0, 286.8), each facing him. The two alcove Warders (33544, 33549)
-- keep their stock spots. Guarded by entry (rule 21); spawnMask is WP-H's heroic rollout (map 70: 3).
UPDATE `creature` SET `position_x` = 74.3, `position_y` = 258.6, `position_z` = -52.1147, `orientation` = 0.428
    WHERE `guid` = 33504 AND `id` = 10120;
UPDATE `creature` SET `position_x` = 134.0, `position_y` = 286.8, `position_z` = -52.1147, `orientation` = 3.596
    WHERE `guid` = 33535 AND `id` = 10120;

-- The texts. The stock groups 0 to 3 (the pull, 70%, 40%, the kill: yells with their sounds) stay as they are
-- (rule 33). New: the wake emote (AR1), the Tremor emote (AR4), the hard mode's pull yell (said in place of line 0 when
-- the pull is armed; s3.7) and his death yell. Groups 7 to 10 are the hard mode's (D9H's rev). Boss emotes are type 41
-- (rule 2).
DELETE FROM `creature_text` WHERE `CreatureID` = 2748 AND `GroupID` IN (4, 5, 6, 11);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(2748, 4, 0, '%s raises a hand, and the stone of the hall stirs!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Archaedas - Wake the Hall (AR1)'),
(2748, 5, 0, '%s stamps, and the floor heaves!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Archaedas - Tremor (AR4)'),
(2748, 6, 0, 'Ironaya warned me. The Makers\' light is mine to wield!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Archaedas - the hard mode pull (The Makers\' Lights)'),
(2748, 11, 0, 'The Disks... guard them...', 14, 0, 100, 0, 0, 0, 0, 0,
    'Archaedas - death');
