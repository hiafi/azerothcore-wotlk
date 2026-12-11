"""
Blackfathom Deeps build D8H, The Void: Aku'mai's hard mode (heroic only)
(.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.5 D8H, s3.7; build spec
docs/dungeons/blackfathom-deeps-rework.md "Hard mode: The Void"). WP-D8H owns this file: its spells sit in
kSpellsVoid 221480-221539 (modules/mod-dungeon-bosses src/BlackfathomDeeps/BlackfathomDeepsRework.h; TheVoidLogic.h
names the same ids at the same offsets), its creatures share Aku'mai's 301950-301956 with D8 (the Voidspawn).

WP-S0 declares nothing here. The Twilight Reliquary (gameobject_template 301580, `go_twilight_reliquary`, and its
heroic-only spawn, guid 3015800, on Kelris's dais) is hand SQL in the S0 rev
(data/sql/updates/pending_db_world/rev_skeleton_blackfathom_deeps.sql): dbc-tools has no gameobject table. The engine
side is akumai_hard_mode.cpp and go_twilight_reliquary.cpp (the instance flag DATA_VOID_ARMED 100, saved).
"""
