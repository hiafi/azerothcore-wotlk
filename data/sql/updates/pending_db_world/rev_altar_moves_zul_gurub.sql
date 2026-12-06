-- Zul'Gurub: altar moves from the GM smoke test (user 2026-12-06, spots read with .gps in game; orientations kept,
-- each still faces its priest's floor). Hethiss comes down to the shelf's floor, Shirvallah moves 31 yd east into the
-- corridor, Bethekk 6 yd north-east into the nook's corner.
UPDATE `gameobject` SET `position_x` = -12028.85, `position_y` = -1666.35, `position_z` = 33.98
    WHERE `id` = 301421 AND `guid` = 3014210;
UPDATE `gameobject` SET `position_x` = -11697.25, `position_y` = -1944.48, `position_z` = 56.42
    WHERE `id` = 301423 AND `guid` = 3014230;
UPDATE `gameobject` SET `position_x` = -11492.87, `position_y` = -1600.28, `position_z` = 41.30
    WHERE `id` = 301424 AND `guid` = 3014240;

-- The altar of Shadra was the stock spider egg, the same as the 60 eggs on Mar'li's terrace, so it was hard to find.
-- The egg (301422, still the clickable altar, its display and size unchanged) is raised onto a serpent altar base like
-- the other loa's: Altar of Shadra (base) 301427, GODI 2615 at size 1 (3.24 yd tall), a generic object, not
-- selectable (gameobject_template_addon flags 16), so a click goes to the egg. Upsert: gameobject_template rows are
-- never deleted.
UPDATE `gameobject` SET `position_z` = 134.1 WHERE `id` = 301422 AND `guid` = 3014220;
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301427, 5, 2615, 'Altar of Shadra', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`);
DELETE FROM `gameobject_template_addon` WHERE `entry` = 301427;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301427, 0, 16, 0, 0, 0, 0, 0, 0);
DELETE FROM `gameobject` WHERE `id` = 301427 AND `guid` = 3014270;
INSERT INTO `gameobject` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `position_x`,
    `position_y`, `position_z`, `orientation`, `rotation0`, `rotation1`, `rotation2`, `rotation3`, `spawntimesecs`,
    `animprogress`, `state`, `ScriptName`, `VerifiedBuild`, `Comment`) VALUES
(3014270, 301427, 309, 0, 0, 5, 1, -12260.8, -1687.2, 130.9, 2.08, 0, 0, 0.862404, 0.50622, 300, 100, 1, '', 0,
    'Zul''Gurub: the base under the altar of Shadra''s egg (dressing)');
