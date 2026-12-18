"""
Maraudon build D9H, Mother of the Centaur: Princess Theradras's hard mode (heroic only, human only)
(.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D9H, s3.7; build spec docs/dungeons/maraudon-rework.md
"Hard mode: Mother of the Centaur"). WP-D9H owns this file: its spells sit in kSpellsMother 222910-223009, its
creatures in 302100-302111 (the five fight Khans 302100-302104, the War Standard 302105, Zaetar Freed 302106, Zaetar's
Bound Spirit 302107, the ghosts of Gelk, Kolk and Magra 302108-302110) (modules/mod-dungeon-bosses
src/Maraudon/MaraudonRework.h; MotherOfTheCentaurLogic.h names the same ids).

WP-S0 declares nothing here. Zaetar's Bound Spirit's creature_template (302107, ScriptName npc_zaetar_bound_spirit,
_common.ZAETAR_BOUND_SPIRIT_SCRIPT: the gossip flag, friendly, never fights) and its spawn at kBoundSpiritSpot are
D9H's; until they land the npc_zaetar_bound_spirit script S0 registers has no template (lib/test_mara_npcs.py names it
the one registered-but-unbound script). The engine side is theradras_hard_mode.cpp, npc_zaetar_bound_spirit.cpp and
the instance (the flag DATA_HARD_MODE_ARMED 102, saved; the arming through SetGuidData(110); the Amulet of Union 17758
taken at a hard mode kill).
"""
