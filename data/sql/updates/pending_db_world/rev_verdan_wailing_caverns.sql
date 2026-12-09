-- Wailing Caverns build D8: Verdan the Everliving (5775), section 2's end boss
-- (.agents/plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md s3.5 D8 digest; build spec
-- docs/dungeons/wailing-caverns-rework.md "Verdan the Everliving", Lines). His template binding, swing, spells and the
-- Living Vine (301805) are apps/dbc-tools rows (source/npcs/wailing_caverns/verdan_the_everliving.py); the S0 rev drops
-- his stock SmartAI row 0 (Grasping Vines 8142); the fight is modules/mod-dungeon-bosses
-- src/WailingCaverns/boss_verdan_the_everliving_rework.cpp. Live rows read with SELECT on 2026-12-08: he has no stock
-- creature_text (13 columns).

-- His texts (VerdanLogic.h VerdanTexts, 0-based; boss emotes, type 41).
DELETE FROM `creature_text` WHERE `CreatureID` = 5775 AND `GroupID` BETWEEN 0 AND 2;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(5775, 0, 0, '%s raises both arms!', 41, 0, 100, 0, 0, 0, 0, 0, 'Verdan the Everliving - Slam'),
(5775, 1, 0, '%s lifts his fists over his head!', 41, 0, 100, 0, 0, 0, 0, 0, 'Verdan the Everliving - Earthshaker'),
(5775, 2, 0, 'The vines feed %s. He grows.', 41, 0, 100, 0, 0, 0, 0, 0,
    'Verdan the Everliving - Overgrowth from a catch');
