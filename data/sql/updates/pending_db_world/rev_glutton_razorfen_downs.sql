-- Razorfen Downs build D4: Glutton (8567)
-- (.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.5 D4 digest; build spec
-- docs/dungeons/razorfen-downs-rework.md S:602-745). His template columns, the corpses and the Bile stalker
-- (301982-301987) and spells 221820-221838 are apps/dbc-tools rows (source/npcs/razorfen_downs/glutton.py); the fight
-- is modules/mod-dungeon-bosses src/RazorfenDowns/boss_glutton_rework.cpp. Live rows read with SELECT on 2026-12-12:
-- creature_text 8567 holds groups 0-3 (the aggro and kill yells, sounds 5823 and 5824, which the script keeps; the
-- 50% and 20% hunger emotes, type 16). His SmartAI rows, his patrol path and the hall's crossing patrols are the S0
-- rev's (rev_skeleton_razorfen_downs.sql), so this rev touches no template, spawn, path or SmartAI.

-- Groups 2 and 3 keep the stock text as boss emotes (the meal's warning and VERY hungry); 4-8 the meal naming the
-- corpse, 9 the bite's mark, 10 the bite's yell, 11 Bile's carrier (GluttonLogic.h GluttonTexts; text approval, N20).
DELETE FROM `creature_text` WHERE `CreatureID` = 8567 AND `GroupID` IN (2, 3, 4, 5, 6, 7, 8, 9, 10, 11);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(8567, 2, 0, '%s is getting hungry!', 41, 0, 100, 0, 0, 0, 0, 0, 'Glutton (Razorfen Downs build D4)'),
(8567, 3, 0, '%s is getting VERY hungry!', 41, 0, 100, 0, 0, 0, 0, 0, 'Glutton (Razorfen Downs build D4)'),
(8567, 4, 0, '%s eats the dead quilguard.', 41, 0, 100, 0, 0, 0, 0, 0, 'Glutton (Razorfen Downs build D4)'),
(8567, 5, 0, '%s eats the dead frostweaver.', 41, 0, 100, 0, 0, 0, 0, 0, 'Glutton (Razorfen Downs build D4)'),
(8567, 6, 0, '%s eats the dead tomb fiend.', 41, 0, 100, 0, 0, 0, 0, 0, 'Glutton (Razorfen Downs build D4)'),
(8567, 7, 0, '%s eats the dead ghoul.', 41, 0, 100, 0, 0, 0, 0, 0, 'Glutton (Razorfen Downs build D4)'),
(8567, 8, 0, '%s eats the dead boar.', 41, 0, 100, 0, 0, 0, 0, 0, 'Glutton (Razorfen Downs build D4)'),
(8567, 9, 0, '%s looks at $n hungrily...', 41, 0, 100, 0, 0, 0, 0, 0, 'Glutton (Razorfen Downs build D4)'),
(8567, 10, 0, 'Me eat you now!', 14, 0, 100, 0, 0, 0, 0, 0, 'Glutton (Razorfen Downs build D4)'),
(8567, 11, 0, '%s vomits bile at $n!', 41, 0, 100, 0, 0, 0, 0, 0, 'Glutton (Razorfen Downs build D4)');
