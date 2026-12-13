-- Razorfen Downs build WP-D6H, The Long Cold (Amnennar's hard mode)
-- (.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.5 D6H, s3.7). The template rows (the ramp
-- storm's stalker 301992, the Phylactery's glow stalker 301995) and the spells are dbc-tools rows
-- (apps/dbc-tools source/npcs/razorfen_downs/amnennar_hard_mode.py); the Phylactery's GO rows are the S0 rev's.

-- His four new lines (rule 99: no numbers; amnennar_hard_mode.py TEXTS through creature_text_sql): 10 the Phylactery
-- cracked, 11 and 12 the two Cast Downs, 13 the first player back in reach (a boss emote). D6's groups 0-7 stay.
DELETE FROM `creature_text` WHERE `CreatureID` = 7358 AND `GroupID` IN (10, 11, 12, 13);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(7358, 10, 0, 'Who cracks my phylactery? Come up the hill, then. The cold will meet you on the way!',
    14, 0, 100, 0, 0, 0, 0, 0, 'Amnennar the Coldbringer (The Long Cold)'),
(7358, 11, 0, 'Down you go! Climb back to me, if the cold allows it.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Amnennar the Coldbringer (The Long Cold)'),
(7358, 12, 0, 'Again! The long cold does not let go.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Amnennar the Coldbringer (The Long Cold)'),
(7358, 13, 0, '%s turns his frozen gaze back on the living.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Amnennar the Coldbringer (The Long Cold)');

-- The Coldbringer's Phylactery's two gossip pages (go_coldbringers_phylactery; TheLongColdLogic.h kPhylacteryTextOpen /
-- kPhylacteryTextArmed). The option and its confirm box are the script's (code options, no gossip_menu rows). The
-- text is PHYLACTERY_TEXTS in amnennar_hard_mode.py (lib/test_razorfen_downs_the_long_cold.py pins the two). npc_text
-- 900190 and 900191 were free (live 900100-900111 and 900120-900126 taken, SELECT 2026-12-12; the build's high end,
-- clear of the quests' and D1's 900127 and up).
DELETE FROM `npc_text` WHERE `ID` IN (900190, 900191);
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`, `BroadcastTextID0`, `lang0`,
    `Probability0`) VALUES (900190, 'A phylactery of rimed bone sits where the spiral ends. The Coldbringer''s cold '
    'seeps from it, patient as the grave. Crack it, and what it keeps goes back to its master.',
    'A phylactery of rimed bone sits where the spiral ends. The Coldbringer''s cold seeps from it, patient as the '
    'grave. Crack it, and what it keeps goes back to its master.', 0, 0, 1),
(900191, 'The phylactery is cracked. Its cold has gone up the hill, and the Coldbringer waits for you whole.',
    'The phylactery is cracked. Its cold has gone up the hill, and the Coldbringer waits for you whole.', 0, 0, 1);
