-- Maraudon build WP-S0, the skeleton (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.2 "Spawns", s7 #1 A,
-- #6 A, #13 A, #14 A, #18 A, #24 B, rulings 3, 5 and 6). The stock instance is replaced at load by
-- modules/mod-dungeon-bosses src/Maraudon/instance_maraudon_rework.cpp (same script name); the stock files in
-- src/server/scripts/Kalimdor/Maraudon/ stay as they are. The boss bindings (ScriptName, AIName '', health, immunity,
-- flags) are dbc-tools rows (source/npcs/maraudon/). No spawn is inserted or deleted here; no formation, pool or game
-- event row names any guid below (SELECT 2026-12-17).

-- Noxxion 13282's stock SmartAI rows 2 to 11 (the split into Spawns, its counter and unit flag, the Corruption Spewer's
-- GO state and the instance data 0 write at his death, the minion cleanup on reset): the rework script and the
-- instance carry them (the Spewer opens at his slot's DONE). Rows 0 and 1 (Toxic Volley, Uppercut) are inert under the
-- C++ binding and stay as the stock reference D1 reads. No action list; row 6's one condition (SourceGroup 7: "run
-- action if invoker is alive") goes with it (SELECT 2026-12-17).
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 13282 AND `id` BETWEEN 2 AND 11;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceEntry` = 13282 AND `SourceId` = 0
    AND `SourceGroup` = 7;

-- Meshlok the Harvester 12237: his stock row 0 (on AI initialize: despawn in 0.5 s) goes; the instance rolls the rare
-- now (15% present, saved; s7 #13 A).
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 12237 AND `id` = 0;

-- Meshlok's spawn moves from his patrol to ruling 5's point (MaraudonRework.h kMeshlokSpot, the user's .gps) and stands
-- still: his 15-point path 2035060 goes.
UPDATE `creature` SET `position_x` = 763.11, `position_y` = -96.49, `position_z` = -56.33, `orientation` = 2.999,
    `MovementType` = 0 WHERE `id` = 12237 AND `guid` = 203506;
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 203506;
DELETE FROM `waypoint_data` WHERE `id` = 2035060;

-- Rotgrip 13596 leaves the deep pool for ruling 3's point at the head of Pristine Waters (kRotgripSpot, the user's
-- .gps; Pristine's first boss) and stands still: his 6-point path 890020 goes.
UPDATE `creature` SET `position_x` = 348.378, `position_y` = -2.967, `position_z` = -130.978, `orientation` = 6.228,
    `MovementType` = 0 WHERE `id` = 13596 AND `guid` = 89002;
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 89002;
DELETE FROM `waypoint_data` WHERE `id` = 890020;

-- Tinkerer Gizlock 13601 moves to ruling 6's ledge (kGizlockSpot, the user's .gps; s7 #18 A); he already stands
-- still (MovementType 0, no path).
UPDATE `creature` SET `position_x` = 137.28, `position_y` = -366.16, `position_z` = -175.49, `orientation` = 5.945
    WHERE `id` = 13601 AND `guid` = 56538;

-- The four Subterranean Diemetradons 13323 at Gizlock's new ledge are hidden, never deleted (rule 95; spawnMask 0, so
-- the heroic emitter's `| 2` leaves them hidden).
UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 13323 AND `guid` IN (56539, 56540, 56541, 56542);

-- Princess Theradras 12201 keeps her stock spawn (s7 #24 B) and stands still on her platform: her 4-point path 553420
-- goes.
UPDATE `creature` SET `MovementType` = 0 WHERE `id` = 12201 AND `guid` = 55342;
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 55342;
DELETE FROM `waypoint_data` WHERE `id` = 553420;

-- The hard mode's ghosts (s7 #14 A): the Spirit of Veng 12243 (71-point path 539700) and the Spirit of Maraudos 12242
-- (4-point path 546840) stand at their stock spawns, where the players find them.
UPDATE `creature` SET `MovementType` = 0 WHERE `id` = 12243 AND `guid` = 53970;
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 53970;
DELETE FROM `waypoint_data` WHERE `id` = 539700;
UPDATE `creature` SET `MovementType` = 0 WHERE `id` = 12242 AND `guid` = 54684;
UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 54684;
DELETE FROM `waypoint_data` WHERE `id` = 546840;
