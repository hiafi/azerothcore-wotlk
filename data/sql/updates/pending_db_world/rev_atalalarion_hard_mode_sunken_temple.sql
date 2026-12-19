-- Sunken Temple build WP-D7H, The Wardens Return (Atal'alarion 8580's hard mode)
-- (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D7H; build spec
-- docs/dungeons/sunken-temple-rework.md S:1650-1702). The C++ is modules/mod-dungeon-bosses src/SunkenTemple
-- atalalarion_hard_mode.cpp; the pit Defenders 302195-302200 and the feathers 224370-224375 are apps/dbc-tools
-- source/npcs/sunken_temple/atalalarion_hard_mode.py. The trigger (the six statues) is the S0 instance's; no spawn is
-- inserted, moved or deleted here.

-- His hard mode lines (rule 99), groups 10-13 (D7 owns 0-9; WardensReturnLogic.h WardensReturnTexts): a pit Defender
-- lands (yell), one dies (boss emote, %s is his name), one dies inside 15 s (yell), the sixth dies (yell). Group 0, the
-- stock banishment yell, is the arming's and stays. Rendered by _common.creature_text_sql.
DELETE FROM `creature_text` WHERE `CreatureID` = 8580 AND `GroupID` IN (10, 11, 12, 13);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(8580, 10, 0, 'My jailers. Come down and die with them.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Atal''alarion (Sunken Temple build D7H)'),
(8580, 11, 0, '%s takes the fallen Defender''s power!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Atal''alarion (Sunken Temple build D7H)'),
(8580, 12, 0, 'Break them faster!', 14, 0, 100, 0, 0, 0, 0, 0, 'Atal''alarion (Sunken Temple build D7H)'),
(8580, 13, 0, 'Six jailers, six chains, all spent.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Atal''alarion (Sunken Temple build D7H)');
