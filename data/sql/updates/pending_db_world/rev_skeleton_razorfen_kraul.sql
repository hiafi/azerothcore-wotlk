-- Razorfen Kraul build WP-S0, the skeleton (.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.1,
-- s3.2 item 9, s7 #8, #14). The stock (empty) instance script is replaced at load by modules/mod-dungeon-bosses
-- src/RazorfenKraul/instance_razorfen_kraul_rework.cpp (same script name, instance_razorfen_kraul). The bosses'
-- bindings (ScriptName, AIName '', the normal HealthModifier, the immunity sets 1977 and 1978, INSTANCE_BIND with both
-- assist flags, detection 12), the Boar Spirit's and the Spearhides' scripts and the new The Tainted Blood 301898 are
-- apps/dbc-tools rows (source/npcs/razorfen_kraul/<boss>.py, boss_binding: one owner per column). The factions stay
-- stock. Willix's rows are Q's.

-- Charlga's immunity set (s7 #8: stun immune like every reworked boss, but slows work on her walks): Wailing Caverns'
-- 1977 (-229 + STUN + HORROR, reused as is by the other bosses) without SNARE (MECHANIC_SNARE 11, bit 0x800). A new
-- row: 1978 is the next free id (live max 1977, SELECT 2026-12-10; no pending SQL names 1978). Mask 1234599078 - 2048.
DELETE FROM `creature_immunities` WHERE `ID` = 1978;
INSERT INTO `creature_immunities` (`ID`, `SchoolMask`, `DispelTypeMask`, `MechanicsMask`, `Effects`, `Auras`,
    `ImmuneAoE`, `ImmuneChain`, `Comment`) VALUES
(1978, 0, 0, 1234597030, '', '', 0, 0, 'Razorfen Kraul Charlga: 1977 without SNARE, mech=0x499674A6');

-- The stock SmartAI the rework scripts in C++, so no boss WP deletes it again (rule 9; SELECT 2026-12-10, 30 rows):
-- Roogug 6168 (0: Lightning Bolt), Death Speaker Jargba 4428 (0-1: Shadow Bolt, Dominate Mind), Aggem Thorncurse 4424
-- (0: Summon Boar Spirit), Overlord Ramtusk 4420 (0-2: Call For Help on aggro, Battle Shout, Thunderclap), Earthcaller
-- Halmgar 4842 (0-4: the despawn at AI init, Summon Earth Rumbler, Lightning Bolt, Earthbind Totem, the flee),
-- Agathelos 4422 (0-4: the move on data set, Rampage, Left For Dead, the 25% Enrage and its line), the Blind Hunter
-- 4425 (0-1: the despawn at AI init, Shock), Charlga Razorflank 4421 (0-7: Chain Bolt, Purity, Renew, Mana Spike, the
-- aggro, kill, death and combat lines) and the Razorfen Spearhide 4438 (0-2: Thorns Aura, Whirling Barrage, the flee).
-- The two rares' despawns at AI init are replaced by the instance's saved 30% rolls (s7 #17). No action list or
-- guid-specific block exists. The ward door GO's SmartAI and its condition stay (s7 #14): its data write reaches
-- Agathelos's C++ SetData(1, 0). The creature_text rows stay.
DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN
    (6168, 4428, 4424, 4420, 4842, 4422, 4425, 4421, 4438);
