-- Uldaman build WP-S0, the skeleton (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.2 items 3 and 8, s7 #13 B,
-- #19 A). The stock instance is replaced at load by modules/mod-dungeon-bosses src/Uldaman/instance_uldaman_rework.cpp
-- (same script name); the stock spell scripts in src/server/scripts/EasternKingdoms/Uldaman/ stay registered.
-- This half (user ruling 2026-11-27) drops section 1's stock SmartAI only: sections 2 and 3 stay stock until their WPs
-- land, each dropping its own boss's rows in its own rev (S0 report). No spawn is added here.
-- DEPLOY ORDER (R-1-FW m-5): this rev must not reach a live DB before mod-dungeon-clear's DC-1 change to its 70/1
-- event (second half). Row 6's drop below keeps Ironaya in her chamber, and today's 70/1 still waits for her in the
-- Keystone hall, so bot clears would stall at Ironaya. Ship it with DC-1 and with D1-D3's bindings (the dbc-tools
-- rows), never alone.

-- The stock combat SmartAI of section 1's bosses, so no boss WP deletes them again: Revelosh 6910 (Lightning Bolt,
-- Chain Lightning), Baelog 6906 (Shoot, Strike), Eric "The Swift" 6907 (Rushing Charge), Olaf 6908 (Shield Slam),
-- Ironaya 7228 (Arcing Smash, Knock Away, War Stomp). Their AIName '' comes with the dbc-tools rows (boss_columns,
-- next to the ScriptName: one owner per column). None has an action list (source type 9) or a SmartAI condition
-- (SELECT 2026-11-27).
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN (6910, 6906, 6907, 6908, 7228);

-- Ironaya stays in her chamber (s7 #13 B): the Keystone 124371 keeps its SmartAI (the gossip, the 27 s timer, the
-- instance data, the Seal's open, her flags removed, her line 0) except row 6, which walked her 63.7 yd out to the
-- Keystone hall. The instance repeats rows 3 and 4 after a reload (s7 #14 A).
DELETE FROM `smart_scripts` WHERE `source_type` = 1 AND `entryorguid` = 124371 AND `id` = 6;

-- The patrols through boss rooms stand still at their own spawns, outside the rooms (s7 #19 A): the two Stonevault
-- Ambushers past Revelosh (27535 path 275350 at 8.2 yd, 27536 path 275360 at 7.5 yd) and the two Stone Stewards by the
-- Ancient Stone Keeper (27471 path 274710 at 4.0 yd, 27473 path 274730 at 19.7 yd). Their waypoint rows stay unused
-- (reversible). The Steward 28365 that walks the section 3 descent (path 283650) stays.
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` IN (27535, 27536, 27471, 27473);
UPDATE `creature` SET `MovementType` = 0, `wander_distance` = 0 WHERE `id` = 7175 AND `guid` IN (27535, 27536);
UPDATE `creature` SET `MovementType` = 0, `wander_distance` = 0 WHERE `id` = 4860 AND `guid` IN (27471, 27473);
