-- Uldaman build WP-D5: the Ancient Stone Keeper (7206), the rows dbc-tools cannot declare
-- (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.5 row D5, rules 9, 33 and 35; build spec
-- docs/dungeons/uldaman-rework.md "## Ancient Stone Keeper", Text). His template (boss_ancient_stone_keeper_rework,
-- AIName '', health, immunity 1972, flags), the Sand Storm 7226's unit_flags, the Wind Stalker 301230 and the spells
-- 214910-214921 are apps/dbc-tools source/npcs/uldaman/ancient_stone_keeper.py. His loot is untouched (L-1); his patrol
-- (path 275530 on guid 27553) stays; the two Stone Steward patrols through his hall are stopped by the S0 rev.

-- His SmartAI (RB-6): rows 0 and 1 cast Sand Storms 10132 (near himself) and 10094 (at a random player) every 20 s
-- from 5 s, row 2 moved each summoned storm at random within 10 yd (event 17). Retired: the script summons the storms
-- and moves them. AIName '' turns them off; the rows go so nothing reads them again.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 7206;

-- The Sand Storm 7226 (summoned only by him; no spawn) loses its stock aura 10092 (Harsh Winds 10093 every second, 20
-- Physical, -85% speed, and the 10134 self-confuse proc): the script's lasting zone and its Harsh Winds copy 214916
-- replace it, and the storm wears the cyclone 214914. Guarded: only the stock value is changed.
UPDATE `creature_template_addon` SET `auras` = NULL WHERE `entry` = 7226 AND `auras` = '10092';

-- The texts (all new: SP "Text"). Yells type 14, boss emotes type 41 (rule 2: center-screen and in the raid warning
-- area). Lines 5-12 name a veering gale's first two sides (AncientStoneKeeperLogic.h VeerText: each side in SP's order
-- with its +90 degree veer, then its -90 degree veer).
DELETE FROM `creature_text` WHERE `CreatureID` = 7206 AND `GroupID` BETWEEN 0 AND 13;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(7206, 0, 0, 'The sands keep what is buried here.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Ancient Stone Keeper - aggro'),
(7206, 1, 0, 'The wind turns. Sand howls in from the north!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ancient Stone Keeper - Dust Gale from the north (AK1)'),
(7206, 2, 0, 'The wind turns. Sand howls in from the south!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ancient Stone Keeper - Dust Gale from the south (AK1)'),
(7206, 3, 0, 'The wind turns. Sand howls in from the east!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ancient Stone Keeper - Dust Gale from the east (AK1)'),
(7206, 4, 0, 'The wind turns. Sand howls in from the west!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ancient Stone Keeper - Dust Gale from the west (AK1)'),
(7206, 5, 0, 'The wind turns. Sand howls in from the north, then the west!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ancient Stone Keeper - Veering Gale, north then west (AK1b, heroic)'),
(7206, 6, 0, 'The wind turns. Sand howls in from the north, then the east!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ancient Stone Keeper - Veering Gale, north then east (AK1b, heroic)'),
(7206, 7, 0, 'The wind turns. Sand howls in from the south, then the east!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ancient Stone Keeper - Veering Gale, south then east (AK1b, heroic)'),
(7206, 8, 0, 'The wind turns. Sand howls in from the south, then the west!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ancient Stone Keeper - Veering Gale, south then west (AK1b, heroic)'),
(7206, 9, 0, 'The wind turns. Sand howls in from the east, then the north!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ancient Stone Keeper - Veering Gale, east then north (AK1b, heroic)'),
(7206, 10, 0, 'The wind turns. Sand howls in from the east, then the south!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ancient Stone Keeper - Veering Gale, east then south (AK1b, heroic)'),
(7206, 11, 0, 'The wind turns. Sand howls in from the west, then the south!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ancient Stone Keeper - Veering Gale, west then south (AK1b, heroic)'),
(7206, 12, 0, 'The wind turns. Sand howls in from the west, then the north!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Ancient Stone Keeper - Veering Gale, west then north (AK1b, heroic)'),
(7206, 13, 0, 'The sands... settle...', 14, 0, 100, 0, 0, 0, 0, 0,
    'Ancient Stone Keeper - death');
