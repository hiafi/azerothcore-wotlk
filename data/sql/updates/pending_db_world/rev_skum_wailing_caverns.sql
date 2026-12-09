-- Wailing Caverns build WP-D5, Skum (3674): his heroic stalagmites (.agents/plans/wailing-caverns-build/
-- wailing-caverns-build.HANDOFF.md s3.5 D5; docs/dungeons/wailing-caverns-rework.md "Skum", Heroic). The script
-- (boss_skum_rework.cpp, SkumLogic.h GO_STALAGMITE / GO_FALLING_STALACTITE) summons both; no spawn rows. Skum has no
-- text (S: "a thunder lizard, no text"); his SmartAI row is dropped by rev_skeleton_wailing_caverns.sql.
-- 301551 Stalagmite: the drain spot (GENERIC, GODI 5073 Stalagmite01, as the stock GOs 301283 and 301342 use it).
-- 301552 Falling Stalagmite: the ceiling piece over a 2 s marker (GENERIC, GODI 5072 Stalagtite01). Neither can be
-- clicked (flags 0x10). Upsert: gameobject_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301551, 5, 5073, 'Stalagmite', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, '', '', 0),
(301552, 5, 5072, 'Falling Stalagmite', '', '', '', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` BETWEEN 301551 AND 301552;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301551, 0, 16, 0, 0, 0, 0, 0, 0),
(301552, 0, 16, 0, 0, 0, 0, 0, 0);
