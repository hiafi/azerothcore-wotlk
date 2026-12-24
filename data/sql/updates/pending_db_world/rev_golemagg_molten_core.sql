-- Molten Core build D8: Golemagg's texts and the addon auras of him and his dogs
-- (.agents/plans/molten-core-build/molten-core-build.HANDOFF.md s3.7; docs/dungeons/molten-core-golemagg-rework.md
-- "Stock kit" and "Lines"). Spells 225480-225490 and the two script bindings are apps/dbc-tools rows
-- (source/npcs/molten_core/golemagg.py). Live rows read with SELECT on 2026-12-23: no creature_text for 11988; the
-- addon auras were '13879 18943 20556' (11988) and '12787 20553' (11672).

-- His five raid emotes; the script says them. The Core Rager keeps its stock line (11672, group 0).
DELETE FROM `creature_text` WHERE `CreatureID` = 11988 AND `GroupID` IN (0, 1, 2, 3, 4);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(11988, 0, 0, '%s begins to harden into slag!', 41, 0, 100, 0, 0, 0, 0, 3, 'Golemagg - raid emote'),
(11988, 1, 0, '%s begins to burn white-hot!', 41, 0, 100, 0, 0, 0, 0, 3, 'Golemagg - raid emote'),
(11988, 2, 0, '%s begins to crack open!', 41, 0, 100, 0, 0, 0, 0, 3, 'Golemagg - raid emote'),
(11988, 3, 0, '%s begins to sic a Core Rager on $n!', 41, 0, 100, 0, 0, 0, 0, 3, 'Golemagg - raid emote'),
(11988, 4, 0, '%s begins to glow hotter than before!', 41, 0, 100, 0, 0, 0, 0, 3, 'Golemagg - raid emote');

-- Magma Splash's proc (13879) and Double Attack (18943) leave him, Thrash (12787) leaves the dogs. Golemagg's Trust
-- stays.
UPDATE `creature_template_addon` SET `auras` = '20556' WHERE `entry` = 11988;
UPDATE `creature_template_addon` SET `auras` = '20553' WHERE `entry` = 11672;
