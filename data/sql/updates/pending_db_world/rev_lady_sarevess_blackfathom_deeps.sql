-- Blackfathom Deeps build D3: Lady Sarevess (4831)
-- (.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.5 D3 digest; build spec
-- docs/dungeons/blackfathom-deeps-rework.md "Lady Sarevess"). Her binding, spells 221120-221132 and the helpers
-- 301930 (Lightning Rod) and 301931 (Tornado) are apps/dbc-tools rows (source/npcs/blackfathom_deeps/lady_sarevess.py);
-- the fight is modules/mod-dungeon-bosses src/BlackfathomDeeps/boss_lady_sarevess_rework.cpp. Her spawn move (guid
-- 26129), the two hidden Sea Witches (26120, 26119) and the dropped SmartAI rows are the S0 rev's
-- (rev_skeleton_blackfathom_deeps.sql). Live rows read with SELECT on 2026-12-11: creature_text 4831 holds groups 0
-- (aggro yell, sound 5799) and 1 (death yell, sound 5801), both kept; no group 2 (13 columns).

-- The Forked Lightning emote (LadySarevessLogic.h EMOTE_SA_FORK; S:606).
DELETE FROM `creature_text` WHERE `CreatureID` = 4831 AND `GroupID` = 2;
INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, `Emote`,
    `Duration`, `Sound`, `BroadcastTextId`, `TextRange`, `comment`) VALUES
(4831, 2, 0, '%s calls the storm down through her arrows!', 41, 0, 100, 0, 0, 0, 0, 0,
    'Lady Sarevess - Forked Lightning (Blackfathom Deeps build D3)');
