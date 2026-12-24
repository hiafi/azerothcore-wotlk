-- Molten Core build D4: Garr (12057): his two new emotes, and the eight Firesworn (12099) round him
-- (docs/dungeons/molten-core-garr-rework.md; .agents/plans/molten-core-build/molten-core-build.HANDOFF.md s3.7). The
-- two script bindings and spells 225160-225171 are apps/dbc-tools rows (source/npcs/molten_core/garr.py). Live rows
-- read with SELECT on 2026-12-23: he is guid 56609, 12057 has text group 0 alone, the addon auras of 12099 were
-- '8876 15733', 16399 stood on 56628's very spot, and 16399 and 56619 were the two of the eight without a
-- linked_respawn row to him.

-- The reforge and the close (heroic). Group 0 stays the stock emote: it is said at every call.
-- lib/test_mcore_garr.py renders the same text.
DELETE FROM `creature_text` WHERE `CreatureID` = 12057 AND `GroupID` IN (1, 2);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12057, 1, 0, '%s begins to forge his Firesworn anew!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D4: Garr'),
(12057, 2, 0, '%s begins to close his cracks!', 41, 0, 100, 0, 0, 0, 0, 3, 'Molten Core D4: Garr');

-- Thrash (8876) and the Immolate proc (15733) leave the Firesworn: melee only.
UPDATE `creature_template_addon` SET `auras` = '' WHERE `entry` = 12099;

-- Two stood in one: this one takes the gap east of him.
UPDATE `creature` SET `position_x` = 701, `position_y` = -497.7, `position_z` = -214.3
WHERE `guid` = 16399 AND `id` = 12099;

-- All eight stay down with him.
DELETE FROM `linked_respawn` WHERE `guid` IN (16399, 56619) AND `linkType` = 0;
INSERT INTO `linked_respawn` (`guid`, `linkedGuid`, `linkType`) VALUES
(16399, 56609, 0),
(56619, 56609, 0);
