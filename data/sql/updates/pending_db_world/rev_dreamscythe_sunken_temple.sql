-- Sunken Temple build WP-D1, Dreamscythe 5721 (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5
-- D1; build spec docs/dungeons/sunken-temple-rework.md "Dreamscythe"). His C++ is modules/mod-dungeon-bosses
-- src/SunkenTemple/boss_dreamscythe_rework.cpp; his binding, his spells 223600-223615 and the Dream Stalker 302125 are
-- apps/dbc-tools source/npcs/sunken_temple/dreamscythe.py. S0's rev (rev_skeleton_sunken_temple.sql) already moved his
-- spawn 239020 to the ring and dropped his path and formation. No spawn is inserted, moved or deleted here.

-- His own stock SmartAI rows (rule 151; SELECT 2026-12-19: ids 0-5): Wing Flap 12882 and Acid Breath 12884 on their
-- in-combat timers, the phase flip on instance data 1 (id 2, linked to 3's line 1), the aggro line 0 and its call for
-- help. Inert under the C++ binding (it keeps both lines as his Turn Back and aggro yells); deleted so nothing reads
-- them again.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5721 AND `id` IN (0, 1, 2, 3, 4, 5);

-- The one condition that read row 2 (SourceGroup = id + 1: run the phase flip if GetData(1) == DONE). Goes with it.
DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 3 AND `SourceEntry` = 5721
    AND `SourceId` = 0 AND `ConditionTypeOrReference` = 13;

-- His new lines (rule 99: boss emotes type 41, yells type 14). The stock groups 0 ("Turn back! Do not wake the
-- dreamer!") and 1 ("You know not what you do! ...") stay as they are. Rendered by
-- source/npcs/sunken_temple/_common.py creature_text_sql(5721, dreamscythe.TEXTS, dreamscythe.TEXT_COMMENT);
-- lib/test_sunk_dreamscythe.py checks they agree.
DELETE FROM `creature_text` WHERE `CreatureID` = 5721 AND `GroupID` IN (2, 3, 4, 5, 6);
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(5721, 2, 0, '%s draws back his wings. Stand together!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Dreamscythe (Sunken Temple build D1)'),
(5721, 3, 0, '%s beats his wings. Run into the wind!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Dreamscythe (Sunken Temple build D1)'),
(5721, 4, 0, 'Out. Back to the waking world with you.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Dreamscythe (Sunken Temple build D1)'),
(5721, 5, 0, 'No further. The dreamer sleeps on.', 14, 0, 100, 0, 0, 0, 0, 0,
    'Dreamscythe (Sunken Temple build D1)'),
(5721, 6, 0, 'You... will wake him...', 14, 0, 100, 0, 0, 0, 0, 0, 'Dreamscythe (Sunken Temple build D1)');
