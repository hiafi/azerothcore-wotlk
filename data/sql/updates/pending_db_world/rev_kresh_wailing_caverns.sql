-- Wailing Caverns build WP-D2: Kresh (3653), the Pit of Fangs (.agents/plans/wailing-caverns-build/
-- wailing-caverns-build.HANDOFF.md s3.5 D2 digest, s10 #14 B, #26 B amended; build spec
-- docs/dungeons/wailing-caverns-rework.md "Kresh", S:684-691). His template binding (boss_kresh_rework, the normal
-- HealthModifier, the stun immunity set 1972) and spells 219520-219533 are apps/dbc-tools rows
-- (source/npcs/wailing_caverns/kresh.py); the fight is modules/mod-dungeon-bosses
-- src/WailingCaverns/boss_kresh_rework.cpp. He had no SmartAI, no creature_text and no spells in stock, and he keeps
-- faction 7 and path 273680 (s10 #14 B: nothing here touches either). Live rows read with SELECT on 2026-12-08:
-- creature_text 3653 had 0 rows; the table has 13 columns (counted below per row).

-- His four boss emotes (new; KreshLogic.h KreshTexts, 0-based; type 41).
DELETE FROM `creature_text` WHERE `CreatureID` = 3653;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(3653, 0, 0, '%s pulls into his shell and turns toward $n!', 41, 0, 100, 0, 0, 0, 0, 0, 'Kresh - KR2 Shell Slide'),
(3653, 1, 0, '%s cracks against the rock and lands on his back!', 41, 0, 100, 0, 0, 0, 0, 0, 'Kresh - KR4 flip'),
(3653, 2, 0, '%s thuds to a stop, shell unbroken.', 41, 0, 100, 0, 0, 0, 0, 0, 'Kresh - KR2 short run'),
(3653, 3, 0, '%s begins to spin upright!', 41, 0, 100, 0, 0, 0, 0, 0, 'Kresh - KR5 Righting Spin');
