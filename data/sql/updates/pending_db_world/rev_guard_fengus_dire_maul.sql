-- Dire Maul build WP-D12: Guard Fengus (14321), North (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md
-- s3.5 D12 digest, s3.8, s7 #25 A; build spec docs/dungeons/dire-maul-3-north.md "Guard Fengus"). His template
-- binding, health, immunity set and spells are apps/dbc-tools rows (source/npcs/dire_maul/guard_fengus.py); the fight
-- is modules/mod-dungeon-bosses src/DireMaul/boss_guard_fengus_rework.cpp. Live rows read with SELECT on 2026-12-07.

-- His stock SmartAI goes (the script replaces it, rule 9): rows 0 to 7 (Shield Charge 15749, Shield Bash 11972,
-- Strike 15580, Frenzy 8269, the frenzy emote, the call for help, the instance data word 4 and the gossip select on
-- menu 5734). The gossip buff (Fengus' Ferocity 22817, menu 5734 option 0) is the script's sGossipSelect once he has
-- yielded; the menu's conditions (types 14 and 15: the aura absent, level 63 or lower) stay stock.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 14321 AND `source_type` = 0 AND `id` BETWEEN 0 AND 7;

-- His immunity set: the stock -248 without ROOT (1 << 7), SNARE (1 << 11), FREEZE (1 << 13) and DAZE (1 << 27), so
-- slows, roots, stuns and knockbacks all land and Shrug It Off counts them (GF3; no STUN bit, as -248). Interrupts
-- and silences as -248. Live max is 1975 (checked 2026-12-07); nothing pending uses 1976.
DELETE FROM `creature_immunities` WHERE `ID` = 1976;
INSERT INTO `creature_immunities` (`ID`, `SchoolMask`, `DispelTypeMask`, `MechanicsMask`, `Effects`, `Auras`,
    `ImmuneAoE`, `ImmuneChain`, `Comment`) VALUES
(1976, 0, 0, 1091978806, '', '', 0, 0, 'Dire Maul Guard Fengus: -248 without root, snare, freeze and daze');

-- His texts (FengusLogic.h FengusTexts, 0-based). Group 0, the stock frenzy emote (broadcast 38630), is kept unused.
-- Boss emotes are type 41 (center-screen and in the raid warning area).
DELETE FROM `creature_text` WHERE `CreatureID` = 14321 AND `GroupID` BETWEEN 1 AND 7;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14321, 1, 0, 'Fengus smell you. Fengus ALWAYS smell you.', 14, 0, 100, 0, 0, 0, 0, 0, 'Guard Fengus - aggro'),
(14321, 2, 0, 'You! Fengus chase YOU now!', 14, 0, 100, 0, 0, 0, 0, 0, 'Guard Fengus - GF1 the chase'),
(14321, 3, 0, 'Dat not work twice!', 14, 0, 100, 0, 0, 0, 0, 0, 'Guard Fengus - GF3 Shrug It Off'),
(14321, 4, 0, '%s doubles over, out of breath.', 41, 0, 100, 0, 0, 0, 0, 0, 'Guard Fengus - GF5 Winded'),
(14321, 5, 0, 'More! MORE!', 14, 0, 100, 0, 0, 0, 0, 0, 'Guard Fengus - GF6 Blood in the Air (heroic)'),
(14321, 6, 0, 'Stop... stop. You too fast for Fengus. Take da key.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Guard Fengus - GF7 the yield'),
(14321, 7, 0, 'Fengus... tired...', 14, 0, 100, 0, 0, 0, 0, 0, 'Guard Fengus - death');

-- s7 #25 A: his patrol (path 2480790, 29 nodes) is trimmed to the courtyard floor. Kept: nodes 1, 9 to 12 and 23 to 29
-- (z 11.2 to 12.2), renumbered 1 to 12 in walking order; dropped: nodes 2 to 8 and 13 to 22 (the legs down to the
-- lower floor at z 2.8, outside his leash band 9 to 14; node 8 repeated node 1, node 22 repeated node 12). The path
-- loops back from the last node to the first along the courtyard.
DELETE FROM `waypoint_data` WHERE `id` = 2480790;
INSERT INTO `waypoint_data` (`id`, `point`, `position_x`, `position_y`, `position_z`, `orientation`, `velocity`,
    `delay`, `smoothTransition`, `move_type`, `action`, `action_chance`, `wpguid`) VALUES
(2480790, 1, 316.544, 258.267, 11.224, NULL, 0, 0, 0, 0, 0, 100, 0),
(2480790, 2, 352.225, 259.882, 11.2058, NULL, 0, 0, 0, 0, 0, 100, 0),
(2480790, 3, 379.29, 259.856, 11.4396, NULL, 0, 0, 0, 0, 0, 100, 0),
(2480790, 4, 383.125, 280.371, 12.2359, NULL, 0, 0, 0, 0, 0, 100, 0),
(2480790, 5, 384.398, 315.244, 11.212, NULL, 0, 0, 0, 0, 0, 100, 0),
(2480790, 6, 385.826, 281.056, 12.2359, NULL, 0, 0, 0, 0, 0, 100, 0),
(2480790, 7, 385.666, 260.202, 11.4396, NULL, 0, 0, 0, 0, 0, 100, 0),
(2480790, 8, 407.447, 256.024, 12.2342, NULL, 0, 0, 0, 0, 0, 100, 0),
(2480790, 9, 444.092, 255.388, 11.2098, NULL, 0, 0, 0, 0, 0, 100, 0),
(2480790, 10, 407.48, 258.508, 12.2342, NULL, 0, 0, 0, 0, 0, 100, 0),
(2480790, 11, 384.614, 256.412, 11.4396, NULL, 0, 0, 0, 0, 0, 100, 0),
(2480790, 12, 358.866, 258.309, 12.2341, NULL, 0, 0, 0, 0, 0, 100, 0);
