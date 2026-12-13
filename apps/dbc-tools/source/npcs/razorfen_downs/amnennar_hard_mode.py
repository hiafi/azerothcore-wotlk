"""
Razorfen Downs build D6H, The Long Cold: Amnennar's hard mode (heroic only)
(.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.5 D6H, s3.7; build spec
docs/dungeons/razorfen-downs-rework.md "Hard mode: The Long Cold"). WP-D6H owns this file: its spells sit in
kSpellsLongCold 221980-222079, its creatures in 301992-301995 (ramp storm, ramp spectre, the landing stalkers)
(modules/mod-dungeon-bosses src/RazorfenDowns/RazorfenDownsRework.h; TheLongColdLogic.h names the same ids at the
same offsets).

WP-S0 declares nothing here. The Coldbringer's Phylactery (gameobject_template 301590, `go_coldbringers_phylactery`,
and its heroic-only spawn, guid 3015900, at the climb's second landing) is hand SQL in the S0 rev
(data/sql/updates/pending_db_world/rev_skeleton_razorfen_downs.sql): dbc-tools has no gameobject table. The engine
side is amnennar_hard_mode.cpp and go_coldbringers_phylactery.cpp (the instance flag DATA_LONG_COLD_ARMED 100, saved).
"""
