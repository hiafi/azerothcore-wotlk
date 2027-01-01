-- The 36 set token vendors are gone: a set token is used by the player, who picks the set in a window. Removes the
-- Haunted (300480-300495), Molten (300670-300685) and Zealot's (300890-300893) vendors: spawns, vendor lists,
-- models and templates. Sorts after rev_zealot_set.sql, which spawns the Zealot's ones. The ids are retired.
DELETE FROM `creature` WHERE `id` BETWEEN 300480 AND 300495 AND `guid` BETWEEN 5300723 AND 5300738;
DELETE FROM `creature` WHERE `id` BETWEEN 300670 AND 300685 AND `guid` BETWEEN 5300741 AND 5300772;
DELETE FROM `creature` WHERE `id` BETWEEN 300890 AND 300893 AND `guid` BETWEEN 5300773 AND 5300776;

DELETE FROM `npc_vendor` WHERE `entry` BETWEEN 300480 AND 300495 OR `entry` BETWEEN 300670 AND 300685
    OR `entry` BETWEEN 300890 AND 300893;

DELETE FROM `creature_template_model` WHERE `CreatureID` BETWEEN 300480 AND 300495
    OR `CreatureID` BETWEEN 300670 AND 300685 OR `CreatureID` BETWEEN 300890 AND 300893;

DELETE FROM `creature_template` WHERE `entry` BETWEEN 300480 AND 300495 OR `entry` BETWEEN 300670 AND 300685
    OR `entry` BETWEEN 300890 AND 300893;
