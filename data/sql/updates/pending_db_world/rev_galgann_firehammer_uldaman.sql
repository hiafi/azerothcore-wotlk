-- Uldaman build WP-D6: Galgann Firehammer (7291), the rows dbc-tools cannot declare
-- (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.5 row D6, rules 9, 33 and 35; build spec
-- docs/dungeons/uldaman-rework.md "## Galgann Firehammer", Text). His template (boss_galgann_firehammer_rework, AIName
-- '', health, immunity 1972, flags), the Blasting Charge 301235, the Lit Fuse 301236 and the spells 214950-214964 are
-- apps/dbc-tools source/npcs/uldaman/galgann_firehammer.py. His loot is untouched (L-1); his two Geologists stay stock
-- (the bot clear pulls them first, DC-2).

-- His SmartAI (RB-6): row 0 said line 0 on aggro (the script says it now), rows 1-4 cast Amplify Flames 9482, Fire
-- Nova 11969, Flame Lash 3356 and Flame Shock 8053 every 20 s (retired as casts; Amplify Flames is the copy 214962).
-- AIName '' turns them off; the rows go so nothing reads them again.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 7291;

-- The texts: line 0 is stock ("By Thaurissan's beard! Slay them!", kept); SP's lines 1-5 are new. Yells type 14, boss
-- emotes type 41 (rule 2: center-screen and in the raid warning area).
DELETE FROM `creature_text` WHERE `CreatureID` = 7291 AND `GroupID` BETWEEN 1 AND 5;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(7291, 1, 0, 'Fire in the hole!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Galgann Firehammer - Fire in the Hole, a fuse lit (GF1)'),
(7291, 2, 0, 'The charge blows! Rock and burning powder rain down!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Galgann Firehammer - Cave-in, a charge blows (GF2)'),
(7291, 3, 0, 'Have a taste of Shadowforge powder!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Galgann Firehammer - Firebombs (GF3)'),
(7291, 4, 0, 'Smoke from the burning rubble fills the cave!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Galgann Firehammer - Choking Smoke, heroic (GF5)'),
(7291, 5, 0, 'The dig... Thaurissan will... have it...', 14, 0, 100, 0, 0, 0, 0, 0,
    'Galgann Firehammer - death');
