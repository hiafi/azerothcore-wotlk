-- Molten Core build T1: trash kit A's texts, and what the stock scripts leave behind
-- (.agents/plans/molten-core-build/molten-core-build.HANDOFF.md s3.13). The bindings, creature 302385 and the spells
-- 225880-225899 are apps/dbc-tools rows (source/npcs/molten_core/trash_a.py). Live rows read with SELECT on
-- 2026-12-23: no creature_text row for 302385-302394; creature_text 11671 groups 0 and 1 (the Core Hound's fall and
-- rise) are used as they are. No spawn, path or formation row: those are rev_trash_molten_core.sql's.

-- Molten Giant, Firelord, Flame Imp and Ancient Core Hound run on C++ scripts now: their SmartAI rows, and the
-- Ancient's six random debuffs, would only log errors at the load.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN (11658, 11668, 11669, 11673);
DELETE FROM `smart_scripts` WHERE `source_type` = 9
    AND `entryorguid` IN (1167300, 1167301, 1167302, 1167303, 1167304, 1167305);

-- The Firelord's Incinerate (19396) added flat Fire damage taken on every swing, up to 100 stacks; it would land on
-- every percent hit of the raid.
UPDATE `creature_template_addon` SET `auras` = '' WHERE `entry` = 11668 AND `auras` = '19396';

-- Lava Spawn 302385: the stock line of 12265.
DELETE FROM `creature_text` WHERE `CreatureID` = 302385 AND `GroupID` = 0;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(302385, 0, 0, '%s splits into two new Lava Spawns!', 16, 0, 100, 0, 0, 0, 7570, 0, 'Lava Spawn');
