"""
Uldaman build WP-S0: the instance's own ids (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.2, s3.3,
s7 #5 A). The shared slice 214720-214739 (kSpellsShared of modules/mod-dungeon-bosses src/Uldaman/UldamanRework.h) is
S0's, then the orchestrator's:

  214720         reserved: a script-applied Weakened copy (s3.5 rule 22), if a WP needs one beyond the registry's own
  214721-214739  spare

Nothing is declared here yet. The Stone Keepers' encounter credit (1115 / 1123, creditType 1: the four Keepers share
entry 4857, so a kill credit would land on the first death) is spell 215030, the first of D8's slice: D8 declares it
(a server-side DUMMY never cast, the Zul'Farrak 213840 shape) and the instance credits it at slot 8 DONE
(DungeonKit::CreditEncounterBySpell); WP-H names it on the rows. Every other encounter is a kill credit on its boss:
547 Revelosh, 548 Baelog (the Lost Dwarves), 549 Ironaya, 1114 the Obsidian Sentinel (new), 551, 552, 553, 554.
Slot 9 (the Makers' Lights kill) has no DBC row: the instance writes it inside Archaedas's DONE.

The skeleton's other data (the S0 rev, data/sql/updates/pending_db_world/rev_skeleton_uldaman.sql): the section 1
bosses' SmartAI dropped, the Keystone's walk row dropped (Ironaya stays in her chamber, s7 #13 B), the Ambusher and
Steward patrols stopped (s7 #19 A). The checkpoint rows are mod-dungeon-checkpoint's
(u_dungeon_checkpoint_2026_11_27_00.sql, applied by hand).
"""
