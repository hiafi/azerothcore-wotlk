-- Razorfen Kraul build D2: Death Speaker Jargba (4428), the Stolen Bodies
-- (.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D2 digest; build spec
-- docs/dungeons/razorfen-kraul-rework.md "Death Speaker Jargba", S:246-411). His template binding, spells and the
-- Stolen Body (301882) are apps/dbc-tools rows (source/npcs/razorfen_kraul/death_speaker_jargba.py); the S0 rev drops
-- his stock SmartAI rows (Shadow Bolt 9613 and Dominate Mind 14515, C++ copies now); the fight is
-- modules/mod-dungeon-bosses src/RazorfenKraul/boss_death_speaker_jargba_rework.cpp. His spawn (guid 87400) stays
-- where the stock core has it and the digest hides no trash, so this rev moves and hides nothing. Live rows read with
-- SELECT on 2026-12-10: he has no stock creature_text.

-- His texts (JargbaLogic.h JargbaTexts; rendered by death_speaker_jargba.py TEXTS through _common.creature_text_sql,
-- lib/test_razorfen_kraul_jargba.py pins the two together): 0 aggro, 1 Dominate Mind, 2 the boss emote per body (type
-- 41), 3 a broken hold, 4 death, 5 the heroic fifth body (D2's draft, for the text approval round).
DELETE FROM `creature_text` WHERE `CreatureID` = 4428 AND `GroupID` IN (0, 1, 2, 3, 4, 5);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(4428, 0, 0, 'The dead have spoken your names.', 14, 0, 100, 0, 0, 0, 0, 0, 'Death Speaker Jargba'),
(4428, 1, 0, 'Your flesh is mine. Keep the rest.', 14, 0, 100, 0, 0, 0, 0, 0, 'Death Speaker Jargba'),
(4428, 2, 0, '%s takes $N''s body!', 41, 0, 100, 0, 0, 0, 0, 0, 'Death Speaker Jargba'),
(4428, 3, 0, 'No! Be still!', 14, 0, 100, 0, 0, 0, 0, 0, 'Death Speaker Jargba'),
(4428, 4, 0, 'I hear them... calling.', 14, 0, 100, 0, 0, 0, 0, 0, 'Death Speaker Jargba'),
(4428, 5, 0, 'No body left to go home to. Hush, little spirits.', 14, 0, 100, 0, 0, 0, 0, 0, 'Death Speaker Jargba');
