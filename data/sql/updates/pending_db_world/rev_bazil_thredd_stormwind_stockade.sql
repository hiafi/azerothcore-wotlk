-- Stormwind Stockade build WP-D6, Bazil Thredd
-- (.agents/plans/stormwind-stockade-build/stormwind-stockade-build.HANDOFF.md s3.5 D6 digest; build spec
-- docs/dungeons/stormwind-stockade-rework.md "Bazil Thredd" Text table). His binding, the Stockade Rioter 301526 and
-- the spells 216870-216888 are apps/dbc-tools rows (source/npcs/stormwind_stockade/bazil_thredd.py); the S0 rev already
-- drops his stock SmartAI rows 0-3. Stock creature_text group 0 (the nine aggro lines) stays; groups 9-13 are D6's
-- (BazilLogic.h BazilTexts); 14-17 are the hard mode's (WP-D6H's own rev). No guard lines (the shared guard entries'
-- band 50-59, the orchestrator's per-boss bands, is left unused by D6).
DELETE FROM `creature_text` WHERE `CreatureID` = 1716 AND `GroupID` BETWEEN 9 AND 13;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(1716, 9, 0, 'To me, brothers! Death to the Warden''s men!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Bazil Thredd - Rally (BT1)'),
(1716, 10, 0, '%s palms a smoke bomb!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Bazil Thredd - Smoke Bomb (BT2)'),
(1716, 11, 0, '%s vanishes into the smoke. $n is marked!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Bazil Thredd - Out of the Smoke (BT4)'),
(1716, 12, 0, '%s raises both blades!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Bazil Thredd - Flurry (BT6)'),
(1716, 13, 0, 'Every cell! Every man! Now!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Bazil Thredd - the Last Rally (BT1, 50%)');
