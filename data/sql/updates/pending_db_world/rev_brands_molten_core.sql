-- Molten Core build KT-MC: the brand of Koro's standard (302256) can be clicked
-- (.agents/plans/molten-core-build/molten-core-build.HANDOFF.md s3.12; the brand section of docs/dungeons/
-- molten-core-sulfuron-harbinger-rework.md). The creatures 302254-302258 and spells 224820-224843 are
-- apps/dbc-tools rows (source/npcs/molten_core/brands.py). Live rows read with SELECT on 2026-12-23: no
-- npc_spellclick_spells row for 302250-302264.

-- The clicker casts Pull the Spear (224837) at the standard (cast_flags 1: the clicker casts, at the clicked unit;
-- user_type 0: any player). The kit sets the spellclick flag only while the standard can be pulled.
DELETE FROM `npc_spellclick_spells` WHERE `npc_entry` = 302256;
INSERT INTO `npc_spellclick_spells` (`npc_entry`, `spell_id`, `cast_flags`, `user_type`) VALUES
(302256, 224837, 1, 0);
