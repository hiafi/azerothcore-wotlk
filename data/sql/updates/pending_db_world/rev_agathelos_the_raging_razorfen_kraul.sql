-- Razorfen Kraul build D6: Agathelos the Raging (4422)
-- (.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D6 digest; build spec
-- docs/dungeons/razorfen-kraul-rework.md "Agathelos the Raging"). His binding and spells 220670-220683 are
-- apps/dbc-tools rows (source/npcs/razorfen_kraul/agathelos_the_raging.py); the S0 rev drops his stock SmartAI; the
-- fight and the walk to the hall center are modules/mod-dungeon-bosses
-- src/RazorfenKraul/boss_agathelos_the_raging_rework.cpp. Live rows read with SELECT on 2026-12-10: creature_text 4422
-- holds only group 0 ("%s goes into a frenzy!", type 16), kept for the 25% enrage (13 columns). His spawn 87486 and
-- its pen patrol (creature_addon path 874860) stay: the script turns the patrol off when the door opens.

-- His three boss emotes (groups 1-3: Gore, Tusk Sweep, Rampage).
DELETE FROM `creature_text` WHERE `CreatureID` = 4422 AND `GroupID` IN (1, 2, 3);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(4422, 1, 0, '%s lowers his tusks.', 41, 0, 100, 0, 0, 0, 0, 0, 'Agathelos the Raging (Razorfen Kraul build D6)'),
(4422, 2, 0, '%s swings his head wide!', 41, 0, 100, 0, 0, 0, 0, 0, 'Agathelos the Raging (Razorfen Kraul build D6)'),
(4422, 3, 0, '%s goes on a rampage!', 41, 0, 100, 0, 0, 0, 0, 0, 'Agathelos the Raging (Razorfen Kraul build D6)');
