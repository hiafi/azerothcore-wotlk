-- Roughshod Pike 175886: rev_blackrock_spire_loot_cuts.sql deleted its loot (13340) and its spawns but kept the
-- template, so startup logs a missing gameobject_loot_template entry. Clear the loot id.
UPDATE `gameobject_template` SET `Data1` = 0 WHERE `entry` = 175886;
