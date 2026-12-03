-- T1 world bosses WS0 (HANDOFF section 3.2 items 1 and 8; section 7 #1 A, #28 A): the rework ScriptNames and the 3 day
-- respawn on both spawn rows (ruling 51). The stock boss_azuregos script and its two spell scripts stay registered and
-- unused. Lord Kazzak's SmartAI rows and AIName belong to W2's rev (the ScriptName wins over AIName meanwhile). The
-- spawns stay in game event 202 (bundle zul_gurub, closed: section 7 #29 A).
UPDATE `creature_template` SET `ScriptName` = 'boss_azuregos_rework'
WHERE `entry` = 6109 AND `ScriptName` = 'boss_azuregos';
UPDATE `creature_template` SET `ScriptName` = 'boss_lord_kazzak_rework'
WHERE `entry` = 12397 AND `ScriptName` = '';
UPDATE `creature` SET `spawntimesecs` = 259200 WHERE `id` = 6109 AND `guid` = 52349;
UPDATE `creature` SET `spawntimesecs` = 259200 WHERE `id` = 12397 AND `guid` = 5300002;
