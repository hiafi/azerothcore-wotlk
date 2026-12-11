"""
Razorfen Kraul build D8H, Our New Allies (Charlga's hard mode): the S0 stub (handoff s3.2 item 7, s3.7). WP-D8H owns
this file and fills it: its spells sit in the kSpells slice 220790-220849 (the trigger vial's use spell included;
modules/mod-dungeon-bosses src/RazorfenKraul/RazorfenKraulRework.h), its creatures in 301894-301897 (301894 the Risen
Death's Head, 301895 the Plagued Abomination, 301896 reserved for the risen crone (s7 #7 B only), 301897 the Plague
patch stalker); CharlgaHardModeLogic.h names the same ids at the same offsets.

S0 declares nothing here: the hard mode runs on Charlga 4421 (bound in charlga_razorflank.py) through the
CharlgaFight hooks (src/RazorfenKraul/CharlgaFight.h), and the C++ stub charlga_hard_mode.cpp registers no AI (a
registered name is always bound, lib/test_razorfen_kraul_npcs.py). WP-D8H adds its units' rows and the AI names
together.

Visual ids are WP-V's (._visuals).
"""
