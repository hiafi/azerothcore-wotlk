-- Sunken Temple build WP-D2, Weaver 5720 (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D2;
-- build spec docs/dungeons/sunken-temple-rework.md S:598-756). Her binding (ScriptName boss_weaver_rework, AIName '',
-- health, immunity -325) and her new spells and creatures (223680-223693, 302130-302131) are dbc-tools rows
-- (source/npcs/sunken_temple/weaver.py); this rev carries what dbc-tools does not write. The S0 rev moves her spawn
-- 239021 and drops her formation; no spawn moves here.

-- Her stock SmartAI rows 0 to 3 (in combat Wing Flap 12882 and Acid Breath 12884; the phase flip on instance data;
-- the call for help on aggro) go (rule 151): the rework script carries the fight. The phase flip's one condition
-- (type 22, SourceGroup 3 = SAI row 2 of 5720, the id plus one: GetData(1) == DONE) goes with it. No guid row, no
-- action list (SELECT 2026-12-19).
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5720 AND `id` BETWEEN 0 AND 3;
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 3 AND `SourceEntry` = 5720 AND
    `SourceId` = 0;

-- Her texts (no stock text; rendered by _common.creature_text_sql from weaver.py TEXTS; WeaverLogic.h WeaverTexts):
-- 0 the aggro yell, 1 the Dream Lance emote, 2 a player dies Lanced, 3 the death yell. The Bound Fates emote names
-- the two players, so the script builds and sends it (BindEmote).
DELETE FROM `creature_text` WHERE `CreatureID` = 5720 AND `GroupID` IN (0, 1, 2, 3);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(5720, 0, 0, 'Hold still. I am not finished with you.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Weaver (Sunken Temple build D2)'),
(5720, 1, 0, '%s draws a Dream Lance. Share it with one other, and only once!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Weaver (Sunken Temple build D2)'),
(5720, 2, 0, 'One thread, pulled twice.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Weaver (Sunken Temple build D2)'),
(5720, 3, 0, 'The cloth... unravels...', 14, 0, 100, 0, 0, 0, 0, 0,
    'Weaver (Sunken Temple build D2)');
