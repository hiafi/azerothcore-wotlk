-- Razorfen Kraul build D8: Charlga Razorflank (4421), the crone who drinks a god
-- (.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D8 digest; build spec
-- docs/dungeons/razorfen-kraul-rework.md "Charlga Razorflank"). Her binding, spells 220730-220745 and the pool and
-- stain helpers 301891-301892 are apps/dbc-tools rows (source/npcs/razorfen_kraul/charlga_razorflank.py); the S0 rev
-- drops her stock SmartAI; the fight is modules/mod-dungeon-bosses
-- src/RazorfenKraul/boss_charlga_razorflank_rework.cpp. Her spawn stays on the platform (s7 #20: she walks down at the
-- pull). Live rows read with SELECT on 2026-12-10: six stock creature_text rows for 4421 (groups 0-4, all yells with
-- their sounds and broadcast texts).

-- Group 2 holds two lines and the stock SmartAI picked one at random; the second, "Bah! My power rules here!", is a
-- copy of group 3's line. The rework calls Talk(2) only as Purity starts, so the copy goes and group 2 keeps
-- "You outsiders will pay for encroaching on our land!". Every other stock row stays as it is.
DELETE FROM `creature_text` WHERE `CreatureID` = 4421 AND `GroupID` = 2 AND `ID` = 1;
