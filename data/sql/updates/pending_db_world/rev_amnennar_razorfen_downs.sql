-- Razorfen Downs build WP-D6, Amnennar the Coldbringer
-- (.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.5 D6). His own stock SmartAI rows went with
-- the S0 rev; the template columns (his binding, the Frost Spectre's npc_rfd_frost_spectre_rework and flags, the
-- storm and Death and Decay stalkers 301989 and 301991) are dbc-tools rows
-- (apps/dbc-tools source/npcs/razorfen_downs/amnennar_the_coldbringer.py).

-- The Frost Spectre 8585 is now a passive, untargetable roamer the boss walks (AM1): its one stock SmartAI row ("On
-- Reset - Attack Start", SELECT 2026-12-12) goes. Nothing spawns 8585 in the world (SELECT 2026-12-12: no creature
-- row); only Amnennar summons it.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 8585;

-- His two new lines (rule 99: no numbers; amnennar_the_coldbringer.py TEXTS through creature_text_sql): 6 the
-- Blizzard's mark (a boss emote naming the player), 7 the first Death and Decay. The stock groups 0-5 stay.
DELETE FROM `creature_text` WHERE `CreatureID` = 7358 AND `GroupID` IN (6, 7);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(7358, 6, 0, '%s calls a Blizzard down on $n!', 41, 0, 100, 0, 0, 0, 0, 0, 'Amnennar the Coldbringer'),
(7358, 7, 0, 'The ground itself will rot beneath you!', 14, 0, 100, 0, 0, 0, 0, 0, 'Amnennar the Coldbringer');
