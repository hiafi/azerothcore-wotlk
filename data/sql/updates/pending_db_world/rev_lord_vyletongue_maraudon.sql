-- Maraudon build WP-D3, Lord Vyletongue 12236 (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D3; build
-- spec docs/dungeons/maraudon-rework.md S:555-719). His binding (ScriptName boss_lord_vyletongue_rework, AIName '',
-- health, immunity 1972) and his new spells and creatures (222440-222453, 302046-302048) are dbc-tools rows
-- (source/npcs/maraudon/lord_vyletongue.py); this rev carries what dbc-tools does not write. No spawn moves.

-- His stock SmartAI rows 0 to 4 (on reset Dual Wield 42459; in combat Shoot 16100, Multi-Shot 21390, Blink 21655,
-- Smoke Bomb 7964) go (rule 135): the rework script carries the fight (it casts Dual Wield on reset and Shoot 16100
-- itself; Multi-Shot, Vanish and the smoke are its own spells). No action list, no condition, no guid row
-- (SELECT 2026-12-17).
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 12236 AND `id` BETWEEN 0 AND 4;

-- His texts (no stock text; rendered by _common.creature_text_sql from lord_vyletongue.py TEXTS; VyletongueLogic.h
-- VyletongueTexts): 0 the aggro yell, 1 the Barrage emote, 2 the Vanish emote, 3 the heroic first Ambush emote.
DELETE FROM `creature_text` WHERE `CreatureID` = 12236 AND `GroupID` IN (0, 1, 2, 3);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(12236, 0, 0, 'You will not find me. You will only find my arrows.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Lord Vyletongue (Maraudon build D3)'),
(12236, 1, 0, '%s nocks a fistful of arrows. Get out of sight!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Lord Vyletongue (Maraudon build D3)'),
(12236, 2, 0, '%s vanishes in a burst of smoke.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Lord Vyletongue (Maraudon build D3)'),
(12236, 3, 0, 'Something moves inside the smoke.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Lord Vyletongue (Maraudon build D3)');
