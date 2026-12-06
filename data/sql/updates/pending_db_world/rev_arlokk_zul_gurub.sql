-- Zul'Gurub build WP-D5: High Priestess Arlokk (14515), the rows dbc-tools cannot declare
-- (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.5, s7 #18 A, s3.5 rules 2 and 35; build spec
-- docs/dungeons/zul-gurub-rework.md "## High Priestess Arlokk", Lines). Her template (boss_arlokk_rework, AIName '',
-- her troll display copy), the prowler, clone and burst templates 301445-301447 and the spells 215800-215824 are
-- apps/dbc-tools source/npcs/zul_gurub/arlokk.py.

-- Her lines (SPEC "Lines"): yells (type 14) and raid boss emotes (type 41) reaching the whole instance (TextRange 3,
-- Df-27). The stock groups 0, 1 and 2 stay as they are (rule 35); groups 3, 4 and 13 reuse their broadcast texts
-- (10461 with sound 8416, 10472, 10450 with sound 8412).
DELETE FROM `creature_text` WHERE `CreatureID` = 14515 AND `GroupID` BETWEEN 3 AND 13;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14515, 3, 0, 'Bethekk, your priestess calls upon your might!', 14, 0, 100, 0, 0, 8416, 10461, 3,
    'High Priestess Arlokk - Pull (stock group 0)'),
(14515, 4, 0, 'Feast on $n, my pretties!', 14, 0, 100, 0, 0, 0, 10472, 3,
    'High Priestess Arlokk - Mark of Arlokk (AR1, stock group 1)'),
(14515, 5, 0, '%s slips into the shadows.', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Arlokk - Vanish (AR2)'),
(14515, 6, 0, '%s is found! She readies to ravage.', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Arlokk - Found, Ravage (AR3)'),
(14515, 7, 0, '%s is found! She readies to scatter.', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Arlokk - Found, Scatter the Herd (AR4)'),
(14515, 8, 0, '%s is found! She readies to pounce.', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Arlokk - Found, Pounce (AR5)'),
(14515, 9, 0, '%s strikes from the dark!', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Arlokk - The strike, not found (AR2)'),
(14515, 10, 0, 'The gong lays the shadows bare!', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Arlokk - A gong (AR8)'),
(14515, 11, 0, 'The shadows around %s split.', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Arlokk - Shadow clones (AR10, heroic)'),
(14515, 12, 0, '%s will wait no longer!', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Arlokk - Hard enrage (AR18)'),
(14515, 13, 0, 'At last, I am free of the Soulflayer!', 14, 0, 100, 0, 0, 8412, 10450, 3,
    'High Priestess Arlokk - Death (stock group 2)');

-- Section 7 #18 A: the second gong. The stock gallery gong 180386 (guid 28666) sits 8 yd above the plaza, reachable
-- only from outside the closed door (NAVMESH misfit 5); it stays as scenery. A new Gong of Bethekk stands on the plaza
-- floor at that pillar's base: a goober like the stock gong 180526 (no lock, no event, 3 s close), the stock gong's
-- model (_visuals GODI_GONG 1827). Upsert: gameobject_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301425, 10, 1827, 'Gong of Bethekk', '', '', '', 1, 0, 0, 0, 3000, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, '', 'go_zg_gong_of_bethekk', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `Data0` = VALUES(`Data0`), `Data1` = VALUES(`Data1`), `Data2` = VALUES(`Data2`),
    `Data3` = VALUES(`Data3`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` = 301425;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301425, 0, 0, 0, 0, 0, 0, 0, 0);

-- The floor gong on map 309, normal and heroic (spawnMask 5: the raid heroic bit 4, rule 10), at the gallery pillar's
-- base (-11516.2, -1648.1) [navmesh estimate; the playtest's .gps list], facing as the gallery gong does.
DELETE FROM `gameobject` WHERE `id` = 301425 AND `guid` = 3014250;
INSERT INTO `gameobject` (`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `position_x`,
    `position_y`, `position_z`, `orientation`, `rotation0`, `rotation1`, `rotation2`, `rotation3`, `spawntimesecs`,
    `animprogress`, `state`, `ScriptName`, `VerifiedBuild`, `Comment`) VALUES
(3014250, 301425, 309, 0, 0, 5, 1, -11516.2, -1648.1, 41.5, 1.66679, 0, 0, 0.740218, 0.672367, 300, 100, 1, '', 0,
    'Zul''Gurub build: the floor Gong of Bethekk (Arlokk, section 7 #18 A)');

-- The stock Gong of Bethekk 180526 (guid 28667, the spur's tip) answers to the rework: go_zg_gong_of_bethekk summons
-- her out of the fight (the stock behavior) and reveals in it (AR8). The stock go_gong_of_bethekk stays registered.
UPDATE `gameobject_template` SET `ScriptName` = 'go_zg_gong_of_bethekk' WHERE `entry` = 180526;

-- AR6: the prowlers slip in at a walk. Their chase (npc_zg_arlokk_prowler: MoveChase on the Mark) walks while the
-- prowler walks (CreatureChaseMovementType CanWalk = 1); ground and swim as the stock prowler 15101.
DELETE FROM `creature_template_movement` WHERE `CreatureId` = 301445;
INSERT INTO `creature_template_movement` (`CreatureId`, `Ground`, `Swim`, `Flight`, `Rooted`, `Chase`, `Random`,
    `InteractionPauseTimer`) VALUES
(301445, 1, 1, 0, 0, 1, 0, NULL);
