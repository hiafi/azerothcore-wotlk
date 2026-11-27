-- Uldaman build WP-D1: Revelosh (6910), the rows dbc-tools cannot declare
-- (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.5 row D1, rules 33 and 35; build spec
-- docs/dungeons/uldaman-rework.md "## Revelosh", Text; appendix C "The held Shaft"). His template
-- (boss_revelosh_rework, AIName '', health, immunity 1972, flags), the Grounded Shaft 301210, the Wild Spark 301211 and
-- the spells 214740-214765 are apps/dbc-tools source/npcs/uldaman/revelosh.py; his SmartAI rows go with WP-S0's
-- rev_skeleton_uldaman.sql, the two Ambusher patrols past him too. His loot (the Shaft of Tsol 7741 at 100%) is
-- untouched.

-- The texts (SP's lines 0-9; he had no stock rows). Yells type 14, boss emotes type 41 (rule 2: center-screen and in
-- the raid warning area). The color words carry the spec's colors.
DELETE FROM `creature_text` WHERE `CreatureID` = 6910;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(6910, 0, 0, 'Stick sings for Revelosh! Stick is MINE!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Revelosh - aggro'),
(6910, 1, 0, 'The Shaft of Tsol flares |cFF3FA9F5blue|r!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Revelosh - Wild Surge, Blue (RV2)'),
(6910, 2, 0, 'The Shaft of Tsol flares |cFFFFD100gold|r!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Revelosh - Wild Surge, Gold (RV3)'),
(6910, 3, 0, 'The Shaft of Tsol flares |cFFFF4040red|r!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Revelosh - Wild Surge, Red (RV4)'),
(6910, 4, 0, '%s tries to bend the Shaft of Tsol to his will!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Revelosh - Command the Shaft, cast start (RV5)'),
(6910, 5, 0, 'Stick bites! Bad stick! Bad--', 14, 0, 100, 0, 0, 0, 0, 0,
    'Revelosh - Command the Shaft interrupted, Backfire (RV5)'),
(6910, 6, 0, 'The Shaft of Tsol crackles with stored power!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Revelosh - Command the Shaft missed, Overcharged (RV5)'),
(6910, 7, 0, 'Stick, OBEY!', 14, 0, 100, 0, 0, 0, 0, 0,
    'Revelosh - the Grounded Shaft (RV6)'),
(6910, 8, 0, '%s drives the Shaft of Tsol into the ground and is thrown back!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Revelosh - the Grounded Shaft (RV6)'),
(6910, 9, 0, 'Stick... was... Revelosh''s...', 14, 0, 100, 0, 0, 0, 0, 0,
    'Revelosh - death');

-- The held Shaft (V, appendix C): the Shaft of Tsol 7741 has no model, so he holds the stock stand-in stave 5304
-- ("Monster - Staff, Large Metal Shaft", display 5098). No equipment row existed for 6910 and his one spawn (guid
-- 27532) carried equipment_id 0 (SELECT 2026-11-27); the spawn now names row 1.
DELETE FROM `creature_equip_template` WHERE `CreatureID` = 6910;
INSERT INTO `creature_equip_template` (`CreatureID`, `ID`, `ItemID1`, `ItemID2`, `ItemID3`, `VerifiedBuild`) VALUES
(6910, 1, 5304, 0, 0, 0);
UPDATE `creature` SET `equipment_id` = 1 WHERE `guid` = 27532 AND `id` = 6910;
