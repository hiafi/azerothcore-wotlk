-- Dire Maul build WP-D11: Stomper Kreeg (14322), North (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md
-- s3.5 D11 digest, s3.8, s7 #33; build spec docs/dungeons/dire-maul-3-north.md "Stomper Kreeg"). His template
-- binding, health and spells are apps/dbc-tools rows (source/npcs/dire_maul/stomper_kreeg.py); the fight is
-- modules/mod-dungeon-bosses src/DireMaul/boss_stomper_kreeg_rework.cpp. Live rows read with SELECT on 2026-12-07.

-- His stock SmartAI goes (the script replaces it, rule 9): row 0 the out of combat random emote state (action lists
-- 1432200-1432202: emote states 10, 12 and 64; the script keeps them on a 20 s idle beat), row 1 Booze Spit 22833,
-- row 2 War Stomp 16740, row 3 Whirlwind 15577, rows 4-6 Drunken Rage 22835, the frenzy emote and Frenzy 8269 at 50%,
-- row 7 the gossip 5721 select closing the window (the script's sGossipSelect keeps it). No conditions referenced
-- them; the gossip menu and its options are not touched.
DELETE FROM `smart_scripts` WHERE `entryorguid` = 14322 AND `source_type` = 0 AND `id` BETWEEN 0 AND 7;
DELETE FROM `smart_scripts` WHERE `entryorguid` BETWEEN 1432200 AND 1432202 AND `source_type` = 9 AND `id` = 0;

-- His lines (KreegLogic.h KreegTexts, 0-based): group 0 is his stock frenzy emote, kept and unused. Yells type 14;
-- the tally a plain emote (type 16), the record of the line the script sends formatted ("Kreeg 2, strangers 3.").
DELETE FROM `creature_text` WHERE `CreatureID` = 14322 AND `GroupID` BETWEEN 1 AND 8;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(14322, 1, 0, 'You not da king! No drinks for you! ...Okay, one drink. Den Kreeg smash.', 14, 0, 100, 0, 0, 0, 0,
    0, 'Stomper Kreeg - aggro'),
(14322, 2, 0, 'ANOTHER ROUND!', 14, 0, 100, 0, 0, 0, 0, 0, 'Stomper Kreeg - SK1 Another Round'),
(14322, 3, 0, 'Dat one Kreeg''s.', 14, 0, 100, 0, 0, 0, 0, 0, 'Stomper Kreeg - SK2 he drinks a mug'),
(14322, 4, 0, 'Hey! Dat Kreeg''s!', 14, 0, 100, 0, 0, 0, 0, 0, 'Stomper Kreeg - SK2 a player drinks a mug'),
(14322, 5, 0, 'Kreeg %d, strangers %d.', 16, 0, 100, 0, 0, 0, 0, 0,
    'Stomper Kreeg - SK2 the tally (record only: the script sends it formatted)'),
(14322, 6, 0, 'HA! Kreeg win! Now Kreeg smash da losers!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Stomper Kreeg - SK7 he wins the tally'),
(14322, 7, 0, 'You... you real drinkers. Kreeg sit down now. Drinks on Kreeg.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Stomper Kreeg - SK7 yield'),
(14322, 8, 0, 'Last... call...', 14, 0, 100, 0, 0, 0, 0, 0, 'Stomper Kreeg - death');

-- SK2 / SK3 the five mugs (KreegLogic.h MugEntry: 301512 + drink): generic objects the script places with each round
-- (GODI 6153, Kreeg's mug, at size 3), named for the drink. Claimed by walking onto them, never by a click: not
-- selectable (flags 0x10). Upsert: gameobject_template rows are never deleted (codestyle-sql not_delete).
INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `IconName`, `castBarCaption`, `unk1`, `size`,
    `Data0`, `Data1`, `Data2`, `Data3`, `Data4`, `Data5`, `Data6`, `Data7`, `Data8`, `Data9`, `Data10`, `Data11`,
    `Data12`, `Data13`, `Data14`, `Data15`, `Data16`, `Data17`, `Data18`, `Data19`, `Data20`, `Data21`, `Data22`,
    `Data23`, `AIName`, `ScriptName`, `VerifiedBuild`) VALUES
(301512, 5, 6153, 'Gordok Green Grog', '', '', '', 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, '', '', 0),
(301513, 5, 6153, 'Kreeg''s Stout Beatdown', '', '', '', 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, '', '', 0),
(301514, 5, 6153, 'Volatile Rum', '', '', '', 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, '', '', 0),
(301515, 5, 6153, 'Molasses Firewater', '', '', '', 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, '', '', 0),
(301516, 5, 6153, 'Evermurky', '', '', '', 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, '', '', 0)
ON DUPLICATE KEY UPDATE `type` = VALUES(`type`), `displayId` = VALUES(`displayId`), `name` = VALUES(`name`),
    `size` = VALUES(`size`), `AIName` = VALUES(`AIName`), `ScriptName` = VALUES(`ScriptName`);
DELETE FROM `gameobject_template_addon` WHERE `entry` BETWEEN 301512 AND 301516;
INSERT INTO `gameobject_template_addon` (`entry`, `faction`, `flags`, `mingold`, `maxgold`, `artkit0`, `artkit1`,
    `artkit2`, `artkit3`) VALUES
(301512, 0, 16, 0, 0, 0, 0, 0, 0),
(301513, 0, 16, 0, 0, 0, 0, 0, 0),
(301514, 0, 16, 0, 0, 0, 0, 0, 0),
(301515, 0, 16, 0, 0, 0, 0, 0, 0),
(301516, 0, 16, 0, 0, 0, 0, 0, 0);
