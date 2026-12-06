-- Zul'Gurub build WP-D3: High Priestess Mar'li (14510), the rows dbc-tools does not declare
-- (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.3, s3.5 rules 9, 35, s7 #20 A, Df-26, Df-27; build
-- spec docs/dungeons/zul-gurub-rework.md "High Priestess Mar'li", Lines). Her ScriptName, the Spawn of Mar'li's, the
-- Silk Cocoon 301420, the heroic adds 301421-301424 and the spells 215600-215623 are apps/dbc-tools
-- source/npcs/zul_gurub/marli.py.

-- Her new lines (rule 35: the stock groups 0-4 are untouched and keep their sounds and BroadcastTextIds; groups 10-12
-- are reserved for the hard mode, D3H). Boss emotes, type 41, reach the whole instance (Df-27: TextRange 3).
DELETE FROM `creature_text` WHERE `CreatureID` = 14510 AND `GroupID` BETWEEN 5 AND 9;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14510, 5, 0, '%s wraps $n in silk!', 41, 0, 100, 0, 0, 0, 0, 3, 'High Priestess Mar''li - Cocoon (ML2)'),
(14510, 6, 0, 'The egg field stirs!', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Mar''li - the mixed wave (ML10, heroic)'),
(14510, 7, 0, '%s turns to feed on $n!', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Mar''li - the mother feeds (ML13, heroic)'),
(14510, 8, 0, '$n is given to the brood!', 41, 0, 100, 0, 0, 0, 0, 3,
    'High Priestess Mar''li - a cocoon reaches the nest (ML14, heroic)'),
(14510, 9, 0, 'The whole brood wakes!', 41, 0, 100, 0, 0, 0, 0, 3, 'High Priestess Mar''li - hard enrage (ML20)');

-- Section 7 #20 A: the 100 stock Spider Eggs (179985, type 10 goober casting 24081 Summon Spawn of Mar'li) stay as
-- dressing and become unclickable (GO_FLAG_NOT_SELECTABLE 0x10), so no player hatches a stray Spawn on her floor. The
-- brood hatches by script at the field's centroid; the hard enrage opens the 17 eggs within 30 yd of it (their state
-- only; the script sets it back at the fight's end). The template is used on map 309 only (100 spawns, SELECT
-- 2026-12-03).
UPDATE `gameobject_template_addon` SET `flags` = `flags` | 16 WHERE `entry` = 179985;

-- Df-26, RB-10: the attackable heroic adds' stock displays had no model info (radius and reach 0, SELECT 2026-12-03):
-- the Brood Webber (NerubianCaster, CDI 23569) and the Brood Leaper (GiantSpider x1.5, CDI 18831). Guesses at object
-- scale 1, checked in the playtest; Gender and the rest as live. CDI 16213 (the cocoon, 1.0 / 1.0), 957 and 963 already
-- have rows.
DELETE FROM `creature_model_info` WHERE `DisplayID` IN (23569, 18831);
INSERT INTO `creature_model_info` (`DisplayID`, `BoundingRadius`, `CombatReach`, `Gender`, `DisplayID_Other_Gender`,
    `VerifiedBuild`) VALUES
(23569, 1.0, 1.5, 2, 0, 0),
(18831, 1.5, 2.0, 1, 0, 0);
